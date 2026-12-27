#include "shell/sign_in_warning.h"

#include "shell/app_icon.h"
#include "shell/window_fit.h"
#include <algorithm>

#include "include/base/cef_logging.h"
#include "include/views/cef_box_layout.h"
#include "include/views/cef_panel.h"
#include "include/wrapper/cef_helpers.h"

namespace argo {

namespace {

constexpr int kKeyEscape = 0x1B;
constexpr int kStay = 1;
constexpr int kWidth = 420;
constexpr cef_color_t kSheet = 0xFFFFFFFF;
constexpr cef_color_t kInk = 0xFF111827;        // Ink
constexpr cef_color_t kSecondary = 0xFF4B5563;  // secondary words
constexpr cef_color_t kAegean = 0xFF1F4E79;     // Aegean, the way to the real site

}  // namespace

// static
void SignInWarning::Open(CefRefPtr<CefWindow> parent, const std::string& title, const std::string& detail,
                         const std::string& go, const std::string& stay, bool checking,
                         std::function<void(bool)> chose) {
  CEF_REQUIRE_UI_THREAD();
  if (!parent) return;
  CefWindow::CreateTopLevelWindow(new SignInWarning(parent, title, detail, go, stay, checking, std::move(chose)));
}

// static
void SignInWarning::Ask(CefRefPtr<CefWindow> parent, const std::string& title, const std::string& detail,
                        const std::string& go, const std::string& stay, bool checking,
                        std::function<void(std::optional<bool>)> answered) {
  CEF_REQUIRE_UI_THREAD();
  if (!parent) return;
  CefRefPtr<SignInWarning> sheet = new SignInWarning(parent, title, detail, go, stay, checking, nullptr);
  sheet->answered_ = std::move(answered);
  CefWindow::CreateTopLevelWindow(sheet);
}

void SignInWarning::OnWindowCreated(CefRefPtr<CefWindow> window) {
  SetArgoIcon(window);
  window_ = window;
  window->SetTitle(title_);
  CefBoxLayoutSettings column;
  column.horizontal = false;
  column.inside_border_insets = {22, 22, 18, 22};
  column.between_child_spacing = 10;
  column.cross_axis_alignment = CEF_AXIS_ALIGNMENT_STRETCH;
  window->SetToBoxLayout(column);
  window->SetBackgroundColor(kSheet);

  CefRefPtr<CefLabelButton> title = CefLabelButton::CreateLabelButton(this, title_);
  title->SetEnabledTextColors(kInk);
  title->SetFontList("Segoe UI, Bold 18px");
  title->SetFocusable(false);
  title->SetInkDropEnabled(false);
  window->AddChildView(title);
  // CEF has no label that wraps: each line of the words is one, and the sheet is as wide as the longest.
  for (size_t from = 0; from <= detail_.size();) {
    const size_t end = (std::min)(detail_.find('\n', from), detail_.size());
    const std::string words = detail_.substr(from, end - from);
    from = end + 1;
    CefRefPtr<CefLabelButton> detail = CefLabelButton::CreateLabelButton(this, words);
    detail->SetEnabledTextColors(kSecondary);
    detail->SetFontList("Segoe UI, 13px");
    detail->SetFocusable(false);
    detail->SetInkDropEnabled(false);
    detail->SetAccessibleName(words);
    window->AddChildView(detail);
  }

  CefRefPtr<CefPanel> buttons = ColoredPanel(kSheet);
  CefBoxLayoutSettings line;
  line.horizontal = true;
  line.main_axis_alignment = CEF_AXIS_ALIGNMENT_END;
  line.between_child_spacing = 12;
  buttons->SetToBoxLayout(line);
  if (!stay_text_.empty()) {
    stay_ = CefLabelButton::CreateLabelButton(this, stay_text_);
    stay_->SetEnabledTextColors(kSecondary);
    stay_->SetFontList("Segoe UI, Semi-Bold 13px");
  }
  go_ = CefLabelButton::CreateLabelButton(this, go_text_);
  go_->SetEnabledTextColors(kAegean);
  go_->SetFontList("Segoe UI, Semi-Bold 13px");
  // No stay button for a sheet with one answer (a password used on another site).
  if (stay_) buttons->AddChildView(stay_);
  buttons->AddChildView(go_);
  window->AddChildView(buttons);

  window->SetAccelerator(kStay, kKeyEscape, false, false, false, false);
  CenterInFront(window, SizeAroundContents(window, kWidth, 180));
  window->Show();
  FitWindow(window, kWidth, 180, "sign-in guard", checking_);
  // The way to the real site has the keys: Return takes it.
  (answered_ && stay_ ? stay_ : go_)->RequestFocus();
  if (checking_) {
    LOG(WARNING) << "check: sign-in guard: " << title_ << " / " << go_text_
                 << (stay_text_.empty() ? std::string() : " / " + stay_text_);
  }
}

void SignInWarning::OnThemeChanged(CefRefPtr<CefView> view) {
  KeepSheetColor(view, kSheet);
}

void SignInWarning::OnWindowDestroyed(CefRefPtr<CefWindow> window) {
  Closed();
  window_ = nullptr;
  parent_ = nullptr;
  go_ = nullptr;
  stay_ = nullptr;
}

bool SignInWarning::OnAccelerator(CefRefPtr<CefWindow> window, int command_id) {
  if (command_id != kStay) return false;
  Closed();
  window->Close();
  return true;
}

void SignInWarning::OnButtonPressed(CefRefPtr<CefButton> button) {
  const bool go = go_ && button->IsSame(go_);
  const bool stay = stay_ && button->IsSame(stay_);
  if (!go && !stay) return;
  Choose(go);
  if (window_) window_->Close();
}

void SignInWarning::Closed() {
  if (!answered_) {
    Choose(false);
  } else if (!chosen_) {
    chosen_ = true;
    answered_(std::nullopt);
  }
}

void SignInWarning::Choose(bool go) {
  if (chosen_) return;
  chosen_ = true;
  if (answered_) {
    answered_(go);
    return;
  }
  if (checking_) {
    LOG(WARNING) << "check: sign-in guard: "
                 << (stay_text_.empty() ? "closed" : go ? "went to the real site" : "stayed");
  }
  if (chose_) chose_(go);
}

}  // namespace argo
