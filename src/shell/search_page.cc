#include "shell/search_page.h"

#include <random>
#include <utility>

#include "include/base/cef_callback.h"
#include "include/cef_task.h"
#include "include/wrapper/cef_closure_task.h"

namespace argo {

namespace {
// A mark the page can't guess, so only this script's line counts as its answer.
std::string NewMark() {
  static std::mt19937_64 random{std::random_device{}()};
  return "argo-search-" + std::to_string(random()) + ":";
}

// `text` as a JavaScript string literal.
std::string Quoted(const std::string& text) {
  std::string out = "\"";
  for (char c : text) {
    if (c == '"' || c == '\\') {
      out += '\\';
      out += c;
    } else if (c == '\n') {
      out += "\\n";
    } else if (c == '\r') {
      out += "\\r";
    } else {
      out += c;
    }
  }
  return out + "\"";
}
}  // namespace

SearchPage::SearchPage(std::string script, Done done)
    : script_(std::move(script)), mark_(NewMark()), done_(std::move(done)) {}

void SearchPage::Read(CefRefPtr<CefPanel> host, const std::string& url, const std::string& script,
                      CefRefPtr<CefRequestContext> context, int timeout_ms, Done done) {
  Open(new SearchPage(script, std::move(done)), host, url, context, timeout_ms);
}

void SearchPage::Watch(CefRefPtr<CefPanel> host, const std::string& url, Watching watching,
                       CefRefPtr<CefRequestContext> context, int timeout_ms, Done done) {
  CefRefPtr<SearchPage> page(new SearchPage(std::string(), std::move(done)));
  page->watching_ = std::move(watching);
  page->watched_url_ = url;
  Open(page, host, "about:blank", context, timeout_ms);
}

void SearchPage::Open(CefRefPtr<SearchPage> page, CefRefPtr<CefPanel> host, const std::string& url,
                      CefRefPtr<CefRequestContext> context, int timeout_ms) {
  if (!host) {
    page->Finish(std::string());
    return;
  }
  page->host_ = host;
  CefBrowserSettings settings;
  page->view_ = CefBrowserView::CreateBrowserView(page, url, settings, nullptr, context, page);
  page->view_->SetVisible(false);
  host->AddChildView(page->view_);
  if (CefRefPtr<CefBrowser> browser = page->view_->GetBrowser()) page->browser_ = browser;
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<SearchPage> late) { late->Finish(std::string()); }, page),
                     timeout_ms);
}

void SearchPage::OnAfterCreated(CefRefPtr<CefBrowser> browser) {
  browser_ = browser;
  browser->GetHost()->SetAudioMuted(true);
  if (finished_) {
    browser->GetHost()->CloseBrowser(true);
    return;
  }
  if (watched_url_.empty()) return;
  watched_ = browser->GetHost()->AddDevToolsMessageObserver(this);
  browser->GetHost()->ExecuteDevToolsMethod(0, "Network.enable", nullptr);
}

void SearchPage::OnDevToolsMethodResult(CefRefPtr<CefBrowser> browser, int message_id, bool success, const void* result,
                                        size_t result_size) {
  // The one method asked: the page can load. Outside the engine's call.
  const std::string url = std::exchange(watched_url_, std::string());
  if (url.empty() || finished_) return;
  CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<SearchPage> page, std::string address) {
    if (page->browser_ && !page->finished_) page->browser_->GetMainFrame()->LoadURL(address);
  }, CefRefPtr<SearchPage>(this), url));
}

void SearchPage::OnDevToolsEvent(CefRefPtr<CefBrowser> browser, const CefString& method, const void* params,
                                 size_t params_size) {
  if (ran_ || finished_ || !watching_.watch || method.ToString() != "Network.requestWillBeSent") return;
  script_ = watching_.watch(std::string(static_cast<const char*>(params), params_size));
  if (script_.empty()) return;
  ran_ = true;
  CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<SearchPage> page) {
    page->watched_ = nullptr;
    if (page->browser_ && !page->finished_) page->Run(page->browser_->GetMainFrame());
  }, CefRefPtr<SearchPage>(this)));
}

void SearchPage::OnAddressChange(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, const CefString& url) {
  if (!frame->IsMain() || ran_ || !watching_.stop || !watching_.stop(url.ToString())) return;
  CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<SearchPage> page) { page->Finish(page->watching_.stopped); },
                                     CefRefPtr<SearchPage>(this)));
}

void SearchPage::OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int httpStatusCode) {
  if (!frame->IsMain() || ran_ || finished_ || watching_.watch) return;
  ran_ = true;
  Run(frame);
}

void SearchPage::Run(CefRefPtr<CefFrame> frame) {
  frame->ExecuteJavaScript("Promise.resolve(" + script_ + ").then((answer) => console.log(" + Quoted(mark_) +
                               " + String(answer)), () => console.log(" + Quoted(mark_) + "));",
                           frame->GetURL(), 0);
}

void SearchPage::OnLoadError(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, ErrorCode errorCode,
                             const CefString& errorText, const CefString& failedUrl) {
  if (frame->IsMain() && errorCode != ERR_ABORTED) Finish(std::string());
}

bool SearchPage::OnConsoleMessage(CefRefPtr<CefBrowser> browser, cef_log_severity_t level, const CefString& message,
                                  const CefString& source, int line) {
  const std::string text = message.ToString();
  if (text.rfind(mark_, 0) != 0) return true;  // the page's own lines stay out of Argo's log
  Finish(text.substr(mark_.size()));
  return true;
}

void SearchPage::Finish(const std::string& answer) {
  if (finished_) return;
  finished_ = true;
  watched_ = nullptr;
  Done done = std::move(done_);
  done_ = nullptr;
  if (browser_) browser_->GetHost()->CloseBrowser(true);
  if (done) done(answer);
}

bool SearchPage::DoClose(CefRefPtr<CefBrowser> browser) {
  // Outside the engine's call; the last reference to the view ends the page.
  CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<SearchPage> page) {
    CefRefPtr<CefBrowserView> view = page->view_;
    page->view_ = nullptr;
    if (page->host_ && view && page->host_->IsValid()) page->host_->RemoveChildView(view);
    page->host_ = nullptr;
  }, CefRefPtr<SearchPage>(this)));
  return true;
}

void SearchPage::OnBeforeClose(CefRefPtr<CefBrowser> browser) {
  browser_ = nullptr;
  view_ = nullptr;
  host_ = nullptr;
  Finish(std::string());  // the window it was in closed first
}

}  // namespace argo
