// Privacy Snapshot (the Mac's View menu): a small sheet over the window that says what protects the page shown,
// at the moment it was opened: its address scheme, engine and browsing mode, then the privacy preferences that
// apply to it. Done, Return or Escape closes it.
#pragma once

#include <string>

#include "core/argocore.h"
#include "include/views/cef_label_button.h"
#include "include/views/cef_panel.h"
#include "include/views/cef_window.h"

namespace argo {

class PrivacySnapshot : public CefWindowDelegate, public CefButtonDelegate {
 public:
  // Opens the snapshot of `rows` over `parent`. `checking`: its rows go to the website check's log.
  static void Open(CefRefPtr<CefWindow> parent, const core::PrivacySnapshotRows& rows, bool checking);

  // CefWindowDelegate
  void OnWindowCreated(CefRefPtr<CefWindow> window) override;
  void OnWindowDestroyed(CefRefPtr<CefWindow> window) override;
  void OnThemeChanged(CefRefPtr<CefView> view) override;
  CefRefPtr<CefWindow> GetParentWindow(CefRefPtr<CefWindow> window, bool* is_menu, bool* can_activate_menu) override;
  bool IsWindowModalDialog(CefRefPtr<CefWindow> window) override { return true; }
  bool CanResize(CefRefPtr<CefWindow> window) override { return false; }
  bool CanMinimize(CefRefPtr<CefWindow> window) override { return false; }
  bool CanMaximize(CefRefPtr<CefWindow> window) override { return false; }
  bool OnAccelerator(CefRefPtr<CefWindow> window, int command_id) override;

  // CefButtonDelegate
  void OnButtonPressed(CefRefPtr<CefButton> button) override;

 private:
  PrivacySnapshot(CefRefPtr<CefWindow> parent, const core::PrivacySnapshotRows& rows, bool checking);
  CefRefPtr<CefPanel> Rows(const std::vector<std::pair<std::string, std::string>>& rows);

  CefRefPtr<CefWindow> parent_;
  CefRefPtr<CefWindow> window_;
  CefRefPtr<CefLabelButton> done_;
  core::PrivacySnapshotRows rows_;
  bool checking_ = false;

  IMPLEMENT_REFCOUNTING(PrivacySnapshot);
};

}  // namespace argo
