#include "shell/full_screen_hint.h"

#include <utility>

#include "include/base/cef_callback.h"
#include "include/cef_task.h"
#include "include/views/cef_fill_layout.h"
#include "include/views/cef_label_button.h"
#include "include/views/cef_panel.h"
#include "include/wrapper/cef_closure_task.h"
#include "shell/overlay_paint.h"

namespace argo {
namespace {

constexpr int kShownMs = 4000;
constexpr int kBelowTop = 40;
constexpr cef_color_t kBack = 0xFF1C2541;   // Midnight
constexpr cef_color_t kWords = 0xFFFFFFFF;

class Words : public CefButtonDelegate {
 public:
  explicit Words(std::function<void()> pressed) : pressed_(std::move(pressed)) {}
  // Outside the button's own call, which hiding it would end.
  void OnButtonPressed(CefRefPtr<CefButton> button) override {
    if (pressed_) CefPostTask(TID_UI, base::BindOnce([](std::function<void()> pressed) { pressed(); }, pressed_));
  }

 private:
  std::function<void()> pressed_;
  IMPLEMENT_REFCOUNTING(Words);
};

}  // namespace

void FullScreenHint::Show(CefRefPtr<CefWindow> window, const std::string& text, std::function<void()> pressed) {
  Hide();
  if (!window) return;
  CefRefPtr<CefPanel> panel = CefPanel::CreatePanel(nullptr);
  panel->SetToFillLayout();
  CefRefPtr<CefLabelButton> words = CefLabelButton::CreateLabelButton(new Words(std::move(pressed)), text);
  words->SetEnabledTextColors(kWords);
  words->SetFontList("Segoe UI, 15px");
  words->SetFocusable(false);
  words->SetInkDropEnabled(false);
  words->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_CENTER);
  panel->AddChildView(words);
  const CefSize wanted = panel->GetPreferredSize();
  const int width = wanted.width + 32, height = wanted.height + 16;
  overlay_ = window->AddOverlayView(panel, CEF_DOCKING_MODE_CUSTOM, false);
  if (!overlay_) return;
  PaintOverlay(panel, kBack);
  overlay_->SetBounds(CefRect((window->GetClientAreaBoundsInScreen().width - width) / 2, kBelowTop, width, height));
  overlay_->SetVisible(true);
  WatchOverlayPaint("full screen hint", panel, kBack);
  CefRefPtr<CefOverlayController> overlay = overlay_;
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<CefOverlayController> shown) {
    if (shown->IsValid()) shown->SetVisible(false);
  }, overlay), kShownMs);
}

void FullScreenHint::Hide() {
  if (overlay_ && overlay_->IsValid()) overlay_->Destroy();
  overlay_ = nullptr;
}

}  // namespace argo
