#include "shell/live_folders.h"

#include <cstdlib>
#include <random>
#include <utility>

#include "include/base/cef_callback.h"
#include "include/cef_parser.h"
#include "include/cef_task.h"
#include "include/cef_urlrequest.h"
#include "include/wrapper/cef_closure_task.h"
#include "shell/files.h"

namespace argo {

namespace {

// As the Mac's: a run's time, its fetches, and an answer's size.
constexpr int kDeadlineMs = 30000;
constexpr int kMostFetches = 200;
constexpr int kMostRedirects = 10;
constexpr size_t kLongestAnswer = 4 * 1024 * 1024;
constexpr size_t kLongestLine = 8 * 1024 * 1024;

// Nothing loads in it, and it has no origin of its own.
constexpr char kPage[] =
    "data:text/html;charset=utf-8,%3Cmeta%20http-equiv=%22Content-Security-Policy%22%20content=%22default-src%20'none'%22%3E";

std::string NewMark() {
  static std::mt19937_64 random{std::random_device{}()};
  return "argo-live-" + std::to_string(random()) + ":";
}

// One GET with the profile's cookies; a redirect isn't followed but handed back with its address.
class SessionFetch : public CefURLRequestClient {
 public:
  using Got = std::function<void(int status, const std::string& location, const std::string& body)>;

  static void Start(const std::string& url, const std::vector<std::string>& headers, CefRefPtr<CefRequestContext> context,
                    Got got) {
    CefRefPtr<CefRequest> request = CefRequest::Create();
    request->SetURL(url);
    request->SetMethod("GET");
    CefRequest::HeaderMap map;
    for (const std::string& header : headers) {
      const size_t colon = header.find(": ");
      if (colon != std::string::npos) map.emplace(header.substr(0, colon), header.substr(colon + 2));
    }
    request->SetHeaderMap(map);
    // The site's own page asks, so its SameSite cookies go too.
    request->SetFirstPartyForCookies(url);
    request->SetFlags(UR_FLAG_ALLOW_STORED_CREDENTIALS | UR_FLAG_DISABLE_CACHE | UR_FLAG_STOP_ON_REDIRECT);
    CefRefPtr<SessionFetch> fetch(new SessionFetch(std::move(got)));
    fetch->request_ = CefURLRequest::Create(request, fetch, context);
    if (!fetch->request_) fetch->Give(0, std::string(), std::string());
  }

  void OnRequestComplete(CefRefPtr<CefURLRequest> request) override {
    CefRefPtr<CefResponse> response = request->GetResponse();
    const int status = response && !cut_ ? response->GetStatus() : 0;
    const bool redirect = status >= 300 && status < 400;
    const bool ok = redirect || request->GetRequestStatus() == UR_SUCCESS;
    Give(ok ? status : 0, redirect ? response->GetHeaderByName("Location").ToString() : std::string(),
         ok ? body_ : std::string());
    request_ = nullptr;
  }

  void OnDownloadData(CefRefPtr<CefURLRequest> request, const void* data, size_t length) override {
    if (cut_) return;
    if (body_.size() + length > kLongestAnswer) {
      cut_ = true;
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
  explicit SessionFetch(Got got) : got_(std::move(got)) {}

  void Give(int status, const std::string& location, const std::string& body) {
    Got got = std::move(got_);
    got_ = nullptr;
    if (got) got(status, location, body);
  }

  Got got_;
  std::string body_;
  bool cut_ = false;
  CefRefPtr<CefURLRequest> request_;

  IMPLEMENT_REFCOUNTING(SessionFetch);
};

}  // namespace

void FetchSignedIn(const std::string& url, CefRefPtr<CefRequestContext> context,
                   std::function<void(int status, const std::string& body)> got) {
  SessionFetch::Start(url, {}, context, [got = std::move(got)](int status, const std::string&, const std::string& body) {
    got(status, body);
  });
}

std::filesystem::path LivePluginsFolder() { return ProgramFile().parent_path() / "live-folder-plugins"; }

LivePage::LivePage(Permit permit, CefRefPtr<CefRequestContext> context, Done done)
    : mark_(NewMark()), permit_(std::move(permit)), context_(context), done_(std::move(done)) {}

void LivePage::Run(CefRefPtr<CefPanel> host, const Script& script, Permit permit, CefRefPtr<CefRequestContext> context,
                   Done done) {
  CefRefPtr<LivePage> page(new LivePage(std::move(permit), context, std::move(done)));
  page->script_ = script(page->mark_);
  if (!host || page->script_.empty()) {
    page->Finish(std::string());
    return;
  }
  page->host_ = host;
  CefBrowserSettings settings;
  // The page itself holds nothing of the profile's; only the fetches made here do.
  page->view_ = CefBrowserView::CreateBrowserView(page, kPage, settings, nullptr, nullptr, page);
  page->view_->SetVisible(false);
  host->AddChildView(page->view_);
  if (CefRefPtr<CefBrowser> browser = page->view_->GetBrowser()) page->browser_ = browser;
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<LivePage> late) { late->Finish(std::string()); }, page),
                     kDeadlineMs);
}

void LivePage::OnAfterCreated(CefRefPtr<CefBrowser> browser) {
  browser_ = browser;
  if (finished_) browser->GetHost()->CloseBrowser(true);
}

void LivePage::OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int httpStatusCode) {
  if (!frame->IsMain() || ran_ || finished_) return;
  ran_ = true;
  frame->ExecuteJavaScript(script_, frame->GetURL(), 0);
  script_.clear();
}

bool LivePage::OnConsoleMessage(CefRefPtr<CefBrowser> browser, cef_log_severity_t level, const CefString& message,
                                const CefString& source, int line) {
  // "<mark><kind><part>/<parts>:<text>"; anything else stays out of Argo's log.
  const std::string text = message.ToString();
  if (finished_ || text.rfind(mark_, 0) != 0 || text.size() < mark_.size() + 5) return true;
  const char kind = text[mark_.size()];
  const char* at = text.c_str() + mark_.size() + 1;
  char* end = nullptr;
  const long part = std::strtol(at, &end, 10);
  if (!end || *end != '/') return true;
  const long parts = std::strtol(end + 1, &end, 10);
  if (!end || *end != ':') return true;
  if (part == 1) parts_.clear();
  parts_ += end + 1;
  if (parts_.size() > kLongestLine) {
    Finish(std::string());
    return true;
  }
  if (part < parts) return true;
  const std::string whole = std::move(parts_);
  parts_.clear();
  if (kind == 'd') {
    Finish(whole);
  } else if (kind == 'f') {
    Fetch(whole);
  }
  return true;
}

void LivePage::Fetch(const std::string& ask) {
  if (++fetches_ > kMostFetches) {
    Finish(std::string());
    return;
  }
  Hop(ask, std::string(), kMostRedirects);
}

void LivePage::Hop(const std::string& ask, const std::string& url, int redirects) {
  std::string going = url;
  std::vector<std::string> headers;
  if (redirects <= 0 || !permit_ || !permit_(ask, going, headers)) {
    // Sent somewhere the folder may not read: a sign-in, as the Mac takes it.
    Answer(401, going, std::string());
    return;
  }
  SessionFetch::Start(going, headers, context_,
                      [self = CefRefPtr<LivePage>(this), ask, going, redirects](
                          int status, const std::string& location, const std::string& body) {
                        if (self->finished_) return;
                        CefString next;
                        if (status >= 300 && status < 400 && !location.empty() && CefResolveURL(going, location, next)) {
                          self->Hop(ask, next.ToString(), redirects - 1);
                          return;
                        }
                        self->Answer(status, going, body);
                      });
}

void LivePage::Answer(int status, const std::string& url, const std::string& body) {
  if (finished_ || !browser_) return;
  CefRefPtr<CefDictionaryValue> answer = CefDictionaryValue::Create();
  answer->SetInt("status", status);
  answer->SetString("url", url);
  answer->SetString("body", body);
  CefRefPtr<CefValue> value = CefValue::Create();
  value->SetDictionary(answer);
  CefRefPtr<CefFrame> frame = browser_->GetMainFrame();
  if (frame) frame->ExecuteJavaScript("argoAnswer(" + CefWriteJSON(value, JSON_WRITER_DEFAULT).ToString() + ")", frame->GetURL(), 0);
}

void LivePage::Finish(const std::string& answer) {
  if (finished_) return;
  finished_ = true;
  Done done = std::move(done_);
  done_ = nullptr;
  permit_ = nullptr;
  if (browser_) browser_->GetHost()->CloseBrowser(true);
  if (done) done(answer);
}

bool LivePage::DoClose(CefRefPtr<CefBrowser> browser) {
  // Outside the engine's call; the last reference to the view ends the page.
  CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<LivePage> page) {
    CefRefPtr<CefBrowserView> view = page->view_;
    page->view_ = nullptr;
    if (page->host_ && view && page->host_->IsValid()) page->host_->RemoveChildView(view);
    page->host_ = nullptr;
  }, CefRefPtr<LivePage>(this)));
  return true;
}

void LivePage::OnBeforeClose(CefRefPtr<CefBrowser> browser) {
  browser_ = nullptr;
  view_ = nullptr;
  host_ = nullptr;
  Finish(std::string());  // the window it was in closed first
}

}  // namespace argo
