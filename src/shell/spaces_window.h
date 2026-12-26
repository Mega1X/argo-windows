// Manage Spaces (the Mac's Spaces ▸ Manage Spaces…): a sheet over the window listing every space in the sidebar's
// order, with its icon, name and how many tabs it holds. A space's name switches to it; its arrows move it earlier
// or later, and the list follows at once; Edit and Delete take it to the space editor or Delete Space; New Space
// adds one. Done or Escape closes it.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "core/argocore.h"
#include "include/views/cef_label_button.h"
#include "include/views/cef_panel.h"
#include "include/views/cef_window.h"

namespace argo {

// What the sheet asks of the window that opened it.
struct SpacesWindowActions {
  std::function<std::vector<core::SpaceInfo>()> spaces;     // in the sidebar's order
  std::function<std::string()> shown;                       // the window's space
  std::function<void(const std::string&)> open;             // switch to it
  std::function<void(const std::string&, int)> move;       // to that place of the order
  std::function<void(const std::string&)> edit;             // the space editor for it
  std::function<void(const std::string&)> remove;           // Delete Space for it
  std::function<void()> add;                                // New Space
};

class SpacesWindow : public CefWindowDelegate, public CefButtonDelegate {
 public:
  static void Open(CefRefPtr<CefWindow> parent, SpacesWindowActions actions, bool checking);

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

  // CefButtonDelegate
  void OnButtonPressed(CefRefPtr<CefButton> button) override;

 private:
  enum class Act { kOpen, kEarlier, kLater, kEdit, kDelete };
  struct Pressable {
    Act act;
    std::string space;
    int index;  // the space's place in the order
  };

  SpacesWindow(CefRefPtr<CefWindow> parent, SpacesWindowActions actions, bool checking)
      : parent_(parent), actions_(std::move(actions)), checking_(checking) {}
  // The rows again, from the spaces as they are now; `focus`: the space whose button `act` takes the keys.
  void Fill(const std::string& focus, Act act);
  CefRefPtr<CefLabelButton> Button(const std::string& text, const std::string& name, const char* font,
                                   cef_color_t color, Act act, const std::string& space, int index);
  // Closes the sheet, then does `then` on the window.
  void CloseThen(std::function<void()> then);

  CefRefPtr<CefWindow> parent_;
  CefRefPtr<CefWindow> window_;
  CefRefPtr<CefPanel> rows_;
  CefRefPtr<CefLabelButton> add_;
  CefRefPtr<CefLabelButton> done_;
  SpacesWindowActions actions_;
  std::vector<Pressable> pressables_;  // by button id - kFirstId
  std::vector<CefRefPtr<CefLabelButton>> buttons_;
  bool checking_ = false;

  IMPLEMENT_REFCOUNTING(SpacesWindow);
};

}  // namespace argo
