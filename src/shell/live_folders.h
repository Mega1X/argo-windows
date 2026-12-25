// Live folders' plugins (resources/live-folder-plugins): a hidden page that may load nothing runs a plugin's script,
// and each fetch the script asks for is made here, with the folder's profile's cookies, if the caller permits it.
#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "include/cef_client.h"
#include "include/cef_request_context.h"
#include "include/views/cef_browser_view.h"
#include "include/views/cef_panel.h"

namespace argo {

// The bundled plugins, beside argo.exe.
std::filesystem::path LivePluginsFolder();

class LivePage : public CefBrowserViewDelegate,
                 public CefClient,
                 public CefDisplayHandler,
                 public CefLifeSpanHandler,
                 public CefLoadHandler {
 public:
  // The script for a page whose lines start with `mark` (LiveRefresh, LiveAddScript).
  using Script = std::function<std::string(const std::string& mark)>;
  // Whether `ask` (its JSON) may go to `url` ("" for the address it names): fills in the address and the headers.
  using Permit = std::function<bool(const std::string& ask, std::string& url, std::vector<std::string>& headers)>;
  // The script's result, a JSON object; empty when it never came.
  using Done = std::function<void(const std::string& answer)>;

  static void Run(CefRefPtr<CefPanel> host, const Script& script, Permit permit, CefRefPtr<CefRequestContext> context,
                  Done done);

  // CefBrowserViewDelegate
  cef_runtime_style_t GetBrowserRuntimeStyle() override { return CEF_RUNTIME_STYLE_ALLOY; }

  // CefClient
  CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
  CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
  CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }

  // CefDisplayHandler: what the script says, as console lines with this page's mark.
  bool OnConsoleMessage(CefRefPtr<CefBrowser> browser, cef_log_severity_t level, const CefString& message,
                        const CefString& source, int line) override;

  // CefLifeSpanHandler: it opens nothing, and its view goes when it closes.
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

 private:
  LivePage(Permit permit, CefRefPtr<CefRequestContext> context, Done done);
  void Fetch(const std::string& ask);
  void Hop(const std::string& ask, const std::string& url, int redirects);
  void Answer(int status, const std::string& url, const std::string& body);
  void Finish(const std::string& answer);

  std::string script_;
  std::string mark_;
  Permit permit_;
  CefRefPtr<CefRequestContext> context_;
  Done done_;
  std::string parts_;  // a line that comes in several, so far
  int fetches_ = 0;
  bool ran_ = false;
  bool finished_ = false;
  CefRefPtr<CefPanel> host_;
  CefRefPtr<CefBrowserView> view_;
  CefRefPtr<CefBrowser> browser_;

  IMPLEMENT_REFCOUNTING(LivePage);
};

// One GET of `url` with the profile's cookies: its status, 0 when nothing came, and its body. A redirect isn't followed.
void FetchSignedIn(const std::string& url, CefRefPtr<CefRequestContext> context,
                   std::function<void(int status, const std::string& body)> got);

}  // namespace argo
