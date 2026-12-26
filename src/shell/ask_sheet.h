// A page's question to the person: a small window over Argo's with a title, a line of detail and two buttons, and for
// a server's sign-in a user name and a password. It isn't modal: another tab can be shown while it waits. The button
// that says no has the keys, Escape or its close button answers nothing, and a press in the first half second isn't
// taken, so a page can't put a question under a click already on its way.
#pragma once

#include <chrono>
#include <functional>
#include <string>

#include "core/argocore.h"
#include "include/views/cef_label_button.h"
#include "include/views/cef_textfield.h"
#include "include/views/cef_window.h"

namespace argo {

enum class AskAnswer { kYes, kNo, kDismissed };

class AskSheet : public CefWindowDelegate, public CefButtonDelegate, public CefTextfieldDelegate {
 public:
  // The user name and password are empty unless `sign_in`.
  using Answered = std::function<void(AskAnswer, const std::string& user, const std::string& password)>;

  static CefRefPtr<AskSheet> Open(CefRefPtr<CefWindow> parent, const core::PageQuestion& question, bool sign_in,
                                  bool checking, Answered answered);
  // Goes without an answer (its tab went behind, or its page left).
  void Withdraw();

  // CefWindowDelegate
  void OnWindowCreated(CefRefPtr<CefWindow> window) override;
  void OnWindowDestroyed(CefRefPtr<CefWindow> window) override;
  void OnThemeChanged(CefRefPtr<CefView> view) override;
  CefRefPtr<CefWindow> GetParentWindow(CefRefPtr<CefWindow> window, bool* is_menu, bool* can_activate_menu) override {
    return parent_;
  }
  bool CanResize(CefRefPtr<CefWindow> window) override { return false; }
  bool CanMinimize(CefRefPtr<CefWindow> window) override { return false; }
  bool CanMaximize(CefRefPtr<CefWindow> window) override { return false; }
  bool OnAccelerator(CefRefPtr<CefWindow> window, int command_id) override;

  // CefButtonDelegate
  void OnButtonPressed(CefRefPtr<CefButton> button) override;

  // CefTextfieldDelegate: Return in a field signs in.
  bool OnKeyEvent(CefRefPtr<CefTextfield> textfield, const CefKeyEvent& event) override;
  CefSize GetPreferredSize(CefRefPtr<CefView> view) override;

 private:
  AskSheet(CefRefPtr<CefWindow> parent, const core::PageQuestion& question, bool sign_in, bool checking,
           Answered answered)
      : parent_(parent), question_(question), sign_in_(sign_in), checking_(checking), answered_(std::move(answered)) {}
  void Answer(AskAnswer answer);

  CefRefPtr<CefWindow> parent_;
  CefRefPtr<CefWindow> window_;
  CefRefPtr<CefLabelButton> yes_, no_;
  CefRefPtr<CefTextfield> user_, password_;
  core::PageQuestion question_;
  bool sign_in_ = false;
  bool checking_ = false;
  std::chrono::steady_clock::time_point shown_at_;
  Answered answered_;  // empty once answered

  IMPLEMENT_REFCOUNTING(AskSheet);
};

}  // namespace argo
