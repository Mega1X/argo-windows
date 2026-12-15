// Ask About This Page (the Mac's page assistant): a narrow window beside the browser window with Argo's own Ask page
// for the page it was opened on. Each request the page makes (a question, a summary, a passage to find) goes to
// `on_request`; Show puts the answer on the page. Escape closes it. One at a time: opening it again starts over.
#pragma once

#include <functional>
#include <string>

#include "include/cef_client.h"
#include "include/views/cef_browser_view.h"
#include "include/views/cef_window.h"

namespace argo {

class AskWindow : public CefWindowDelegate,
                    public CefBrowserViewDelegate,
                    public CefClient,
                    public CefDisplayHandler,
                    public CefLifeSpanHandler {
 public:
  // A request from the page: {"ask", question}, {"summary", "1"} or {"find", text}, as AskPageRequest gives them.
  using Changed = std::function<void(const std::string& key, const std::string& value)>;

  // The Ask page on `url` (AskPageUrl, made with `token`), at the right of `beside` (screen bounds).
  static void Open(const std::string& url, const std::string& token, const CefRect& beside, Changed on_change);
  static void CloseOpen();
  static bool IsOpen();
  // Runs `script` (AskPageUpdate) on the open window's page.
  static void Run(const std::string& script);

  // CefWindowDelegate
  void OnWindowCreated(CefRefPtr<CefWindow> window) override;
  void OnWindowDestroyed(CefRefPtr<CefWindow> window) override;
  bool CanMaximize(CefRefPtr<CefWindow> window) override { return false; }
  bool OnAccelerator(CefRefPtr<CefWindow> window, int command_id) override;
  CefSize GetMinimumSize(CefRefPtr<CefView> view) override { return CefSize(320, 360); }

  // CefBrowserViewDelegate
  cef_runtime_style_t GetBrowserRuntimeStyle() override { return CEF_RUNTIME_STYLE_ALLOY; }

  // CefClient
  CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
  CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }

  // CefDisplayHandler: the page's requests, as its own fragment.
  void OnAddressChange(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, const CefString& url) override;

  // CefLifeSpanHandler: the Ask page opens nothing.
  bool OnBeforePopup(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int popup_id,
                     const CefString& target_url, const CefString& target_frame_name,
                     CefLifeSpanHandler::WindowOpenDisposition target_disposition, bool user_gesture,
                     const CefPopupFeatures& popupFeatures, CefWindowInfo& windowInfo, CefRefPtr<CefClient>& client,
                     CefBrowserSettings& settings, CefRefPtr<CefDictionaryValue>& extra_info,
                     bool* no_javascript_access) override {
    return true;
  }

 private:
  AskWindow(std::string url, std::string token, const CefRect& beside, Changed on_change)
      : url_(std::move(url)), token_(std::move(token)), beside_(beside), on_change_(std::move(on_change)) {}

  std::string url_;
  std::string token_;
  CefRect beside_;
  Changed on_change_;
  CefRefPtr<CefWindow> window_;
  CefRefPtr<CefBrowserView> page_;

  IMPLEMENT_REFCOUNTING(AskWindow);
};

}  // namespace argo
