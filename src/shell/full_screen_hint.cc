#include "shell/full_screen_hint.h"

#include "include/base/cef_callback.h"
#include "include/cef_task.h"
#include "include/views/cef_fill_layout.h"
#include "include/views/cef_label_button.h"
#include "include/views/cef_panel.h"
#include "include/wrapper/cef_closure_task.h"

namespace argo {
namespace {

constexpr int kShownMs = 4000;
constexpr int kBelowTop = 40;
constexpr cef_color_t kBack = 0xFF1C2541;   // Midnight
constexpr cef_color_t kWords = 0xFFFFFFFF;

class Quiet : public CefButtonDelegate {
 public:
  void OnButtonPressed(CefRefPtr<CefButton> button) override {}

 private:
  IMPLEMENT_REFCOUNTING(Quiet);
};

}  // namespace

void FullScreenHint::Show(CefRefPtr<CefWindow> window, const std::string& text) {
  Hide();
  if (!window) return;
  CefRefPtr<CefPanel> panel = CefPanel::CreatePanel(nullptr);
  panel->SetToFillLayout();
  panel->SetBackgroundColor(kBack);
  CefRefPtr<CefLabelButton> words = CefLabelButton::CreateLabelButton(new Quiet(), text);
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
  overlay_->SetBounds(CefRect((window->GetClientAreaBoundsInScreen().width - width) / 2, kBelowTop, width, height));
  overlay_->SetVisible(true);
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
