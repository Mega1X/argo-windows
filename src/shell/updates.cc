#include "shell/updates.h"

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#if defined(_WIN32)
#include <windows.h>
#include <bcrypt.h>
#include <shellapi.h>
#endif

#include "core/about.h"
#include "core/argocore.h"
#include "core/profile.h"
#include "core/update_signature.h"
#include "include/base/cef_callback.h"
#include "include/base/cef_logging.h"
#include "include/cef_parser.h"
#include "include/cef_request.h"
#include "include/cef_task.h"
#include "include/cef_urlrequest.h"
#include "include/wrapper/cef_closure_task.h"
#include "include/wrapper/cef_helpers.h"
#include "shell/browser_window.h"

#ifndef ARGO_VERSION
#define ARGO_VERSION "dev"
#endif
#ifndef ARGO_UPDATE_FEED
#define ARGO_UPDATE_FEED ""
#endif
#ifndef ARGO_UPDATE_KEY
#define ARGO_UPDATE_KEY ""
#endif

namespace argo {
namespace {

constexpr size_t kMaxFeedBytes = size_t{64} << 10;
constexpr size_t kMaxSetupBytes = size_t{512} << 20;
constexpr int64_t kFirstCheckMs = int64_t{60} * 1000;
// In the Updates folder: the running installer's process, and that Argo was opened meanwhile.
constexpr char kInstallingFile[] = "installing";
constexpr char kOpenAfterFile[] = "open-after";
constexpr int64_t kRecheckMs = int64_t{6} * 3600 * 1000;

// UI thread only.
struct State {
  bool checking = false;   // the website check: steps go to the log, and no installer ever runs
  bool busy = false;       // a check or a download in flight
  std::string ready_version;
  std::filesystem::path ready_setup;
  std::string ready_sha256;
  bool relaunch = false;   // Restart to Update: Argo opens again after the installer
  CefRefPtr<CefURLRequest> request;
  std::string said;                // what the last step said, for the About window
  std::function<void()> changed;   // the About window, while it is open
};

State& Shared() {
  static State state;
  return state;
}

#define UPDATE_TRACE(msg)                                         \
  do {                                                            \
    if (Shared().checking) LOG(WARNING) << "check: update: " << msg; \
  } while (false)

std::optional<std::string> EnvValue(const char* name) {
  const char* value = std::getenv(name);
  if (!value || !*value) return std::nullopt;
  return std::string(value);
}

// The feed and this copy's version. The website check may name others (ARGO_UPDATE_FEED, ARGO_UPDATE_VERSION): it
// never runs what it downloads.
std::string FeedAddress() {
  if (Shared().checking) {
    if (std::optional<std::string> feed = EnvValue("ARGO_UPDATE_FEED")) return *feed;
  }
  return ARGO_UPDATE_FEED;
}

std::string Version() {
  if (Shared().checking) {
    if (std::optional<std::string> version = EnvValue("ARGO_UPDATE_VERSION")) return *version;
  }
  return ARGO_VERSION;
}

int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch())
      .count();
}

std::filesystem::path CheckedFile() { return core::DataFolder() / "update-checked"; }
std::filesystem::path UpdatesFolder() { return core::DataFolder() / "Updates"; }

// The bytes' SHA-256 in lowercase hex; empty where it can't be worked out.
std::string Sha256(const std::string& bytes) {
#if defined(_WIN32)
  unsigned char digest[32] = {};
  BCRYPT_ALG_HANDLE algorithm = nullptr;
  BCRYPT_HASH_HANDLE hash = nullptr;
  bool ok = BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0));
  ok = ok && BCRYPT_SUCCESS(BCryptCreateHash(algorithm, &hash, nullptr, 0, nullptr, 0, 0));
  ok = ok && BCRYPT_SUCCESS(BCryptHashData(hash, reinterpret_cast<PUCHAR>(const_cast<char*>(bytes.data())),
                                           static_cast<ULONG>(bytes.size()), 0));
  ok = ok && BCRYPT_SUCCESS(BCryptFinishHash(hash, digest, sizeof(digest), 0));
  if (hash) BCryptDestroyHash(hash);
  if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
  if (!ok) return std::string();
  static const char kHex[] = "0123456789abcdef";
  std::string hex;
  for (unsigned char byte : digest) {
    hex += kHex[byte >> 4];
    hex += kHex[byte & 15];
  }
  return hex;
#else
  (void)bytes;
  return std::string();  // Updates are for Windows; the Linux development build never keeps one.
#endif
}

// A whole response, in memory up to `limit` bytes. `done` gets the body, or nothing when the fetch failed, and the
// server's answer (0 without one).
class Fetch : public CefURLRequestClient {
 public:
  using Done = base::OnceCallback<void(bool ok, int status, std::string body)>;
  Fetch(size_t limit, Done done) : limit_(limit), done_(std::move(done)) {}

  void OnRequestComplete(CefRefPtr<CefURLRequest> request) override {
    CefRefPtr<CefResponse> response = request->GetResponse();
    const int status = response ? response->GetStatus() : 0;
    const bool ok = request->GetRequestStatus() == UR_SUCCESS && status == 200 && !too_big_;
    if (!ok) {
      LOG(WARNING) << "update: fetch failed: "
                   << (too_big_ ? std::string("too big")
                       : status ? "HTTP " + std::to_string(status)
                                : "error " + std::to_string(static_cast<int>(request->GetRequestError())));
    }
    if (done_) std::move(done_).Run(ok, status, ok ? std::move(body_) : std::string());
  }

  void OnDownloadData(CefRefPtr<CefURLRequest> request, const void* data, size_t length) override {
    if (too_big_) return;
    if (body_.size() + length > limit_) {
      too_big_ = true;
      body_.clear();
      request->Cancel();
      return;
    }
    body_.append(static_cast<const char*>(data), length);
  }

  void OnUploadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
  void OnDownloadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
  bool GetAuthCredentials(bool, const CefString&, int, const CefString&, const CefString&,
                          CefRefPtr<CefAuthCallback>) override {
    return false;
  }

 private:
  size_t limit_;
  Done done_;
  std::string body_;
  bool too_big_ = false;

  IMPLEMENT_REFCOUNTING(Fetch);
};

void Start(const std::string& address, size_t limit, Fetch::Done done) {
  CefRefPtr<CefRequest> request = CefRequest::Create();
  request->SetURL(address);
  request->SetMethod("GET");
  // Fresh, and with none of the profile's cookies or credentials.
  request->SetFlags(UR_FLAG_DISABLE_CACHE);
  Shared().request = CefURLRequest::Create(request, new Fetch(limit, std::move(done)), nullptr);
}

void Say(bool asked, const std::string& notice) {
  if (notice.empty()) return;
  Shared().said = notice;
  if (Shared().changed) {
    Shared().changed();
  } else if (asked) {
    BrowserWindow::NoticeInFront(notice);
  }
}

void Finish() {
  Shared().busy = false;
  Shared().request = nullptr;
}

// UI thread: the installer was kept (or not) on a file thread.
void Kept(bool asked, core::UpdateCheck check, std::filesystem::path setup, core::UpdateDownload download) {
  const std::string version = check.version;
  CEF_REQUIRE_UI_THREAD();
  Finish();
  UPDATE_TRACE(download.step << " " << version);
  if (download.step == "ready") {
    Shared().ready_version = version;
    Shared().ready_setup = setup;
    Shared().ready_sha256 = check.sha256;
    Say(true, download.notice);  // news even when Argo checked on its own
  } else {
    Say(asked, download.notice);
  }
}

// File thread: hashes the installer and keeps it when the hash is the feed's.
void Keep(bool asked, core::UpdateCheck check, std::string body) {
  const std::string actual = body.empty() ? std::string() : Sha256(body);
  core::UpdateDownload download = core::UpdateDownloaded(check.version, check.sha256, actual);
  std::filesystem::path setup;
  if (download.step == "ready") {
    std::error_code error;
    std::filesystem::remove_all(UpdatesFolder(), error);  // older installers go
    std::filesystem::create_directories(UpdatesFolder(), error);
    setup = UpdatesFolder() / core::PathFromUtf8("ArgoSetup-" + check.version + ".exe");
    std::ofstream file(setup, std::ios::binary | std::ios::trunc);
    file.write(body.data(), static_cast<std::streamsize>(body.size()));
    file.close();
    if (!file) {
      std::filesystem::remove(setup, error);
      download = core::UpdateDownloaded(check.version, check.sha256, std::string());
      setup.clear();
    }
  }
  CefPostTask(TID_UI, base::BindOnce(&Kept, asked, check, setup, download));
}

// File thread: an installer kept before Argo last quit, which didn't install, is still good while its hash is the
// feed's. Otherwise it downloads.
void KeptBefore(bool asked, core::UpdateCheck check) {
  const std::filesystem::path setup = UpdatesFolder() / core::PathFromUtf8("ArgoSetup-" + check.version + ".exe");
  std::error_code error;
  const auto size = std::filesystem::file_size(setup, error);
  if (!error && size > 0 && size <= kMaxSetupBytes) {
    std::string body(static_cast<size_t>(size), '\0');
    std::ifstream file(setup, std::ios::binary);
    if (file.read(body.data(), static_cast<std::streamsize>(body.size()))) {
      const core::UpdateDownload kept = core::UpdateDownloaded(check.version, check.sha256, Sha256(body));
      if (kept.step == "ready") {
        CefPostTask(TID_UI, base::BindOnce([](bool asked, core::UpdateCheck check, std::filesystem::path setup,
                                              core::UpdateDownload kept) {
                      UPDATE_TRACE("kept before " << check.version);
                      Kept(asked, check, setup, kept);
                    }, asked, check, setup, kept));
        return;
      }
    }
  }
  CefPostTask(TID_UI, base::BindOnce([](bool asked, core::UpdateCheck check) {
    Say(asked, check.notice);
    Start(check.setup, kMaxSetupBytes, base::BindOnce([](bool asked, core::UpdateCheck check, bool ok, int, std::string body) {
            CefPostTask(TID_FILE_USER_VISIBLE, base::BindOnce(&Keep, asked, check, ok ? std::move(body) : std::string()));
          }, asked, check));
  }, asked, check));
}

// The feed's "signature", or empty.
std::string SignatureIn(const std::string& feed) {
  CefRefPtr<CefValue> value = CefParseJSON(feed, JSON_PARSER_RFC);
  if (!value || value->GetType() != VTYPE_DICTIONARY) return std::string();
  return value->GetDictionary()->GetString("signature").ToString();
}

// A build with a key takes only what its holder signed. One without takes the feed's word.
bool Signed(const core::UpdateCheck& check) {
  const std::string key = ARGO_UPDATE_KEY;
  // The website check reads a feed of its own, and never installs.
  return Shared().checking || key.empty() ||
         core::UpdateSignatureValid(key, check.version, check.sha256, check.signature);
}

// File thread: Argo's own check happened now.
void NoteChecked() {
  std::ofstream file(CheckedFile(), std::ios::trunc);
  file << NowMs();
}

void FeedRead(bool asked, std::string address, bool ok, int status, std::string body) {
  CEF_REQUIRE_UI_THREAD();
  core::UpdateCheck check = core::CheckUpdateFeed(ok ? body : std::string(), address, Version());
  check.signature = SignatureIn(ok ? body : std::string());
  UPDATE_TRACE(check.step << " " << check.version);
  // A check that reached no feed isn't the day's: it comes again in a few hours.
  if (!asked && ok) CefPostTask(TID_FILE_USER_VISIBLE, base::BindOnce(&NoteChecked));
  if (check.step != "newer") {
    Finish();
    const std::string notice = ok ? check.notice : core::FeedNotice(status, check.notice);
    if (!ok) UPDATE_TRACE("says " << notice);
    Say(asked, notice);
    return;
  }
  if (!Signed(check)) {
    LOG(WARNING) << "update: the feed for " << check.version << " isn't signed by Argo's key";
    Finish();
    Say(asked, "Couldn\xE2\x80\x99t check for updates");
    return;
  }
  if (Shared().ready_version == check.version && !Shared().ready_setup.empty()) {
    Finish();
    Say(asked, core::UpdateDownloaded(check.version, check.sha256, check.sha256).notice);
    return;
  }
  CefPostTask(TID_FILE_USER_VISIBLE, base::BindOnce(&KeptBefore, asked, check));
}

void OwnCheck();

// File thread: whether a day has passed since Argo's own last check.
void OwnCheckDue() {
  int64_t last = 0;
  std::ifstream file(CheckedFile());
  file >> last;
  if (core::UpdateDue(last, NowMs())) CefPostTask(TID_UI, base::BindOnce([] { CheckForUpdates(false); }));
  CefPostDelayedTask(TID_UI, base::BindOnce(&OwnCheck), kRecheckMs);
}

void OwnCheck() { CefPostTask(TID_FILE_USER_VISIBLE, base::BindOnce(&OwnCheckDue)); }

}  // namespace

void CheckForUpdates(bool asked) {
  CEF_REQUIRE_UI_THREAD();
  State& state = Shared();
  if (state.busy) {
    UPDATE_TRACE("already checking");
    // The About window shows the step under way already.
    if (!state.changed) Say(asked, "Checking for updates");
    return;
  }
  const std::string address = FeedAddress();
  // A build from source, or one without a feed, says so without fetching anything.
  const core::UpdateCheck local = core::CheckUpdateFeed(std::string(), address, Version());
  if (local.step == "source" || address.empty()) {
    UPDATE_TRACE((address.empty() ? "no feed" : local.step));
    Say(asked, local.step == "source" ? local.notice : "Couldn\xE2\x80\x99t check for updates");
    return;
  }
  state.busy = true;
  if (state.changed) Say(asked, "Checking for updates");
  UPDATE_TRACE("reading " << address);
  Start(address, kMaxFeedBytes, base::BindOnce(&FeedRead, asked, address));
}

void StartUpdateChecks(bool checking) {
  CEF_REQUIRE_UI_THREAD();
  Shared().checking = checking;
  UPDATE_TRACE("version " << ARGO_VERSION);
  if (checking || !core::ArgoCoreLoaded()) return;
  CefPostDelayedTask(TID_UI, base::BindOnce(&OwnCheck), kFirstCheckMs);
}

bool RestartToUpdate() {
  CEF_REQUIRE_UI_THREAD();
  State& state = Shared();
  if (state.ready_setup.empty()) return false;
  if (state.checking) return true;  // the website check stops here: it never installs
  state.relaunch = true;
  BrowserWindow::Quit();
  return true;
}

UpdateState CurrentUpdate() {
  CEF_REQUIRE_UI_THREAD();
  const State& state = Shared();
  if (!state.ready_version.empty() || !state.said.empty()) return {state.ready_version, state.said};
  const core::UpdateCheck local = core::CheckUpdateFeed(std::string(), FeedAddress(), Version());
  return {std::string(), local.step == "source" ? local.notice : std::string()};
}

void WatchUpdates(std::function<void()> changed) {
  CEF_REQUIRE_UI_THREAD();
  Shared().changed = std::move(changed);
}

std::string UpdateReleasesPage() { return core::ReleasesPage(ARGO_UPDATE_FEED); }

void InstallKeptUpdate() {
  State& state = Shared();
  if (state.checking || state.ready_setup.empty()) return;
#if defined(_WIN32)
  // Quietly, for this user, as it was installed; Windows' restart manager closes anything of Argo's still running.
  std::wstring parameters = L"/SILENT /SUPPRESSMSGBOXES /NORESTART /CURRENTUSER";
  if (state.relaunch) parameters += L" /relaunch=1";
  const std::wstring file = state.ready_setup.wstring();
  // It waited in a folder other programs of this person can write to: only the bytes that were checked run. Held
  // open, so that no one can change or replace them until Windows has started it.
  HANDLE held = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                            nullptr);
  if (held == INVALID_HANDLE_VALUE) return;
  std::string bytes;
  std::string part(size_t{1} << 20, '\0');
  DWORD got = 0;
  BOOL read = FALSE;
  while ((read = ReadFile(held, part.data(), static_cast<DWORD>(part.size()), &got, nullptr)) && got &&
         bytes.size() <= kMaxSetupBytes) {
    bytes.append(part.data(), got);
  }
  if (!read || bytes.size() > kMaxSetupBytes || Sha256(bytes) != state.ready_sha256) {
    LOG(WARNING) << "update: the kept installer changed, so it doesn't run";
    CloseHandle(held);
    return;
  }
  SHELLEXECUTEINFOW info = {};
  info.cbSize = sizeof(info);
  info.fMask = SEE_MASK_NOASYNC | SEE_MASK_NOCLOSEPROCESS;
  info.lpVerb = L"open";
  info.lpFile = file.c_str();
  info.lpParameters = parameters.c_str();
  info.nShow = SW_SHOWNORMAL;
  const BOOL started = ShellExecuteExW(&info);
  CloseHandle(held);
  if (!started || !info.hProcess) return;
  // Argo opened again before it's done makes way for it (LeaveToInstaller).
  std::ofstream(state.ready_setup.parent_path() / kInstallingFile, std::ios::trunc) << GetProcessId(info.hProcess);
  CloseHandle(info.hProcess);
#endif
}

bool LeaveToInstaller(const std::filesystem::path& data_dir) {
#if defined(_WIN32)
  const std::filesystem::path updates = data_dir / "Updates";
  std::error_code error;
  std::filesystem::remove(updates / kOpenAfterFile, error);
  DWORD id = 0;
  if (!(std::ifstream(updates / kInstallingFile) >> id) || id == 0) return false;
  // Still that installer, and not another program Windows has since given its number.
  bool installing = false;
  if (HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, id)) {
    wchar_t path[MAX_PATH * 4];
    DWORD length = static_cast<DWORD>(std::size(path));
    installing = WaitForSingleObject(process, 0) == WAIT_TIMEOUT &&
                 QueryFullProcessImageNameW(process, 0, path, &length) &&
                 std::filesystem::path(std::wstring(path, length)).filename().wstring().rfind(L"ArgoSetup", 0) == 0;
    CloseHandle(process);
  }
  if (!installing) {
    std::filesystem::remove(updates / kInstallingFile, error);
    return false;
  }
  // The installer opens Argo when it sees this (installer/argo.iss).
  std::ofstream(updates / kOpenAfterFile, std::ios::trunc) << "1";
  return true;
#else
  (void)data_dir;
  return false;
#endif
}

}  // namespace argo
