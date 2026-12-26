// The lookalike sign-in guard's sheet (the Mac's SignInWarningSheet): over the window, it says the page may not be
// the site it looks like, with a button to go to the real site and one to stay. Escape stays. With no stay words it
// has one button (a password used on another site: OK).
#pragma once

#include <functional>
#include <optional>
#include <string>

#include "include/views/cef_label_button.h"
#include "include/views/cef_window.h"

namespace argo {

class SignInWarning : public CefWindowDelegate, public CefButtonDelegate {
 public:
  // `chose`: true for the go button, false for stay (or the sheet closed another way).
  static void Open(CefRefPtr<CefWindow> parent, const std::string& title, const std::string& detail,
                   const std::string& go, const std::string& stay, bool checking, std::function<void(bool)> chose);
  // A question asked while the person may be typing (whether an agent may use Argo): `stay` has the keys, so no
  // Return meant for a page says yes. `answered`: nothing when the sheet was closed without an answer.
  static void Ask(CefRefPtr<CefWindow> parent, const std::string& title, const std::string& detail,
                  const std::string& go, const std::string& stay, bool checking,
                  std::function<void(std::optional<bool>)> answered);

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
  SignInWarning(CefRefPtr<CefWindow> parent, const std::string& title, const std::string& detail,
                const std::string& go, const std::string& stay, bool checking, std::function<void(bool)> chose)
      : parent_(parent), title_(title), detail_(detail), go_text_(go), stay_text_(stay), checking_(checking),
        chose_(std::move(chose)) {}
  void Choose(bool go);
  void Closed();

  CefRefPtr<CefWindow> parent_;
  CefRefPtr<CefWindow> window_;
  CefRefPtr<CefLabelButton> go_;
  CefRefPtr<CefLabelButton> stay_;
  std::string title_, detail_, go_text_, stay_text_;
  bool checking_ = false;
  bool chosen_ = false;
  std::function<void(bool)> chose_;
  std::function<void(std::optional<bool>)> answered_;

  IMPLEMENT_REFCOUNTING(SignInWarning);
};

}  // namespace argo
