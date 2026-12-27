#include "shell/about_window.h"

#include "core/about.h"
#include "include/base/cef_logging.h"
#include "include/cef_version.h"
#include "include/views/cef_box_layout.h"
#include "include/views/cef_panel.h"
#include "include/wrapper/cef_helpers.h"
#include "shell/app_icon.h"
#include "shell/browser_window.h"
#include "shell/clipboard.h"
#include "shell/pc_state.h"
#include "shell/updates.h"
#include "shell/window_fit.h"

// Argo's version, from the build (CMakeLists.txt): "dev" without one.
#ifndef ARGO_VERSION
#define ARGO_VERSION "dev"
#endif
#ifndef ARGO_BUILD
#define ARGO_BUILD ""
#endif

namespace argo {

namespace {

constexpr int kKeyEscape = 0x1B;
constexpr int kClose = 1;
constexpr int kWidth = 440;
constexpr cef_color_t kSheet = 0xFFFFFFFF;
constexpr cef_color_t kInk = 0xFF111827;        // Ink
constexpr cef_color_t kSecondary = 0xFF4B5563;  // secondary words
constexpr cef_color_t kAegean = 0xFF1F4E79;     // Aegean, the button that acts

CefRefPtr<AboutWindow>& Shown() {
  static CefRefPtr<AboutWindow> shown;
  return shown;
}

std::string Engine() {
  const std::string chromium = std::to_string(CHROME_VERSION_MAJOR) + "." + std::to_string(CHROME_VERSION_MINOR) + "." +
                               std::to_string(CHROME_VERSION_BUILD) + "." + std::to_string(CHROME_VERSION_PATCH);
  const std::string cef = std::to_string(CEF_VERSION_MAJOR) + "." + std::to_string(CEF_VERSION_MINOR) + "." +
                          std::to_string(CEF_VERSION_PATCH);
  return core::EngineLabel(chromium, cef);
}

}  // namespace

std::string ArgoInfo() {
  const WindowsVersion windows = CurrentWindowsVersion();
  return core::BrowserInfo(core::VersionLine(ARGO_VERSION, ARGO_BUILD, Engine()),
                           core::WindowsLabel(windows.major, windows.minor, windows.build));
}

// static
void AboutWindow::Open(bool checking, bool check) {
  CEF_REQUIRE_UI_THREAD();
  if (CefRefPtr<AboutWindow> shown = Shown(); shown && shown->window_) {
    // From another screen, it comes to this one.
    const CefRect area = ScreenInFront(), at = shown->window_->GetBounds();
    if (at.x + at.width <= area.x || at.x >= area.x + area.width || at.y + at.height <= area.y || at.y >= area.y + area.height) {
      CenterInFront(shown->window_, shown->window_->GetSize());
    }
    shown->window_->Show();
    shown->window_->Activate();
    if (checking) LOG(WARNING) << "check: about brought forward";
    if (check) CheckForUpdates(true);
    return;
  }
  CefRefPtr<AboutWindow> about = new AboutWindow(checking, check);
  Shown() = about;
  CefWindow::CreateTopLevelWindow(about);
}

// static
void AboutWindow::CloseOpen() {
  if (CefRefPtr<AboutWindow> shown = Shown(); shown && shown->window_) shown->window_->Close();
}

void AboutWindow::OnWindowCreated(CefRefPtr<CefWindow> window) {
  SetArgoIcon(window);
  window_ = window;
  window->SetTitle("About Argo");
  CefBoxLayoutSettings column;
  column.horizontal = false;
  column.inside_border_insets = {28, 24, 20, 24};
  column.between_child_spacing = 4;
  column.cross_axis_alignment = CEF_AXIS_ALIGNMENT_STRETCH;
  window->SetToBoxLayout(column);
  window->SetBackgroundColor(kSheet);

  // CEF has no label: a button without focus or ink stands in.
  auto words = [&](const std::string& text, cef_color_t color, const char* font) {
    CefRefPtr<CefLabelButton> label = CefLabelButton::CreateLabelButton(this, text);
    label->SetEnabledTextColors(color);
    label->SetFontList(font);
    label->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_CENTER);
    label->SetFocusable(false);
    label->SetInkDropEnabled(false);
    label->SetAccessibleName(text);
    window->AddChildView(label);
    return label;
  };
  if (CefRefPtr<CefImage> picture = ArgoPicture()) {
    words(std::string(), kInk, "Segoe UI, 13px")->SetImage(CEF_BUTTON_STATE_NORMAL, picture);
  }
  words("Argo", kInk, "Segoe UI, Semi-Bold 22px");
  words(core::AboutVersion(ARGO_VERSION, ARGO_BUILD), kInk, "Segoe UI, 13px");
  words(Engine(), kSecondary, "Segoe UI, 12px");
  updates_ = words(std::string(), kSecondary, "Segoe UI, 13px");

  CefRefPtr<CefPanel> buttons = ColoredPanel(kSheet);
  CefBoxLayoutSettings line;
  line.horizontal = true;
  line.main_axis_alignment = CEF_AXIS_ALIGNMENT_CENTER;
  line.inside_border_insets = {12, 0, 0, 0};
  line.between_child_spacing = 12;
  buttons->SetToBoxLayout(line);
  auto button = [&](const std::string& text, cef_color_t color) {
    CefRefPtr<CefLabelButton> made = CefLabelButton::CreateLabelButton(this, text);
    made->SetEnabledTextColors(color);
    made->SetFontList("Segoe UI, Semi-Bold 13px");
    made->SetAccessibleName(text);
    buttons->AddChildView(made);
    return made;
  };
  act_ = button("Check for updates", kAegean);
  if (!UpdateReleasesPage().empty()) notes_ = button("Release notes", kSecondary);
  copy_ = button("Copy info", kSecondary);
  window->AddChildView(buttons);

  WatchUpdates([self = CefRefPtr<AboutWindow>(this)] { self->Refresh(); });
  if (check_) CheckForUpdates(true);
  Refresh();

  window->SetAccelerator(kClose, kKeyEscape, false, false, false, false);
  CenterInFront(window, SizeAroundContents(window, kWidth, 280));
  window->Show();
  FitWindow(window, kWidth, 280, "about", checking_);
  if (checking_) {
    const CefRect area = ScreenInFront(), at = window->GetBounds();
    const bool on = at.x >= area.x && at.y >= area.y && at.x + at.width <= area.x + area.width && at.y + at.height <= area.y + area.height;
    LOG(WARNING) << "check: about is " << (on ? "on" : "off") << " Argo's screen, at " << at.x << " " << at.y;
  }
  act_->RequestFocus();
}

void AboutWindow::Refresh() {
  if (!window_ || !updates_) return;
  const UpdateState update = CurrentUpdate();
  const std::string line = core::AboutUpdates(update.ready, update.said);
  const std::string act = update.ready.empty() ? "Check for updates" : "Restart to update";
  updates_->SetText(line);
  updates_->SetAccessibleName(line);
  act_->SetText(act);
  act_->SetAccessibleName(act);
  window_->Layout();
  if (checking_ && shown_ != line) {
    LOG(WARNING) << "check: about: " << core::AboutVersion(ARGO_VERSION, ARGO_BUILD) << ": " << line << ": " << act;
  }
  shown_ = line;
}

void AboutWindow::OnThemeChanged(CefRefPtr<CefView> view) {
  KeepSheetColor(view, kSheet);
}

void AboutWindow::OnWindowDestroyed(CefRefPtr<CefWindow> window) {
  if (checking_) LOG(WARNING) << "check: about closed";
  WatchUpdates(nullptr);
  window_ = nullptr;
  updates_ = act_ = notes_ = copy_ = nullptr;
  if (Shown().get() == this) Shown() = nullptr;
}

bool AboutWindow::OnAccelerator(CefRefPtr<CefWindow> window, int command_id) {
  if (command_id != kClose) return false;
  window->Close();
  return true;
}

void AboutWindow::OnButtonPressed(CefRefPtr<CefButton> button) {
  if (act_ && button->IsSame(act_)) {
    if (CurrentUpdate().ready.empty()) {
      CheckForUpdates(true);
      return;
    }
    const bool restarting = RestartToUpdate();
    if (checking_) LOG(WARNING) << "check: update: restart " << (restarting ? "installs" : "has nothing ready");
  } else if (notes_ && button->IsSame(notes_)) {
    BrowserWindow::OpenInSpace(UpdateReleasesPage(), BrowserWindow::LastUsedSpace(), checking_);
  } else if (copy_ && button->IsSame(copy_)) {
    copy_->SetText(CopyToClipboard(ArgoInfo()) ? "Copied" : "Couldn\xE2\x80\x99t copy");
  }
}

}  // namespace argo
