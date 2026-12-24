// New Boost's editor (the Mac's BoostEditor): a narrow window beside the browser window with Argo's own page of the
// site's boost. Each change the page makes goes to `on_change`, which saves it and puts it on the site's pages at
// once; Delete Boost closes the window. Escape closes it too. One at a time: opening it again shows the new boost.
#pragma once

#include <functional>
#include <string>

#include "include/cef_client.h"
#include "include/views/cef_browser_view.h"
#include "include/views/cef_window.h"

namespace argo {

class BoostWindow : public CefWindowDelegate,
                    public CefBrowserViewDelegate,
                    public CefClient,
                    public CefDisplayHandler,
                    public CefLifeSpanHandler {
 public:
  // A change from the page: its key and value ("hue", "180"), as BoostEditorChange gives them.
  using Changed = std::function<void(const std::string& key, const std::string& value)>;

  // The editor on `url` (BoostEditorPageUrl, made with `token`), at the right of `beside` (screen bounds).
  // The theme editor (ThemeEditorPageUrl) opens in it as well, as "Theme color".
  static void Open(const std::string& title, const std::string& url, const std::string& token, const CefRect& beside,
                   Changed on_change);
  // The welcome (WelcomePageUrl): wider, in the middle of `over`. Closed by the person, it says "closed" to `on_change`.
  static void OpenOver(const std::string& title, const std::string& url, const std::string& token, const CefRect& over,
                       Changed on_change);
  static void CloseOpen();
  static bool IsOpen();
  // Runs `script` in the editor's page (argoState, argoZapping).
  static void Run(const std::string& script);
  // In front again, with the keys, after something it did gave them to the browser window.
  static void TakeKeys();
  // Zap: the editor stays over the page clicked behind it.
  static void StayOnTop(bool on);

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

  // CefDisplayHandler: the page's changes, as its own fragment.
  void OnAddressChange(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, const CefString& url) override;

  // CefLifeSpanHandler: the editor opens nothing.
  bool OnBeforePopup(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int popup_id,
                     const CefString& target_url, const CefString& target_frame_name,
                     CefLifeSpanHandler::WindowOpenDisposition target_disposition, bool user_gesture,
                     const CefPopupFeatures& popupFeatures, CefWindowInfo& windowInfo, CefRefPtr<CefClient>& client,
                     CefBrowserSettings& settings, CefRefPtr<CefDictionaryValue>& extra_info,
                     bool* no_javascript_access) override {
    return true;
  }

 private:
  BoostWindow(std::string title, std::string url, std::string token, const CefRect& beside, Changed on_change)
      : title_(std::move(title)), url_(std::move(url)), token_(std::move(token)), beside_(beside), on_change_(std::move(on_change)) {}

  std::string title_;
  std::string url_;
  std::string token_;
  CefRect beside_;
  Changed on_change_;
  bool centered_ = false;
  CefRefPtr<CefWindow> window_;
  CefRefPtr<CefBrowserView> page_;

  IMPLEMENT_REFCOUNTING(BoostWindow);
};

}  // namespace argo
