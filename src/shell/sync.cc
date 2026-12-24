#include "shell/sync.h"

#include <chrono>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#include "core/argocore.h"
#include "core/profile.h"
#include "include/base/cef_callback.h"
#include "include/base/cef_logging.h"
#include "include/cef_task.h"
#include "include/wrapper/cef_closure_task.h"
#include "include/wrapper/cef_helpers.h"
#include "shell/browser_window.h"
#include "shell/pc_state.h"

namespace argo {

namespace {

constexpr int kTickMs = 3000;       // a change here is written once a tick passes without another
constexpr int kTicksPerLook = 10;   // the folder is looked at every 30 seconds
constexpr std::uintmax_t kMaxFile = 64u << 20;
constexpr const char* kNames[] = {"manifest.json", "sidebar.json", "settings.json", "keybindings.json"};

// One look, or something the person asked for, at a time.
struct Job {
  std::string action;
  std::string folder;  // the bundle's own folder
  SyncSaid said;
};

struct State {
  std::deque<Job> jobs;
  bool busy = false;
  bool checking = false;
  std::string shape;   // what syncs, as last written or applied
  std::string stamp;   // the files' times and sizes at the last tick
  bool changed = false;
  int ticks = 0;
  std::string import_folder;
};

State& Shared() {
  static State* state = new State();
  return *state;
}

#define SYNC_TRACE(message) \
  if (Shared().checking) LOG(WARNING) << "check: sync: " << message

// The "Argo" folder in the folder picked, or the one picked when it's that.
std::string BundleFolder(const std::string& picked) {
  const std::filesystem::path path = core::PathFromUtf8(picked);
  return core::PathToUtf8(path.filename() == "Argo" ? path : path / "Argo");
}

struct Found {
  bool there = false;  // the folder the person picked, which holds the bundle's
  std::vector<core::SyncFile> files;
};

// File thread. Reading a file OneDrive hasn't brought to this PC waits for it; one that can't be read yet is arriving.
Found ReadBundle(const std::string& folder) {
  Found found;
  const std::filesystem::path path = core::PathFromUtf8(folder);
  std::error_code error;
  found.there = std::filesystem::is_directory(path.parent_path(), error);
  for (const char* name : kNames) {
    core::SyncFile file;
    file.name = name;
    const std::filesystem::path at = path / name;
    const bool exists = std::filesystem::exists(at, error);
    if (exists || error) {
      file.arriving = true;
      const std::uintmax_t size = std::filesystem::file_size(at, error);
      std::ifstream in(at, std::ios::binary);
      if (!error && in && size <= kMaxFile) {
        std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (!in.bad() && text.size() == size) {
          file.text = std::move(text);
          file.arriving = false;
        }
      }
    }
    found.files.push_back(std::move(file));
  }
  return found;
}

// File thread. Each file whole or not at all; what went wrong, empty for nothing.
std::string WriteBundle(const std::string& folder, const std::vector<std::pair<std::string, std::string>>& bundle) {
  const std::filesystem::path path = core::PathFromUtf8(folder);
  std::error_code error;
  std::filesystem::create_directory(path, error);
  if (error) return error.message();
  for (const auto& [name, text] : bundle) {
    const std::filesystem::path to = path / name;
    std::filesystem::path temporary = to;
    temporary += ".tmp";
    {
      std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
      out << text;
      if (!out.flush()) return "no room, or no permission";
    }
    // The service may be reading the old file for a moment.
    for (int i = 0; i < 10; ++i) {
      if (i) std::this_thread::sleep_for(std::chrono::milliseconds(200));
      std::filesystem::rename(temporary, to, error);
      if (!error) break;
    }
    if (error) {
      const std::string why = error.message();
      std::filesystem::remove(temporary, error);
      return why;
    }
  }
  return std::string();
}

void Next();

void Run(Job job) {
  CEF_REQUIRE_UI_THREAD();
  Shared().jobs.push_back(std::move(job));
  Next();
}

void Look() {
  State& state = Shared();
  const std::string folder = core::SyncFolder();
  if (folder.empty()) return;
  for (const Job& job : state.jobs) {
    if (job.action == "poll") return;
  }
  Run({"poll", folder, nullptr});
}

void Finish(const Job& job, const std::string& before, const std::string& notice) {
  State& state = Shared();
  state.busy = false;
  const std::string now = core::SyncStatus();
  // The page says "Synced 2 minutes ago" as it was opened; it's made again when there is more to say than that.
  if (job.action != "poll" || (now != before && (now.rfind("Synced", 0) != 0 || before.rfind("Synced", 0) != 0))) {
    BrowserWindow::RefreshSettingsPages();
  }
  SYNC_TRACE(job.action << " done: " << now);
  if (job.said) job.said(notice);
  if (state.checking && job.action == "enable" && core::SyncStatus() == "Waiting for your choice.") {
    if (const char* use = std::getenv("ARGO_TEST_SYNC_USE")) SyncUse(std::string(use) == "remote");
  }
  Next();
}

void Written(Job job, std::string before, std::string failure) {
  if (job.action == "export") {
    Finish(job, before, failure.empty() ? "Exported to " + job.folder : "Not exported: " + failure);
    return;
  }
  if (!failure.empty()) LOG(WARNING) << "sync: not written: " << failure;
  core::SyncWritten(failure);
  if (failure.empty()) Shared().shape = core::SyncShape();
  SYNC_TRACE("wrote the bundle" << (failure.empty() ? "" : ": failed"));
  Finish(job, before, std::string());
}

// File thread.
void Write(Job job, std::string before, std::vector<std::pair<std::string, std::string>> bundle) {
  std::string failure = WriteBundle(job.folder, bundle);
  CefPostTask(TID_UI, base::BindOnce(&Written, std::move(job), std::move(before), std::move(failure)));
}

void Decide(Job job, Found found) {
  CEF_REQUIRE_UI_THREAD();
  State& state = Shared();
  const std::string before = core::SyncStatus();
  // Turned off, or to another folder, as this look read: it is about nothing now.
  if (job.action == "poll" && core::SyncFolder() != job.folder) return Finish(job, before, std::string());
  if (job.action != "disable" && !found.there) {
    if (job.action == "poll") core::SyncAct("missing", "", {});
    return Finish(job, before, job.said ? "That folder can\xE2\x80\x99t be reached" : "");
  }
  BrowserWindow::SaveEveryWindow();
  const core::SyncAnswer answer = core::SyncAct(job.action, job.action == "enable" ? job.folder : std::string(), found.files);
  if (answer.does == "write") {
    CefPostTask(TID_FILE_USER_VISIBLE, base::BindOnce(&Write, std::move(job), before, answer.bundle));
    return;
  }
  if (answer.does == "apply") {
    SYNC_TRACE("applying a sidebar from the folder");
    BrowserWindow::ShowSynced(answer.settings);
    core::SyncApplied();
    state.shape = core::SyncShape();
    // What changed here since, which the merge kept, goes up now.
    if (!core::SyncFolder().empty()) state.jobs.push_front({"poll", core::SyncFolder(), nullptr});
  }
  std::string notice;
  if (job.action == "find" && answer.does != "found") notice = "The folder holds no Argo settings";
  Finish(job, before, notice);
}

void Next() {
  State& state = Shared();
  if (state.busy || state.jobs.empty()) return;
  state.busy = true;
  Job next = std::move(state.jobs.front());
  state.jobs.pop_front();
  CefPostTask(TID_FILE_USER_VISIBLE, base::BindOnce([](Job job) {
    Found found;
    if (job.action != "disable") found = ReadBundle(job.folder);
    CefPostTask(TID_UI, base::BindOnce(&Decide, std::move(job), std::move(found)));
  }, std::move(next)));
}

std::string Stamp() {
  std::string stamp;
  for (const char* name : {"sidebar.json", "settings.json", "keybindings.json"}) {
    std::error_code error;
    const std::filesystem::path at = core::DataFolder() / name;
    const auto size = std::filesystem::file_size(at, error);
    stamp += error ? "-" : std::to_string(size);
    const auto time = std::filesystem::last_write_time(at, error);
    stamp += error ? " " : ":" + std::to_string(time.time_since_epoch().count()) + " ";
  }
  return stamp;
}

void Tick() {
  CEF_REQUIRE_UI_THREAD();
  State& state = Shared();
  CefPostDelayedTask(TID_UI, base::BindOnce(&Tick), kTickMs);
  if (core::SyncFolder().empty() || state.busy) return;
  if (++state.ticks >= kTicksPerLook) {
    state.ticks = 0;
    Look();
    return;
  }
  const std::string stamp = Stamp();
  if (stamp != state.stamp) {
    state.stamp = stamp;
    state.changed = true;
  } else if (state.changed) {
    // Quiet since the last tick: written now if more changed than when tabs were last looked at.
    state.changed = false;
    std::string shape = core::SyncShape();
    if (!shape.empty() && shape != state.shape) {
      state.shape = std::move(shape);
      SYNC_TRACE("a change here");
      Look();
    }
  }
}

}  // namespace

void StartSync(bool checking) {
  CEF_REQUIRE_UI_THREAD();
  State& state = Shared();
  state.checking = checking;
  const char* device = checking ? std::getenv("ARGO_TEST_SYNC_DEVICE") : nullptr;
  core::LoadSync(device ? device : PcName(), device ? device : PcSeed());
  state.stamp = Stamp();
  if (const char* folder = checking ? std::getenv("ARGO_TEST_SYNC") : nullptr) SyncWith(folder, nullptr);
  Look();
  CefPostDelayedTask(TID_UI, base::BindOnce(&Tick), kTickMs);
}

void SyncWith(const std::string& picked, SyncSaid said) { Run({"enable", BundleFolder(picked), std::move(said)}); }

void SyncStop() { Run({"disable", std::string(), nullptr}); }

void SyncUse(bool remote) { Run({remote ? "useRemote" : "useLocal", core::SyncFolder(), nullptr}); }

void SyncExport(const std::string& picked, SyncSaid said) { Run({"export", BundleFolder(picked), std::move(said)}); }

void SyncFind(const std::string& picked, SyncSaid said) {
  Shared().import_folder = BundleFolder(picked);
  Run({"find", Shared().import_folder, std::move(said)});
}

void SyncImport(bool use) { Run({use ? "importFound" : "forgetFound", Shared().import_folder, nullptr}); }

}  // namespace argo
