#include "shell/ask_sheet.h"

#include <algorithm>
#include <utility>

#include "include/base/cef_logging.h"
#include "include/views/cef_box_layout.h"
#include "include/views/cef_panel.h"
#include "include/wrapper/cef_helpers.h"
#include "shell/app_icon.h"
#include "shell/window_fit.h"

namespace argo {
namespace {

constexpr int kKeyReturn = 0x0D;
constexpr int kKeyEscape = 0x1B;
constexpr int kDismiss = 1;
constexpr int kWidth = 380;
constexpr int kBelowTop = 72;  // under the window's top edge
constexpr std::chrono::milliseconds kTooSoon{500};
constexpr cef_color_t kSheet = 0xFFFFFFFF;
constexpr cef_color_t kInk = 0xFF111827;        // Ink
constexpr cef_color_t kSecondary = 0xFF4B5563;  // secondary words
constexpr cef_color_t kAegean = 0xFF1F4E79;     // Aegean, the button that says yes

}  // namespace

// static
CefRefPtr<AskSheet> AskSheet::Open(CefRefPtr<CefWindow> parent, const core::PageQuestion& question, bool sign_in,
                                   bool checking, Answered answered) {
  CEF_REQUIRE_UI_THREAD();
  if (!parent) return nullptr;
  CefRefPtr<AskSheet> sheet = new AskSheet(parent, question, sign_in, checking, std::move(answered));
  CefWindow::CreateTopLevelWindow(sheet);
  return sheet;
}

void AskSheet::OnWindowCreated(CefRefPtr<CefWindow> window) {
  SetArgoIcon(window);
  window_ = window;
  window->SetTitle(question_.title);
  CefBoxLayoutSettings column;
  column.horizontal = false;
  column.inside_border_insets = {20, 20, 16, 20};
  column.between_child_spacing = 10;
  column.cross_axis_alignment = CEF_AXIS_ALIGNMENT_STRETCH;
  window->SetToBoxLayout(column);
  window->SetBackgroundColor(kSheet);

  // CEF has no label: a button without focus or ink stands in, and the sheet is as wide as its words.
  auto words = [&](const std::string& text, cef_color_t color, const char* font) {
    CefRefPtr<CefLabelButton> label = CefLabelButton::CreateLabelButton(this, text);
    label->SetEnabledTextColors(color);
    label->SetFontList(font);
    label->SetFocusable(false);
    label->SetInkDropEnabled(false);
    label->SetAccessibleName(text);
    window->AddChildView(label);
  };
  words(question_.title, kInk, "Segoe UI, Semi-Bold 15px");
  if (!question_.detail.empty()) words(question_.detail, kSecondary, "Segoe UI, 13px");

  if (sign_in_) {
    user_ = CefTextfield::CreateTextfield(this);
    user_->SetPlaceholderText("User name");
    user_->SetAccessibleName("User name");
    window->AddChildView(user_);
    password_ = CefTextfield::CreateTextfield(this);
    password_->SetPasswordInput(true);
    password_->SetPlaceholderText("Password");
    password_->SetAccessibleName("Password");
    window->AddChildView(password_);
  }

  CefRefPtr<CefPanel> buttons = ColoredPanel(kSheet);
  CefBoxLayoutSettings line;
  line.horizontal = true;
  line.main_axis_alignment = CEF_AXIS_ALIGNMENT_END;
  line.between_child_spacing = 12;
  buttons->SetToBoxLayout(line);
  no_ = CefLabelButton::CreateLabelButton(this, question_.no);
  no_->SetEnabledTextColors(kSecondary);
  no_->SetFontList("Segoe UI, Semi-Bold 13px");
  buttons->AddChildView(no_);
  yes_ = CefLabelButton::CreateLabelButton(this, question_.yes);
  yes_->SetEnabledTextColors(kAegean);
  yes_->SetFontList("Segoe UI, Semi-Bold 13px");
  buttons->AddChildView(yes_);
  window->AddChildView(buttons);

  window->SetAccelerator(kDismiss, kKeyEscape, false, false, false, false);
  CenterInFront(window, SizeAroundContents(window, kWidth, 150));
  if (parent_) {
    // Near the top of Argo's window, over the page that asks.
    const CefRect over = parent_->GetBounds();
    CefRect at = window->GetBounds();
    at.x = over.x + (over.width - at.width) / 2;
    at.y = over.y + kBelowTop;
    if (over.width > 0) window->SetBounds(at);
  }
  shown_at_ = std::chrono::steady_clock::now();
  window->Show();
  FitWindow(window, kWidth, 150, "question", checking_);
  if (user_) {
    user_->RequestFocus();
  } else {
    no_->RequestFocus();
  }
  if (checking_) {
    LOG(WARNING) << "check: asks: " << question_.title << " / " << question_.yes << " / " << question_.no
                 << (question_.detail.empty() ? std::string() : " (" + question_.detail + ")");
  }
}

void AskSheet::OnThemeChanged(CefRefPtr<CefView> view) {
  KeepSheetColor(view, kSheet);
}

void AskSheet::OnWindowDestroyed(CefRefPtr<CefWindow> window) {
  window_ = nullptr;
  parent_ = nullptr;
  yes_ = no_ = nullptr;
  user_ = password_ = nullptr;
  Answer(AskAnswer::kDismissed);
}

bool AskSheet::OnAccelerator(CefRefPtr<CefWindow> window, int command_id) {
  if (command_id != kDismiss) return false;
  Answer(AskAnswer::kDismissed);
  return true;
}

void AskSheet::OnButtonPressed(CefRefPtr<CefButton> button) {
  const bool yes = yes_ && button->IsSame(yes_);
  const bool no = no_ && button->IsSame(no_);
  if (!yes && !no) return;
  if (std::chrono::steady_clock::now() - shown_at_ < kTooSoon) return;
  Answer(yes ? AskAnswer::kYes : AskAnswer::kNo);
}

bool AskSheet::OnKeyEvent(CefRefPtr<CefTextfield> textfield, const CefKeyEvent& event) {
  if (event.type != KEYEVENT_RAWKEYDOWN || event.windows_key_code != kKeyReturn) return false;
  Answer(AskAnswer::kYes);
  return true;
}

CefSize AskSheet::GetPreferredSize(CefRefPtr<CefView> view) {
  if (view->AsTextfield()) return CefSize(kWidth - 40, 32);
  return CefSize();
}

void AskSheet::Withdraw() {
  answered_ = nullptr;
  if (window_) window_->Close();
}

void AskSheet::Answer(AskAnswer answer) {
  if (!answered_) return;
  Answered answered = std::exchange(answered_, nullptr);
  const std::string user = user_ ? user_->GetText().ToString() : std::string();
  const std::string password = password_ ? password_->GetText().ToString() : std::string();
  if (checking_) {
    LOG(WARNING) << "check: asks: answered "
                 << (answer == AskAnswer::kYes ? question_.yes : answer == AskAnswer::kNo ? question_.no : "nothing");
  }
  if (window_) window_->Close();
  answered(answer, user, password);
}

}  // namespace argo
