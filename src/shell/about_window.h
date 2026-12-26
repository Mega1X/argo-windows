// About Argo (the Mac's Argo ▸ About Argo): a small window with Argo's icon, its version and engine, and where updates
// stand. Its button checks for one, and restarts Argo once one is ready. Escape closes it; opening it again brings the
// open one forward.
#pragma once

#include <string>

#include "include/views/cef_label_button.h"
#include "include/views/cef_window.h"

namespace argo {

// Copy Browser Info's lines: Argo's version and its engine's, then Windows'.
std::string ArgoInfo();

class AboutWindow : public CefWindowDelegate, public CefButtonDelegate {
 public:
  // `check`: it checks for updates at once (the menu's Check for updates…); else only when asked.
  // `checking`: the website check's, whose steps go to the log.
  static void Open(bool checking, bool check);
  // Argo's last window closed: this one goes too.
  static void CloseOpen();

  // CefWindowDelegate
  void OnWindowCreated(CefRefPtr<CefWindow> window) override;
  void OnWindowDestroyed(CefRefPtr<CefWindow> window) override;
  void OnThemeChanged(CefRefPtr<CefView> view) override;
  bool CanResize(CefRefPtr<CefWindow> window) override { return false; }
  bool CanMaximize(CefRefPtr<CefWindow> window) override { return false; }
  bool OnAccelerator(CefRefPtr<CefWindow> window, int command_id) override;

  // CefButtonDelegate
  void OnButtonPressed(CefRefPtr<CefButton> button) override;

 private:
  AboutWindow(bool checking, bool check) : checking_(checking), check_(check) {}

  // The line about updates, and what the button does about it.
  void Refresh();

  CefRefPtr<CefWindow> window_;
  CefRefPtr<CefLabelButton> updates_, act_, notes_, copy_;
  std::string shown_;
  bool checking_ = false;
  bool check_ = false;

  IMPLEMENT_REFCOUNTING(AboutWindow);
};

}  // namespace argo
