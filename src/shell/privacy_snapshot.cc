#include "shell/privacy_snapshot.h"

#include "shell/app_icon.h"
#include "shell/window_fit.h"
#include "include/base/cef_logging.h"
#include "include/views/cef_box_layout.h"
#include "include/wrapper/cef_helpers.h"

namespace argo {

namespace {

constexpr int kKeyReturn = 0x0D;
constexpr int kKeyEscape = 0x1B;
constexpr int kCloseReturn = 1;
constexpr int kCloseEscape = 2;
constexpr int kWidth = 400;                       // as the Mac's sheet
constexpr cef_color_t kSheet = 0xFFFFFFFF;
constexpr cef_color_t kRows = 0xFFF3F4F6;         // the rows' plate
constexpr cef_color_t kInk = 0xFF111827;          // Ink
constexpr cef_color_t kSecondary = 0xFF4B5563;    // secondary words
constexpr cef_color_t kAegean = 0xFF1F4E79;       // Aegean, Done

// A line of words that does nothing when pressed.
CefRefPtr<CefLabelButton> Words(CefRefPtr<CefButtonDelegate> delegate, const std::string& text, cef_color_t color,
                                const char* font) {
  CefRefPtr<CefLabelButton> words = CefLabelButton::CreateLabelButton(delegate, text);
  words->SetEnabledTextColors(color);
  words->SetFontList(font);
  words->SetInkDropEnabled(false);
  words->SetFocusable(false);
  words->SetAccessibleName(text);
  return words;
}

}  // namespace

// static
void PrivacySnapshot::Open(CefRefPtr<CefWindow> parent, const core::PrivacySnapshotRows& rows, bool checking) {
  CEF_REQUIRE_UI_THREAD();
  if (!parent) return;
  CefWindow::CreateTopLevelWindow(new PrivacySnapshot(parent, rows, checking));
}

PrivacySnapshot::PrivacySnapshot(CefRefPtr<CefWindow> parent, const core::PrivacySnapshotRows& rows, bool checking)
    : parent_(parent), rows_(rows), checking_(checking) {}

CefRefPtr<CefPanel> PrivacySnapshot::Rows(const std::vector<std::pair<std::string, std::string>>& rows) {
  CefRefPtr<CefPanel> plate = CefPanel::CreatePanel(nullptr);
  CefBoxLayoutSettings column;
  column.horizontal = false;
  column.inside_border_insets = {4, 4, 4, 4};
  plate->SetToBoxLayout(column);
  plate->SetBackgroundColor(kRows);
  for (const auto& [label, value] : rows) {
    CefRefPtr<CefPanel> row = CefPanel::CreatePanel(nullptr);
    CefBoxLayoutSettings line;
    line.horizontal = true;
    line.cross_axis_alignment = CEF_AXIS_ALIGNMENT_CENTER;
    CefRefPtr<CefBoxLayout> layout = row->SetToBoxLayout(line);
    row->SetBackgroundColor(kRows);
    CefRefPtr<CefLabelButton> name = Words(this, label, kSecondary, "Segoe UI, 13px");
    row->AddChildView(name);
    layout->SetFlexForView(name, 1);
    CefRefPtr<CefLabelButton> shown = Words(this, value, kInk, "Segoe UI, Semi-Bold 13px");
    shown->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_RIGHT);
    row->AddChildView(shown);
    plate->AddChildView(row);
  }
  return plate;
}

void PrivacySnapshot::OnWindowCreated(CefRefPtr<CefWindow> window) {
  SetArgoIcon(window);
  window_ = window;
  window->SetTitle("Privacy Snapshot");
  CefBoxLayoutSettings column;
  column.horizontal = false;
  column.inside_border_insets = {22, 22, 22, 22};
  column.between_child_spacing = 12;
  column.cross_axis_alignment = CEF_AXIS_ALIGNMENT_STRETCH;
  window->SetToBoxLayout(column);
  window->SetBackgroundColor(kSheet);

  window->AddChildView(Words(this, rows_.host, kInk, "Segoe UI, Bold 20px"));
  window->AddChildView(Words(this, "At the moment you opened this snapshot", kSecondary, "Segoe UI, 12px"));
  window->AddChildView(Rows(rows_.details));
  if (!rows_.preferences.empty()) {
    window->AddChildView(Words(this, "Privacy preferences", kInk, "Segoe UI, Semi-Bold 15px"));
    window->AddChildView(Rows(rows_.preferences));
  }
  CefRefPtr<CefPanel> buttons = CefPanel::CreatePanel(nullptr);
  CefBoxLayoutSettings line;
  line.horizontal = true;
  line.main_axis_alignment = CEF_AXIS_ALIGNMENT_END;
  buttons->SetToBoxLayout(line);
  buttons->SetBackgroundColor(kSheet);
  done_ = CefLabelButton::CreateLabelButton(this, "Done");
  done_->SetEnabledTextColors(kAegean);
  done_->SetFontList("Segoe UI, Semi-Bold 13px");
  done_->SetAccessibleName("Done");
  buttons->AddChildView(done_);
  window->AddChildView(buttons);

  window->SetAccelerator(kCloseReturn, kKeyReturn, false, false, false, false);
  window->SetAccelerator(kCloseEscape, kKeyEscape, false, false, false, false);
  window->CenterWindow(SizeAroundContents(window, kWidth, 300));
  window->Show();
  FitWindow(window, kWidth, 300, "privacy snapshot", checking_);
  done_->RequestFocus();

  if (checking_) {
    std::string line_text = "check: privacy snapshot " + rows_.host + ":";
    for (const auto& [label, value] : rows_.details) line_text += " " + label + " " + value + ";";
    for (const auto& [label, value] : rows_.preferences) line_text += " " + label + " " + value + ";";
    LOG(WARNING) << line_text;
  }
}

void PrivacySnapshot::OnWindowDestroyed(CefRefPtr<CefWindow> window) {
  if (checking_) LOG(WARNING) << "check: privacy snapshot closed";
  window_ = nullptr;
  parent_ = nullptr;
  done_ = nullptr;
}

CefRefPtr<CefWindow> PrivacySnapshot::GetParentWindow(CefRefPtr<CefWindow> window, bool* is_menu,
                                                      bool* can_activate_menu) {
  return parent_;
}

bool PrivacySnapshot::OnAccelerator(CefRefPtr<CefWindow> window, int command_id) {
  if (command_id != kCloseReturn && command_id != kCloseEscape) return false;
  window->Close();
  return true;
}

void PrivacySnapshot::OnButtonPressed(CefRefPtr<CefButton> button) {
  // Only Done does anything; the rows are words.
  if (window_ && done_ && button->IsSame(done_)) window_->Close();
}

}  // namespace argo
