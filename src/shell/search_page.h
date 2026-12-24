// Instant Links' hidden page (the Mac's InstantLinksPage): loads a results page out of sight, in the space's
// profile, runs a script once it has loaded and hands back the string the script resolves to. Closed afterwards;
// the answer is empty when the page never loads, the script fails or the time runs out.
#pragma once

#include <functional>
#include <string>

#include "include/cef_client.h"
#include "include/cef_request_context.h"
#include "include/views/cef_browser_view.h"
#include "include/views/cef_panel.h"

namespace argo {

class SearchPage : public CefBrowserViewDelegate,
                   public CefClient,
                   public CefDisplayHandler,
                   public CefLifeSpanHandler,
                   public CefLoadHandler {
 public:
  using Done = std::function<void(const std::string& answer)>;

  // Loads `url` in a hidden view added to `host`, runs `script` (an expression that resolves to a string) once it
  // has loaded, and calls `done` once, within `timeout_ms`.
  static void Read(CefRefPtr<CefPanel> host, const std::string& url, const std::string& script,
                   CefRefPtr<CefRequestContext> context, int timeout_ms, Done done);

  // CefBrowserViewDelegate
  cef_runtime_style_t GetBrowserRuntimeStyle() override { return CEF_RUNTIME_STYLE_ALLOY; }

  // CefClient
  CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
  CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
  CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }

  // CefDisplayHandler: the script's answer comes back as a console line with this page's own mark.
  bool OnConsoleMessage(CefRefPtr<CefBrowser> browser, cef_log_severity_t level, const CefString& message,
                        const CefString& source, int line) override;

  // CefLifeSpanHandler: it opens nothing, plays nothing, and its view goes when it closes.
  void OnAfterCreated(CefRefPtr<CefBrowser> browser) override;
  // Its view leaves the window and the page goes with it: the engine's default would close the window it is in.
  bool DoClose(CefRefPtr<CefBrowser> browser) override;
  void OnBeforeClose(CefRefPtr<CefBrowser> browser) override;
  bool OnBeforePopup(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int popup_id,
                     const CefString& target_url, const CefString& target_frame_name,
                     CefLifeSpanHandler::WindowOpenDisposition target_disposition, bool user_gesture,
                     const CefPopupFeatures& popupFeatures, CefWindowInfo& windowInfo, CefRefPtr<CefClient>& client,
                     CefBrowserSettings& settings, CefRefPtr<CefDictionaryValue>& extra_info,
                     bool* no_javascript_access) override {
    return true;
  }

  // CefLoadHandler
  void OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int httpStatusCode) override;
  void OnLoadError(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, ErrorCode errorCode,
                   const CefString& errorText, const CefString& failedUrl) override;

 private:
  SearchPage(std::string script, Done done);
  void Finish(const std::string& answer);

  std::string script_;
  std::string mark_;
  Done done_;
  bool ran_ = false;
  bool finished_ = false;
  CefRefPtr<CefPanel> host_;
  CefRefPtr<CefBrowserView> view_;
  CefRefPtr<CefBrowser> browser_;

  IMPLEMENT_REFCOUNTING(SearchPage);
};

}  // namespace argo
