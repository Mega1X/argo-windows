// Little Window (the Mac's, after Arc's Little Arc): a small window of one page with a
// bar above it, its address and "Open in <space>", which moves the page into the
// browser window of that space as a Today tab. New Little Window (Ctrl+Alt+N, the
// Mac's ⌥⌘N) opens one, Close Little Windows closes them all.
#pragma once

#include <chrono>
#include <string>
#include <vector>

#include "core/argocore.h"
#include "core/bar_reveal.h"
#include "include/cef_client.h"
#include "include/views/cef_browser_view.h"
#include "include/cef_menu_model.h"
#include "include/views/cef_label_button.h"
#include "include/views/cef_box_layout.h"
#include "include/views/cef_menu_button.h"
#include "include/views/cef_menu_button_delegate.h"
#include "include/views/cef_overlay_controller.h"
#include "include/views/cef_panel.h"
#include "include/views/cef_textfield.h"
#include "include/views/cef_window.h"
#include "shell/full_screen_hint.h"
#include "shell/page_asks.h"
#include "shell/request_filter.h"

namespace argo {

class LittleWindow : public CefWindowDelegate,
                     public CefBrowserViewDelegate,
                     public CefMenuButtonDelegate,
                     public CefMenuModelDelegate,
                     public CefTextfieldDelegate,
                     public CefClient,
                     public CefContextMenuHandler,
                     public CefDisplayHandler,
                     public CefKeyboardHandler,
                     public CefLifeSpanHandler,
                     public CefLoadHandler {
 public:
  // A Little Window on `url` (empty: a blank page, with the cursor in its address),
  // whose "Open in" names `space`, the space of the browser window used last.
  // `checking`: the website check's steps go to the log from it too.
  static void Open(const std::string& url, const std::string& space, bool checking);
  // The same for a link from another app: in the profile picked for its site in a Little Window before, if any.
  static void OpenLink(const std::string& url, const std::string& last_used, bool checking);
  // Close Little Windows, and Quit.
  static void CloseAll();
  // How many are open: Argo goes on while one is.
  static size_t Count();

  // CefWindowDelegate
  void OnWindowCreated(CefRefPtr<CefWindow> window) override;
  void OnWindowDestroyed(CefRefPtr<CefWindow> window) override;
  void OnThemeChanged(CefRefPtr<CefView> view) override;
  void OnWindowActivationChanged(CefRefPtr<CefWindow> window, bool active) override;
  bool CanClose(CefRefPtr<CefWindow> window) override;
  CefSize GetMinimumSize(CefRefPtr<CefView> view) override;
  CefSize GetPreferredSize(CefRefPtr<CefView> view) override;

  // CefBrowserViewDelegate
  cef_runtime_style_t GetBrowserRuntimeStyle() override { return CEF_RUNTIME_STYLE_ALLOY; }

  // CefMenuButtonDelegate: the "Open in" menu, by the button's chevron, and the profiles'.
  void OnMenuButtonPressed(CefRefPtr<CefMenuButton> menu_button, const CefPoint& screen_point,
                           CefRefPtr<CefMenuButtonPressedLock> button_pressed_lock) override;

  // CefMenuModelDelegate: a space or a profile picked in one.
  void ExecuteCommand(CefRefPtr<CefMenuModel> menu_model, int command_id, cef_event_flags_t event_flags) override;
  void MenuClosed(CefRefPtr<CefMenuModel> menu_model) override;

  // CefButtonDelegate
  void OnButtonPressed(CefRefPtr<CefButton> button) override;
  void OnButtonStateChanged(CefRefPtr<CefButton> button) override;

  // CefTextfieldDelegate
  bool OnKeyEvent(CefRefPtr<CefTextfield> textfield, const CefKeyEvent& event) override;

  // CefClient
  CefRefPtr<CefContextMenuHandler> GetContextMenuHandler() override { return this; }
  CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
  CefRefPtr<CefKeyboardHandler> GetKeyboardHandler() override { return this; }
  CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
  CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }
  CefRefPtr<CefRequestHandler> GetRequestHandler() override { return request_filter_; }
  CefRefPtr<CefPermissionHandler> GetPermissionHandler() override { return asks_; }

  // CefContextMenuHandler: a right click on the page.
  void OnBeforeContextMenu(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, CefRefPtr<CefContextMenuParams> params,
                           CefRefPtr<CefMenuModel> model) override;
  bool OnContextMenuCommand(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, CefRefPtr<CefContextMenuParams> params,
                            int command_id, EventFlags event_flags) override;

  // CefDisplayHandler
  void OnAddressChange(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, const CefString& url) override;
  void OnTitleChange(CefRefPtr<CefBrowser> browser, const CefString& title) override;
  // The page fills the screen, or stops: the bar goes and the window with it.
  void OnFullscreenModeChange(CefRefPtr<CefBrowser> browser, bool fullscreen) override;

  // CefKeyboardHandler
  bool OnPreKeyEvent(CefRefPtr<CefBrowser> browser, const CefKeyEvent& event, CefEventHandle os_event,
                     bool* is_keyboard_shortcut) override;

  // CefLifeSpanHandler
  bool OnBeforePopup(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int popup_id,
                     const CefString& target_url, const CefString& target_frame_name,
                     CefLifeSpanHandler::WindowOpenDisposition target_disposition, bool user_gesture,
                     const CefPopupFeatures& popupFeatures, CefWindowInfo& windowInfo, CefRefPtr<CefClient>& client,
                     CefBrowserSettings& settings, CefRefPtr<CefDictionaryValue>& extra_info,
                     bool* no_javascript_access) override;
  bool DoClose(CefRefPtr<CefBrowser> browser) override;
  void OnBeforeClose(CefRefPtr<CefBrowser> browser) override;

  // CefLoadHandler
  void OnLoadStart(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, TransitionType transition_type) override;
  void OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int http_status_code) override;

 private:
  LittleWindow(const std::string& url, const std::string& space, bool checking);

  // Its keys, from the bar or the page: true when one was taken.
  bool TakeKey(const CefKeyEvent& event);
  // "Open in <space>": the page goes to that space's Today, and this window closes.
  void OpenInSpace();
  void ShowAddress();
  // The page loads again in that profile, which is remembered for its site.
  void ChangeProfile(const core::ProfileInfo& profile);
  // Settings > Little Window: the toolbar floats over the page, out of sight until the pointer is at the top.
  void FloatBar();
  void WatchBar();
  void ShowBar(bool shown);
  // Settings > Little Window: it closes once unused for as long as that says.
  void WatchIdle();
  CefRefPtr<CefBrowser> Browser() const;

  std::string url_;
  std::string space_;
  bool checking_ = false;
  bool closing_ = false;
  bool in_front_ = false;
  std::chrono::steady_clock::time_point last_used_ = std::chrono::steady_clock::now();
  bool moved_ = false;
  bool sent_off_ = false;  // its page was told to close without asking
  int opened_width_ = 0, opened_height_ = 0;  // a size it opened at isn't the person's choice  // its page went to a browser window: it closes without asking
  CefRefPtr<CefWindow> window_;
  CefRefPtr<CefPanel> bar_;
  CefRefPtr<CefTextfield> address_;
  // The bar's look goes with its field's.
  bool DarkField();
  cef_color_t BarColor();
  void PaintBar();
  CefRefPtr<CefLabelButton> open_in_;
  CefRefPtr<CefMenuButton> open_in_menu_;  // the chevron: every space to open the page in
  std::vector<std::string> menu_spaces_;     // the shown menu's spaces, by command id
  CefRefPtr<CefMenuButton> profile_button_;  // the page's profile, once there is more than one
  std::vector<core::ProfileInfo> menu_profiles_;
  std::string profile_;                      // the page's, by its Chromium folder; empty for Default
  std::string opened_url_;                   // the link it opened, or the address typed in it
  bool menu_open_ = false;
  CefRefPtr<CefBoxLayout> layout_;
  CefRefPtr<CefOverlayController> bar_overlay_;  // while the toolbar floats
  core::BarReveal reveal_;
  std::vector<CefRefPtr<CefBrowserView>> retiring_;  // pages of a profile left, until they have closed
  CefRefPtr<CefBrowserView> page_;
  CefRefPtr<RequestFilter> request_filter_;
  CefRefPtr<PageAsks> asks_;  // what its page asks for
  FullScreenHint full_screen_hint_;

  IMPLEMENT_REFCOUNTING(LittleWindow);
};

}  // namespace argo
