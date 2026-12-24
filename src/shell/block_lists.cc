#include "shell/block_lists.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "core/argocore.h"
#include "include/base/cef_callback.h"
#include "include/base/cef_logging.h"
#include "include/cef_request.h"
#include "include/cef_task.h"
#include "include/cef_urlrequest.h"
#include "include/wrapper/cef_closure_task.h"
#include "include/wrapper/cef_helpers.h"
#include "shell/browser_window.h"

namespace argo {
namespace {

// A list bigger than this isn't a block list (BlockLists.maxBytes).
constexpr size_t kMaxBytes = size_t{64} << 20;
constexpr int64_t kRecheckMs = int64_t{6} * 3600 * 1000;

std::atomic<bool> g_settled{false};

// The fetch in flight, kept until the next one starts. UI thread only.
CefRefPtr<CefURLRequest>& InFlight() {
  static CefRefPtr<CefURLRequest> request;
  return request;
}

// Why lists are looked at: the six-hour check, launch, a change in Settings, Update enabled lists. A later one does what
// the earlier ones do, so of two waiting the later is enough.
enum class Round { kRecheck, kLaunch, kChanged, kAll };

// UI thread only.
bool g_busy = false;
std::optional<Round> g_waiting;
std::function<void()>& Changed() {
  static std::function<void()> changed;
  return changed;
}

void Check(Round round);
void Start(Round round);
void FetchNext(std::vector<std::string> due, size_t index, int kept);

// Keeps a fetched list on a file thread, then fetches the next.
void Keep(std::vector<std::string> due, size_t index, int kept, std::string body) {
  const std::string result = core::StoreBlockList(due[index], body);
  LOG(WARNING) << "blocker: list " << due[index] << ": " << result;
  const int now_kept = kept + (result.rfind("kept", 0) == 0 ? 1 : 0);
  CefPostTask(TID_UI, base::BindOnce(&FetchNext, std::move(due), index + 1, now_kept));
}

class ListFetch : public CefURLRequestClient {
 public:
  ListFetch(std::vector<std::string> due, size_t index, int kept)
      : due_(std::move(due)), index_(index), kept_(kept) {}

  void OnRequestComplete(CefRefPtr<CefURLRequest> request) override {
    CefRefPtr<CefResponse> response = request->GetResponse();
    const int status = response ? response->GetStatus() : 0;
    if (request->GetRequestStatus() == UR_SUCCESS && status == 200 && !too_big_) {
      CefPostTask(TID_FILE_USER_VISIBLE,
                  base::BindOnce(&Keep, std::move(due_), index_, kept_, std::move(body_)));
      return;
    }
    LOG(WARNING) << "blocker: list " << due_[index_] << " not fetched: "
                 << (too_big_ ? std::string("too big")
                     : status ? "HTTP " + std::to_string(status)
                              : "error " + std::to_string(static_cast<int>(request->GetRequestError())));
    FetchNext(std::move(due_), index_ + 1, kept_);
  }

  void OnDownloadData(CefRefPtr<CefURLRequest> request, const void* data, size_t length) override {
    if (too_big_) return;
    if (body_.size() + length > kMaxBytes) {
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
  std::vector<std::string> due_;
  size_t index_;
  int kept_;
  std::string body_;
  bool too_big_ = false;

  IMPLEMENT_REFCOUNTING(ListFetch);
};

// With every list fetched or failed: loads the blocker again when one was kept.
void Finish(size_t total, int kept) {
  if (kept > 0) {
    LOG(WARNING) << "blocker: " << kept << " of " << total << " lists fetched; "
                 << core::ReloadBlockerWithLists();
    CefPostTask(TID_UI, base::BindOnce(&BrowserWindow::BlockerReloaded));
  }
  g_settled = true;
  CefPostTask(TID_UI, base::BindOnce([]() {
    g_busy = false;
    if (const std::optional<Round> next = std::exchange(g_waiting, std::nullopt)) Start(*next);
    if (Changed()) Changed()();
  }));
}

void Start(Round round) {
  CEF_REQUIRE_UI_THREAD();
  if (round == Round::kRecheck || round == Round::kLaunch) {
    CefPostDelayedTask(TID_UI, base::BindOnce(&Start, Round::kRecheck), kRecheckMs);
  }
  if (g_busy) {
    g_waiting = g_waiting ? (std::max)(*g_waiting, round) : round;
    return;
  }
  g_busy = true;
  CefPostTask(TID_FILE_USER_VISIBLE, base::BindOnce(&Check, round));
}

void FetchNext(std::vector<std::string> due, size_t index, int kept) {
  CEF_REQUIRE_UI_THREAD();
  if (index >= due.size()) {
    CefPostTask(TID_FILE_USER_VISIBLE, base::BindOnce(&Finish, due.size(), kept));
    return;
  }
  CefRefPtr<CefRequest> request = CefRequest::Create();
  request->SetURL(due[index]);
  request->SetMethod("GET");
  // A list is fetched fresh, and without the profile's cookies or credentials.
  request->SetFlags(UR_FLAG_DISABLE_CACHE);
  InFlight() = CefURLRequest::Create(request, new ListFetch(std::move(due), index, kept), nullptr);
}

// On a file thread: at launch and after a change, loads the kept copies first; then asks which
// lists are due and fetches them on the UI thread.
void Check(Round round) {
  if (round != Round::kRecheck) {
    LOG(WARNING) << (round == Round::kLaunch ? "blocker: kept lists loaded; " : "blocker: settings changed; ")
                 << core::ReloadBlockerWithLists();
    CefPostTask(TID_UI, base::BindOnce(&BrowserWindow::BlockerReloaded));
  }
  std::vector<std::string> due = core::BlockListsDue(round == Round::kLaunch ? core::ListsDue::kLaunch
                                                     : round == Round::kAll  ? core::ListsDue::kAll
                                                                             : core::ListsDue::kRunning);
  if (!due.empty()) LOG(WARNING) << "blocker: " << due.size() << " lists to fetch";
  CefPostTask(TID_UI, base::BindOnce(&FetchNext, std::move(due), size_t{0}, 0));
}

}  // namespace

void StartBlockLists() {
  CEF_REQUIRE_UI_THREAD();
  if (!core::ArgoCoreLoaded()) {
    g_settled = true;
    return;
  }
  Start(Round::kLaunch);
}

void BlockListsChanged() { Start(Round::kChanged); }

void UpdateBlockLists() { Start(Round::kAll); }

bool BlockListsBusy() { return g_busy; }

void OnBlockLists(std::function<void()> changed) { Changed() = std::move(changed); }

bool BlockListsSettled() { return g_settled; }

}  // namespace argo
