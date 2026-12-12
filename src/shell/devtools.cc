#include "shell/devtools.h"

#include <map>

#include "core/argocore.h"
#include "include/base/cef_callback.h"
#include "include/base/cef_logging.h"
#include "include/cef_task.h"
#include "include/wrapper/cef_closure_task.h"
#include "include/wrapper/cef_helpers.h"

namespace argo {

namespace {

// The DevTools of one page: its frontend's browser once made, the script waiting for it, the panel last asked for.
class Frontend : public CefClient, public CefLifeSpanHandler, public CefLoadHandler, public CefDisplayHandler {
 public:
  Frontend(int page, bool trace) : page_(page), trace_(trace) {}

  CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
  CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }
  CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }

  void OnAfterCreated(CefRefPtr<CefBrowser> browser) override { browser_ = browser; }
  void OnBeforeClose(CefRefPtr<CefBrowser> browser) override;
  void OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int http_status_code) override {
    if (!frame->IsMain() || loaded_) return;
    loaded_ = true;
    if (trace_) LOG(WARNING) << "check: devtools open";
    if (!waiting_.empty()) Run(waiting_);
    waiting_.clear();
  }
  bool OnConsoleMessage(CefRefPtr<CefBrowser> browser, cef_log_severity_t level, const CefString& message,
                        const CefString& source, int line) override {
    // Only what Argo's own scripts say, for the website check.
    const std::string text = message.ToString();
    if (trace_ && text.rfind("argo-devtools: ", 0) == 0) LOG(WARNING) << "check: " << text;
    return false;
  }

  bool up() const { return browser_ && loaded_; }
  // Runs `script` in the frontend, a moment after its API is there; tells the check what it did.
  void Run(const std::string& script) {
    if (!browser_ || script.empty()) return;
    const std::string wrapped =
        "(function r(n){if(!window.InspectorFrontendAPI){if(n<50)setTimeout(function(){r(n+1)},100);return;}"
        "try{" + script + ";console.log('argo-devtools: ran " + label_ + "')}"
        "catch(e){console.log('argo-devtools: ' + e)}})(0);";
    browser_->GetMainFrame()->ExecuteJavaScript(wrapped, browser_->GetMainFrame()->GetURL(), 0);
  }
  void Wait(const std::string& script) { waiting_ = script; }
  void Close() {
    if (browser_) browser_->GetHost()->CloseBrowser(false);
  }

  std::string panel;   // the panel last asked for
  std::string label_;  // what the check calls the last command

 private:
  const int page_;
  const bool trace_;
  CefRefPtr<CefBrowser> browser_;
  bool loaded_ = false;
  std::string waiting_;

  IMPLEMENT_REFCOUNTING(Frontend);
};

std::map<int, CefRefPtr<Frontend>>& Frontends() {
  static std::map<int, CefRefPtr<Frontend>> frontends;
  return frontends;
}

void Frontend::OnBeforeClose(CefRefPtr<CefBrowser> browser) {
  if (trace_) LOG(WARNING) << "check: devtools closed";
  browser_ = nullptr;
  Frontends().erase(page_);
}

}  // namespace

void RunDevTools(CefRefPtr<CefBrowser> page, DevToolsCommand command, bool trace) {
  CEF_REQUIRE_UI_THREAD();
  if (!page) return;
  CefRefPtr<CefBrowserHost> host = page->GetHost();
  const int id = page->GetIdentifier();
  auto found = Frontends().find(id);
  CefRefPtr<Frontend> frontend = found == Frontends().end() ? nullptr : found->second;
  const char* action = command == DevToolsCommand::kConsole ? "console" : command == DevToolsCommand::kInspect ? "inspect" : "";
  if (frontend) {
    // Open: Developer Tools closes them, and so does the console when it already shows.
    if (command == DevToolsCommand::kToggle || (command == DevToolsCommand::kConsole && frontend->panel == "console")) {
      if (trace) LOG(WARNING) << "check: devtools closing";
      frontend->Close();
      return;
    }
    frontend->label_ = action;
    if (command == DevToolsCommand::kConsole) frontend->panel = "console";
    if (command == DevToolsCommand::kInspect) frontend->panel = "elements";
    const std::string script = core::DevToolsScript(action, frontend->up());
    if (frontend->up()) {
      frontend->Run(script);
    } else {
      frontend->Wait(script);
    }
    host->ShowDevTools(CefWindowInfo(), frontend, CefBrowserSettings(), CefPoint());
    return;
  }
  frontend = new Frontend(id, trace);
  frontend->label_ = action;
  if (command == DevToolsCommand::kConsole) frontend->panel = "console";
  if (command == DevToolsCommand::kInspect) frontend->panel = "elements";
  frontend->Wait(core::DevToolsScript(action, false));
  Frontends()[id] = frontend;
  if (trace) LOG(WARNING) << "check: devtools opening" << (*action ? std::string(" for ") + action : std::string());
  CefWindowInfo info;
  host->ShowDevTools(info, frontend, CefBrowserSettings(), CefPoint());
}

}  // namespace argo
