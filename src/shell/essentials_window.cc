#include "shell/essentials_window.h"

#include <string>

#include "core/essentials.h"
#include "include/base/cef_logging.h"
#include "include/views/cef_box_layout.h"
#include "include/views/cef_display.h"
#include "include/wrapper/cef_helpers.h"
#include "shell/app_icon.h"
#include "shell/window_fit.h"
#include "shell/shortcuts.h"

namespace argo {

namespace {

constexpr int kKeyEscape = 0x1B;
constexpr int kClose = 1;
constexpr int kWidth = 476;
constexpr int kEdge = 10;                         // from the screen's top right corner
constexpr cef_color_t kSheet = 0xFFFFFFFF;
constexpr cef_color_t kInk = 0xFF111827;          // Ink
constexpr cef_color_t kSecondary = 0xFF4B5563;    // secondary words
constexpr cef_color_t kCap = 0xFFE6EDF5;          // a key cap's face
constexpr cef_color_t kAegean = 0xFF1F4E79;       // Aegean, the keys' names

// The one that's open, brought forward when it's asked for again.
CefRefPtr<CefWindow>& Shown() {
  static CefRefPtr<CefWindow> shown;
  return shown;
}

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

CefRefPtr<CefPanel> Plain(cef_color_t color, bool horizontal, const cef_insets_t& insets, int spacing) {
  CefRefPtr<CefPanel> panel = ColoredPanel(color);
  CefBoxLayoutSettings settings;
  settings.horizontal = horizontal;
  settings.inside_border_insets = insets;
  settings.between_child_spacing = spacing;
  settings.cross_axis_alignment = horizontal ? CEF_AXIS_ALIGNMENT_CENTER : CEF_AXIS_ALIGNMENT_STRETCH;
  panel->SetToBoxLayout(settings);
  return panel;
}

}  // namespace

// static
void EssentialsWindow::Open(bool checking) {
  CEF_REQUIRE_UI_THREAD();
  if (CefRefPtr<CefWindow> shown = Shown()) {
    shown->Show();
    shown->Activate();
    if (checking) LOG(WARNING) << "check: essential shortcuts brought forward";
    return;
  }
  CefWindow::CreateTopLevelWindow(new EssentialsWindow(checking));
}

void EssentialsWindow::OnWindowCreated(CefRefPtr<CefWindow> window) {
  SetArgoIcon(window);
  window_ = window;
  Shown() = window;
  window->SetTitle("Essential Keyboard Shortcuts");
  CefBoxLayoutSettings column;
  column.horizontal = false;
  column.inside_border_insets = {24, 28, 24, 28};
  column.between_child_spacing = 0;
  column.cross_axis_alignment = CEF_AXIS_ALIGNMENT_STRETCH;
  window->SetToBoxLayout(column);
  window->SetBackgroundColor(kSheet);

  CefRefPtr<CefPanel> heading = Plain(kSheet, false, {0, 0, 12, 0}, 0);
  heading->AddChildView(Words(this, "Essential Keyboard Shortcuts", kInk, "Segoe UI, Bold 20px"));
  window->AddChildView(heading);

  std::string logged = "check: essential shortcuts:";
  const std::vector<core::EssentialShortcut> rows = core::EssentialShortcuts();
  for (const core::EssentialShortcut& shortcut : rows) {
    CefRefPtr<CefPanel> row = Plain(kSheet, true, {14, 0, 14, 0}, 12);
    CefRefPtr<CefPanel> words = Plain(kSheet, false, {0, 0, 0, 0}, 2);
    words->AddChildView(Words(this, shortcut.title, kInk, "Segoe UI, Semi-Bold 15px"));
    words->AddChildView(Words(this, shortcut.detail, kSecondary, "Segoe UI, 12px"));
    row->AddChildView(words);
    row->GetLayout()->AsBoxLayout()->SetFlexForView(words, 1);
    CefRefPtr<CefPanel> caps = Plain(kSheet, true, {0, 0, 0, 0}, 4);
    std::string keys;
    for (const std::string& key : ShortcutCaps(shortcut.id)) {
      CefRefPtr<CefPanel> cap = Plain(kCap, true, {2, 8, 2, 8}, 0);
      cap->AddChildView(Words(this, key, kAegean, "Segoe UI, Semi-Bold 12px"));
      caps->AddChildView(cap);
      keys += (keys.empty() ? "" : "+") + key;
    }
    row->AddChildView(caps);
    window->AddChildView(row);
    logged += " " + shortcut.title + " " + keys + ";";
  }

  window->SetAccelerator(kClose, kKeyEscape, false, false, false, false);
  window->SetAlwaysOnTop(true);
  const CefSize size = SizeAroundContents(window, kWidth, 460);
  CefRefPtr<CefDisplay> display = CefDisplay::GetPrimaryDisplay();
  const CefRect area = display ? display->GetWorkArea() : CefRect(0, 0, 1920, 1080);
  window->SetBounds(CefRect(area.x + area.width - size.width - kEdge, area.y + kEdge, size.width, size.height));
  window->Show();
  FitWindow(window, kWidth, 460, "essential shortcuts", checking_);
  if (checking_) LOG(WARNING) << logged;
}

void EssentialsWindow::OnThemeChanged(CefRefPtr<CefView> view) {
  KeepSheetColor(view, kSheet);
}

void EssentialsWindow::OnWindowDestroyed(CefRefPtr<CefWindow> window) {
  if (checking_) LOG(WARNING) << "check: essential shortcuts closed";
  if (Shown() && Shown()->IsSame(window)) Shown() = nullptr;
  window_ = nullptr;
}

bool EssentialsWindow::OnAccelerator(CefRefPtr<CefWindow> window, int command_id) {
  if (command_id != kClose) return false;
  window->Close();
  return true;
}

}  // namespace argo
