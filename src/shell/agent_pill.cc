#include "shell/agent_pill.h"

#include "include/base/cef_callback.h"
#include "include/cef_task.h"
#include "include/views/cef_box_layout.h"
#include "include/views/cef_label_button.h"
#include "include/views/cef_overlay_controller.h"
#include "include/views/cef_panel.h"
#include "include/wrapper/cef_closure_task.h"
#include "shell/agents.h"
#include "shell/overlay_paint.h"
#include "shell/shortcuts.h"

namespace argo {
namespace {

constexpr int kAboveBottom = 24;
constexpr cef_color_t kBack = 0xFF1C2541;  // Midnight
constexpr cef_color_t kWords = 0xFFFFFFFF;
constexpr cef_color_t kButton = 0xFFE9D8B8;  // Bronze, pale enough to read on Midnight

struct Pill {
  CefRefPtr<CefWindow> window;
  CefRefPtr<CefOverlayController> overlay;
  CefRefPtr<CefPanel> panel;
  CefRefPtr<CefLabelButton> words;
};

Pill& Current() {
  static Pill pill;
  return pill;
}

class Pressed : public CefButtonDelegate {
 public:
  explicit Pressed(bool takes_over) : takes_over_(takes_over) {}
  void OnButtonPressed(CefRefPtr<CefButton> button) override {
    // Outside the button's own call: the pill it is in goes.
    if (takes_over_) CefPostTask(TID_UI, base::BindOnce([] { TakeOverFromAgent(); }));
  }

 private:
  const bool takes_over_;
  IMPLEMENT_REFCOUNTING(Pressed);
};

CefRefPtr<CefLabelButton> Label(const std::string& text, cef_color_t color, const char* font, bool takes_over) {
  CefRefPtr<CefLabelButton> label = CefLabelButton::CreateLabelButton(new Pressed(takes_over), text);
  label->SetEnabledTextColors(color);
  label->SetFontList(font);
  label->SetFocusable(false);
  label->SetInkDropEnabled(false);
  return label;
}

void Position(Pill& pill) {
  if (!pill.overlay || !pill.overlay->IsValid()) return;
  const CefRect area = pill.window->GetClientAreaBoundsInScreen();
  const CefSize wanted = pill.panel->GetPreferredSize();
  const int width = wanted.width < area.width - 32 ? wanted.width : area.width - 32;
  // Each time: the space may have brought its own theme since.
  PaintOverlay(pill.panel, kBack);
  pill.overlay->SetBounds(CefRect((area.width - width) / 2, area.height - wanted.height - kAboveBottom, width, wanted.height));
}

}  // namespace

// static
void AgentPill::Show(CefRefPtr<CefWindow> window, const std::string& text) {
  if (!window) return;
  Pill& pill = Current();
  if (Shown() && pill.window->IsSame(window)) {
    pill.words->SetText(text);
    pill.words->InvalidateLayout();
    Position(pill);
    return;
  }
  Hide();
  pill.window = window;
  pill.panel = CefPanel::CreatePanel(nullptr);
  CefBoxLayoutSettings line;
  line.horizontal = true;
  line.inside_border_insets = {6, 14, 6, 8};
  line.between_child_spacing = 6;
  line.cross_axis_alignment = CEF_AXIS_ALIGNMENT_CENTER;
  CefRefPtr<CefBoxLayout> layout = pill.panel->SetToBoxLayout(line);
  pill.words = Label(text, kWords, "Segoe UI, 13px", false);
  pill.panel->AddChildView(pill.words);
  CefRefPtr<CefLabelButton> take_over = Label("Take over", kButton, "Segoe UI, Semi-Bold 13px", true);
  take_over->SetTooltipText("Take over" + ShortcutHint("stop"));
  pill.panel->AddChildView(take_over);
  // A long page name gives way, never the button.
  layout->SetFlexForView(pill.words, 1);
  pill.overlay = window->AddOverlayView(pill.panel, CEF_DOCKING_MODE_CUSTOM, false);
  if (!pill.overlay) {
    pill = Pill();
    return;
  }
  Position(pill);
  pill.overlay->SetVisible(true);
  WatchOverlayPaint("agent pill", pill.panel, kBack);
}

// static
void AgentPill::Hide() {
  Pill& pill = Current();
  if (pill.overlay && pill.overlay->IsValid()) pill.overlay->Destroy();
  pill = Pill();
}

// static
bool AgentPill::Shown() { return Current().overlay && Current().overlay->IsValid(); }

// static
CefRefPtr<CefOverlayController> AgentPill::Overlay(CefRefPtr<CefWindow> window) {
  return Shown() && Current().window->IsSame(window) ? Current().overlay : nullptr;
}

// static
void AgentPill::Place(CefRefPtr<CefWindow> window) {
  if (Shown() && Current().window->IsSame(window)) Position(Current());
}

// static
void AgentPill::Forget(CefRefPtr<CefWindow> window) {
  if (Current().window && Current().window->IsSame(window)) Current() = Pill();
}

}  // namespace argo
