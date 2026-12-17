// Page Lens's own page (the Mac's View ▸ Page Lens): a small Alloy-style page over the tab that shows the magnified
// picture and reports drags, keys and its close button as console lines starting with a mark of the window's.
#pragma once

#include <functional>
#include <string>

#include "include/cef_keyboard_handler.h"

#include "include/cef_client.h"
#include "include/views/cef_browser_view.h"

namespace argo {

// The arrow key's name for a Windows key code ("ArrowLeft"), empty for another key.
std::string LensKeyName(int code);

class LensPage : public CefBrowserViewDelegate,
                 public CefClient,
                 public CefDisplayHandler,
                 public CefKeyboardHandler,
                 public CefLifeSpanHandler,
                 public CefLoadHandler {
 public:
  // `said` gets each line after the mark ("drawn", "move dx dy", "key ArrowLeft shift", "close"); `loaded` runs when
  // the page is ready for its first picture.
  LensPage(std::string mark, std::function<void(const std::string&)> said, std::function<void()> loaded)
      : mark_(std::move(mark)), said_(std::move(said)), loaded_(std::move(loaded)) {}

  cef_runtime_style_t GetBrowserRuntimeStyle() override { return CEF_RUNTIME_STYLE_ALLOY; }
  CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
  CefRefPtr<CefKeyboardHandler> GetKeyboardHandler() override { return this; }
  CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
  CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }

  bool OnConsoleMessage(CefRefPtr<CefBrowser> browser, cef_log_severity_t level, const CefString& message,
                        const CefString& source, int line) override;
  void OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int http_status_code) override;
  // The arrow keys and Escape, taken before the page: said as "key ArrowLeft [shift]" and "close".
  bool OnPreKeyEvent(CefRefPtr<CefBrowser> browser, const CefKeyEvent& event, CefEventHandle os_event,
                     bool* is_keyboard_shortcut) override;
  bool OnBeforePopup(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int popup_id,
                     const CefString& target_url, const CefString& target_frame_name,
                     CefLifeSpanHandler::WindowOpenDisposition target_disposition, bool user_gesture,
                     const CefPopupFeatures& popupFeatures, CefWindowInfo& windowInfo, CefRefPtr<CefClient>& client,
                     CefBrowserSettings& settings, CefRefPtr<CefDictionaryValue>& extra_info,
                     bool* no_javascript_access) override {
    return true;
  }

  // The window closed the lens: nothing more is reported.
  void Detach() {
    said_ = nullptr;
    loaded_ = nullptr;
  }

 private:
  std::string mark_;
  std::function<void(const std::string&)> said_;
  std::function<void()> loaded_;
  IMPLEMENT_REFCOUNTING(LensPage);
};

}  // namespace argo
