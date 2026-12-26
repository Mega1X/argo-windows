// Help ▸ Essential Keyboard Shortcuts (the Mac's EssentialShortcutsWindow): a small window at the top right of the
// screen, above the others, with the five shortcuts that matter most and their keys. Escape closes it; opening it
// again brings the open one forward.
#pragma once

#include "include/views/cef_label_button.h"
#include "include/views/cef_panel.h"
#include "include/views/cef_window.h"

namespace argo {

class EssentialsWindow : public CefWindowDelegate, public CefButtonDelegate {
 public:
  // `checking`: its rows go to the website check's log.
  static void Open(bool checking);

  // CefWindowDelegate
  void OnWindowCreated(CefRefPtr<CefWindow> window) override;
  void OnWindowDestroyed(CefRefPtr<CefWindow> window) override;
  void OnThemeChanged(CefRefPtr<CefView> view) override;
  bool CanResize(CefRefPtr<CefWindow> window) override { return false; }
  bool CanMaximize(CefRefPtr<CefWindow> window) override { return false; }
  bool OnAccelerator(CefRefPtr<CefWindow> window, int command_id) override;

  // CefButtonDelegate: the rows are words, and pressing them does nothing.
  void OnButtonPressed(CefRefPtr<CefButton> button) override {}

 private:
  explicit EssentialsWindow(bool checking) : checking_(checking) {}

  CefRefPtr<CefWindow> window_;
  bool checking_ = false;

  IMPLEMENT_REFCOUNTING(EssentialsWindow);
};

}  // namespace argo
