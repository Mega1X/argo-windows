// Site Controls (the Mac's site control center, ⌘E; Ctrl+E here): a sheet over the window for the page shown. Four
// actions on top (Share, New Boost or Copy URL, Capture Full Page, Capture in Portrait Mode), the site's boosts (a
// press turns one on or off, Edit opens it), the per-site switches (Developer Mode, Ad Blocking, Load pages early,
// Extra protection, Page first), then whether the connection is secure and a More menu (Clear Cache, Clear Cookies,
// Manage Boosts…, New Boost…, Privacy Snapshot). A switch changes at once and the sheet shows it; an action or a menu
// item closes the sheet first. Escape closes it.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "core/argocore.h"
#include "include/cef_menu_model.h"
#include "include/views/cef_label_button.h"
#include "include/views/cef_menu_button.h"
#include "include/views/cef_menu_button_delegate.h"
#include "include/views/cef_panel.h"
#include "include/views/cef_window.h"

namespace argo {

// What the sheet asks of the window that opened it.
struct SiteControlsActions {
  std::function<core::SiteControlsView()> view;                 // the page shown, as it is now
  std::function<void(const std::string&)> run;                  // a bar command, once the sheet has closed
  std::function<void(const std::string&)> toggle;               // a switch's key
  std::function<void(const core::BoostRow&)> toggle_boost;      // a boost on or off
  std::function<void(const std::string&)> edit_boost;           // a boost in the editor, once the sheet has closed
};

class SiteControls : public CefWindowDelegate, public CefMenuButtonDelegate, public CefMenuModelDelegate {
 public:
  static void Open(CefRefPtr<CefWindow> parent, SiteControlsActions actions, bool checking);
  // Closes the open sheet, if there is one.
  static void CloseOpen();

  // CefWindowDelegate
  void OnWindowCreated(CefRefPtr<CefWindow> window) override;
  void OnWindowDestroyed(CefRefPtr<CefWindow> window) override;
  void OnThemeChanged(CefRefPtr<CefView> view) override;
  CefRefPtr<CefWindow> GetParentWindow(CefRefPtr<CefWindow> window, bool* is_menu, bool* can_activate_menu) override {
    return parent_;
  }
  bool IsWindowModalDialog(CefRefPtr<CefWindow> window) override { return true; }
  bool CanResize(CefRefPtr<CefWindow> window) override { return false; }
  bool CanMinimize(CefRefPtr<CefWindow> window) override { return false; }
  bool CanMaximize(CefRefPtr<CefWindow> window) override { return false; }
  bool OnAccelerator(CefRefPtr<CefWindow> window, int command_id) override;

  // CefButtonDelegate (through CefMenuButtonDelegate)
  void OnButtonPressed(CefRefPtr<CefButton> button) override;
  // CefMenuButtonDelegate: More.
  void OnMenuButtonPressed(CefRefPtr<CefMenuButton> menu_button, const CefPoint& screen_point,
                           CefRefPtr<CefMenuButtonPressedLock> button_pressed_lock) override;
  // CefMenuModelDelegate: an item of More.
  void ExecuteCommand(CefRefPtr<CefMenuModel> menu_model, int command_id, cef_event_flags_t event_flags) override;

 private:
  enum class Act { kRun, kSwitch, kBoost, kEditBoost };
  struct Pressable {
    Act act;
    std::string id;  // a command id, a switch's key, or a boost's id
  };

  SiteControls(CefRefPtr<CefWindow> parent, SiteControlsActions actions, bool checking)
      : parent_(parent), actions_(std::move(actions)), checking_(checking) {}
  // Everything again from the page as it is now; `focus`: the id whose button takes the keys.
  void Fill(const std::string& focus);
  // Fill, once the press that asked for it has returned.
  void Refill(const std::string& focus);
  CefRefPtr<CefLabelButton> Button(const std::string& text, const std::string& name, const char* font,
                                   cef_color_t color, Act act, const std::string& id);
  CefRefPtr<CefPanel> Section(const std::string& title);
  // Closes the sheet, then does `then` on the window.
  void CloseThen(std::function<void()> then);

  CefRefPtr<CefWindow> parent_;
  CefRefPtr<CefWindow> window_;
  CefRefPtr<CefPanel> body_;
  CefRefPtr<CefMenuButton> more_;
  SiteControlsActions actions_;
  core::SiteControlsView shown_;
  std::vector<Pressable> pressables_;  // by button id - kFirstId
  std::vector<CefRefPtr<CefLabelButton>> buttons_;
  bool checking_ = false;

  IMPLEMENT_REFCOUNTING(SiteControls);
};

}  // namespace argo
