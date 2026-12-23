#include "shell/proof_engine.h"

#include <cstdlib>
#include <random>
#include <utility>

#include "include/base/cef_callback.h"
#include "include/base/cef_logging.h"
#include "include/cef_parser.h"
#include "include/cef_stream.h"
#include "include/cef_task.h"
#include "include/wrapper/cef_closure_task.h"
#include "include/wrapper/cef_stream_resource_handler.h"
#include "core/profile.h"
#include "shell/files.h"

namespace argo {

namespace {

constexpr char kScheme[] = "argo-proof";
constexpr char kHost[] = "offline";
// The page itself is at an https address of Argo's own, which never reaches the network (.invalid can't be
// registered): Chromium takes a site's JIT setting only for web addresses, and a renderer without the JIT has no
// WebAssembly. Its compiled code still comes from argo-proof://offline, the one address the engine's script takes.
constexpr char kPageHost[] = "argo-proof.invalid";
constexpr char kPageSite[] = "https://argo-proof.invalid/";
constexpr char kPage[] = "https://argo-proof.invalid/index.html";
constexpr int kReleaseSeconds = 45;  // as the Mac's ProofHarper lets its page go

// ARGO_TEST_PROOF_RELEASE: the seconds a website check waits instead.
int ReleaseMs(bool checking) {
  const char* text = checking ? std::getenv("ARGO_TEST_PROOF_RELEASE") : nullptr;
  return (text && *text ? std::atoi(text) : kReleaseSeconds) * 1000;
}
constexpr int kJobSeconds = 30;      // the first paragraph compiles the engine, which takes a few seconds

// A mark the page can't guess, so only Argo's own line counts as an answer.
std::string NewMark() {
  static std::mt19937_64 random{std::random_device{}()};
  return "argo-proof-" + std::to_string(random()) + ":";
}

// The engine page's three files, and nothing else: no query, no other host, no other path.
class ProofFiles : public CefSchemeHandlerFactory {
 public:
  CefRefPtr<CefResourceHandler> Create(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                                       const CefString& scheme_name, CefRefPtr<CefRequest> request) override {
    CefURLParts parts;
    if (!CefParseURL(request->GetURL(), parts)) return nullptr;
    if (!CefString(&parts.query).empty() || !CefString(&parts.fragment).empty()) return nullptr;
    const std::string scheme = CefString(&parts.scheme).ToString();
    const std::string host = CefString(&parts.host).ToString();
    const std::string path = CefString(&parts.path).ToString();
    std::filesystem::path file;
    std::string mime;
    CefResponse::HeaderMap headers;
    headers.insert({"Cache-Control", "no-store"});
    if (scheme == "https" && host == kPageHost && path == "/index.html") {
      file = ProofFolder() / "index.html";
      mime = "text/html";
    } else if (scheme == "https" && host == kPageHost && path == "/engine.js") {
      file = ProofFolder() / "harper" / "engine.js";
      mime = "text/javascript";
    } else if (scheme == kScheme && host == kHost && path == "/engine.wasm") {
      file = ProofFolder() / "harper" / "engine.wasm";
      mime = "application/wasm";
      // For the engine's page only, which is of another origin.
      headers.insert({"Access-Control-Allow-Origin", "https://argo-proof.invalid"});
    } else {
      return nullptr;
    }
#if defined(_WIN32)
    CefRefPtr<CefStreamReader> stream = CefStreamReader::CreateForFile(file.wstring());
#else
    CefRefPtr<CefStreamReader> stream = CefStreamReader::CreateForFile(file.string());
#endif
    if (!stream) return nullptr;
    return new CefStreamResourceHandler(200, "OK", mime, headers, stream);
  }

 private:
  IMPLEMENT_REFCOUNTING(ProofFiles);
};

}  // namespace

// The engine's profile is ready: the engine takes it from there, on the UI thread.
class ProofProfile : public CefRequestContextHandler {
 public:
  explicit ProofProfile(CefRefPtr<ProofEngine> engine) : engine_(engine) {}
  void OnRequestContextInitialized(CefRefPtr<CefRequestContext> context) override {
    CefRefPtr<ProofEngine> engine = std::move(engine_);
    engine_ = nullptr;
    if (engine) {
      CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<ProofEngine> e, CefRefPtr<CefRequestContext> c) {
        e->ProfileReady(c);
      }, engine, context));
    }
  }

 private:
  CefRefPtr<ProofEngine> engine_;
  IMPLEMENT_REFCOUNTING(ProofProfile);
};

void RegisterProofScheme(CefRawPtr<CefSchemeRegistrar> registrar) {
  // Standard and secure, so the page has an origin of its own; fetch, so the engine can load its compiled code.
  registrar->AddCustomScheme(kScheme, CEF_SCHEME_OPTION_STANDARD | CEF_SCHEME_OPTION_SECURE |
                                          CEF_SCHEME_OPTION_CORS_ENABLED | CEF_SCHEME_OPTION_FETCH_ENABLED);
}

std::filesystem::path ProofFolder() { return ProgramFile().parent_path() / "proof"; }

ProofEngine::ProofEngine(CefRefPtr<CefPanel> host, bool trace) : host_(host), trace_(trace), mark_(NewMark()) {}

void ProofEngine::Check(int key, const std::string& expression, Done done) {
  if (closed_ || !host_) {
    done(std::nullopt, false);
    return;
  }
  // The page's paragraph still waiting is stale: the newer one takes its place, as the Mac's worker answers.
  for (auto it = waiting_.begin(); it != waiting_.end();) {
    if (it->key == key) {
      Done stale = std::move(it->done);
      it = waiting_.erase(it);
      stale(std::nullopt, true);
    } else {
      ++it;
    }
  }
  waiting_.push_back(Job{key, ++next_ticket_, expression, std::move(done)});
  if (!view_) {
    Start();
  } else {
    RunNext();
  }
}

void ProofEngine::Start() {
  ++generation_;
  ready_ = false;
  if (!context_) {
    // A profile of its own on disk, beside the spaces' ("Proof Engine"): a profile in memory takes the global
    // profile's settings, where the unfamiliar-site shield turns the JIT off for every site not yet familiar, and a
    // renderer without the JIT has no WebAssembly. Nothing is kept in it: the page stores nothing and its files come
    // only from the proof folder. The page opens once the profile is ready and allows the JIT.
    const std::filesystem::path root =
        core::PathFromUtf8(CefRequestContext::GetGlobalContext()->GetCachePath().ToString());
    CefRequestContextSettings profile;
    CefString(&profile.cache_path) = core::PathToUtf8(root / "Proof Engine");
    context_ = CefRequestContext::CreateContext(profile, new ProofProfile(this));
    return;
  }
  if (context_ready_) OpenPage();
}

void ProofEngine::ProfileReady(CefRefPtr<CefRequestContext> context) {
  CefRefPtr<ProofFiles> files = new ProofFiles();
  context->RegisterSchemeHandlerFactory(kScheme, kHost, files);
  context->RegisterSchemeHandlerFactory("https", kPageHost, files);
  context->SetContentSetting(kPageSite, CefString(), CEF_CONTENT_SETTING_TYPE_JAVASCRIPT_JIT, CEF_CONTENT_SETTING_VALUE_ALLOW);
  if (trace_) {
    const cef_content_setting_values_t jit =
        context->GetContentSetting(kPageSite, kPageSite, CEF_CONTENT_SETTING_TYPE_JAVASCRIPT_JIT);
    LOG(WARNING) << "check: proof: engine page jit " << (jit == CEF_CONTENT_SETTING_VALUE_ALLOW ? "allow" : "other");
  }
  context_ready_ = true;
  if (!closed_ && !waiting_.empty() && !view_) OpenPage();
}

void ProofEngine::OpenPage() {
  if (!host_ || view_) return;
  CefBrowserSettings settings;
  view_ = CefBrowserView::CreateBrowserView(this, kPage, settings, nullptr, context_, this);
  view_->SetVisible(false);
  host_->AddChildView(view_);
  if (trace_) LOG(WARNING) << "check: proof: engine page opening";
  // A page that never loads fails what waits.
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<ProofEngine> self, int generation) {
    if (self->generation_ == generation && !self->ready_ && self->view_) {
      if (self->trace_) LOG(WARNING) << "check: proof: engine page didn't load";
      self->Reset();
    }
  }, CefRefPtr<ProofEngine>(this), generation_), kJobSeconds * 1000);
}

void ProofEngine::OnAfterCreated(CefRefPtr<CefBrowser> browser) {
  browser_ = browser;
  browser->GetHost()->SetAudioMuted(true);
}

void ProofEngine::OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int httpStatusCode) {
  if (!frame->IsMain() || !browser_ || !browser->IsSame(browser_)) return;
  if (httpStatusCode >= 400) {
    Reset();
    return;
  }
  ready_ = true;
  if (trace_) LOG(WARNING) << "check: proof: engine page ready";
  RunNext();
}

void ProofEngine::OnLoadError(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, ErrorCode errorCode,
                              const CefString& errorText, const CefString& failedUrl) {
  if (!frame->IsMain() || errorCode == ERR_ABORTED) return;
  if (trace_) LOG(WARNING) << "check: proof: engine page failed " << errorCode;
  Reset();
}

void ProofEngine::RunNext() {
  if (!ready_ || running_ || waiting_.empty() || !browser_) return;
  running_ = std::move(waiting_.front());
  waiting_.pop_front();
  const std::string tag = mark_ + std::to_string(running_->ticket) + " ";
  CefRefPtr<CefValue> quoted = CefValue::Create();
  quoted->SetString(tag);
  const std::string literal = CefWriteJSON(quoted, JSON_WRITER_DEFAULT).ToString();
  browser_->GetMainFrame()->ExecuteJavaScript(
      "Promise.resolve().then(() => " + running_->expression + ").then((r) => console.log(" + literal +
          " + JSON.stringify(r)), (e) => console.log(" + literal + " + \"!\" + String(e && e.message)));",
      kPage, 0);
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<ProofEngine> self, int ticket) {
    if (self->running_ && self->running_->ticket == ticket) {
      if (self->trace_) LOG(WARNING) << "check: proof: the engine took too long";
      self->Reset();
    }
  }, CefRefPtr<ProofEngine>(this), running_->ticket), kJobSeconds * 1000);
}

bool ProofEngine::OnConsoleMessage(CefRefPtr<CefBrowser> browser, cef_log_severity_t level, const CefString& message,
                                   const CefString& source, int line) {
  const std::string text = message.ToString();
  if (text.rfind(mark_, 0) != 0) {
    // The engine's own lines stay out of Argo's log, but in the website check, where it says why it failed.
    if (trace_) LOG(WARNING) << "check: proof: engine page says " << text.substr(0, 300);
    return true;
  }
  const size_t space = text.find(' ', mark_.size());
  if (space == std::string::npos) return true;
  const int ticket = std::atoi(text.substr(mark_.size(), space - mark_.size()).c_str());
  const std::string answer = text.substr(space + 1);
  const bool failed = answer.rfind("!", 0) == 0;
  if (failed && trace_) LOG(WARNING) << "check: proof: the engine failed: " << answer.substr(1, 300);
  Finish(ticket, failed ? std::nullopt : std::optional<std::string>(answer));
  return true;
}

void ProofEngine::Finish(int ticket, std::optional<std::string> answer) {
  if (!running_ || running_->ticket != ticket) return;
  Job job = std::move(*running_);
  running_.reset();
  // A newer paragraph from the same page came while this one ran: this answer is stale.
  bool stale = false;
  for (const Job& next : waiting_) stale = stale || next.key == job.key;
  job.done(stale ? std::nullopt : std::move(answer), stale);
  RunNext();
  if (!running_ && waiting_.empty()) ScheduleRelease();
}

void ProofEngine::ScheduleRelease() {
  const int generation = generation_;
  const int ticket = next_ticket_;
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<ProofEngine> self, int generation, int ticket) {
    // Nothing asked since: the page goes until the next paragraph.
    if (self->generation_ == generation && self->next_ticket_ == ticket && !self->running_ && self->waiting_.empty()) {
      if (self->trace_) LOG(WARNING) << "check: proof: engine page released";
      self->Reset();
    }
  }, CefRefPtr<ProofEngine>(this), generation, ticket), ReleaseMs(trace_));
}

void ProofEngine::Reset() {
  ++generation_;
  ready_ = false;
  std::deque<Job> failed = std::move(waiting_);
  waiting_.clear();
  if (running_) {
    failed.push_front(std::move(*running_));
    running_.reset();
  }
  CefRefPtr<CefBrowserView> view = std::move(view_);
  view_ = nullptr;
  if (browser_) browser_->GetHost()->CloseBrowser(true);
  browser_ = nullptr;
  // The page goes with its view (DoClose).
  if (view) {
    CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<CefPanel> host, CefRefPtr<CefBrowserView> gone) {
      if (host && host->IsValid()) host->RemoveChildView(gone);
    }, host_, view));
  }
  for (Job& job : failed) job.done(std::nullopt, false);
}

void ProofEngine::Close() {
  closed_ = true;
  Reset();
  host_ = nullptr;
}

bool ProofEngine::DoClose(CefRefPtr<CefBrowser> browser) { return true; }

void ProofEngine::OnBeforeClose(CefRefPtr<CefBrowser> browser) {
  if (browser_ && browser->IsSame(browser_)) browser_ = nullptr;
}

}  // namespace argo
