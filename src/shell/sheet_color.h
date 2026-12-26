// The colours of Argo's small windows. Every window's views share the engine's theme colours, and the browser window sets
// the plain background to its space's: a view here without a colour of its own would paint that. A view also loses the
// colour it was given when it joins a window or the theme comes again, so each takes its colour back then.
#pragma once

#include <string>

#include "include/base/cef_logging.h"
#include "include/cef_color_ids.h"
#include "include/views/cef_button.h"
#include "include/views/cef_panel.h"
#include "include/views/cef_panel_delegate.h"
#include "include/views/cef_window.h"

namespace argo {

class KeptColor : public CefPanelDelegate {
 public:
  explicit KeptColor(cef_color_t color) : color_(color) {}
  void OnThemeChanged(CefRefPtr<CefView> view) override { view->SetBackgroundColor(color_); }

 private:
  const cef_color_t color_;
  IMPLEMENT_REFCOUNTING(KeptColor);
};

// A panel that stays `color`.
inline CefRefPtr<CefPanel> ColoredPanel(cef_color_t color) {
  CefRefPtr<CefPanel> panel = CefPanel::CreatePanel(new KeptColor(color));
  panel->SetBackgroundColor(color);
  return panel;
}

// For the window's OnThemeChanged: the window is `sheet`, and a button or a line of words is what it lies on. The engine
// tells a view before the view it lies on, which still has its colour then.
inline void KeepSheetColor(CefRefPtr<CefView> view, cef_color_t sheet) {
  if (view->AsButton()) {
    CefRefPtr<CefView> under = view->GetParentView();
    view->SetBackgroundColor(under ? under->GetBackgroundColor() : sheet);
  } else if (view->AsPanel()) {
    view->SetBackgroundColor(sheet);
  }
}

// For the checks: how many views in `panel` show the theme's plain background or another colour than what they lie on.
inline int WrongColors(CefRefPtr<CefPanel> panel) {
  const cef_color_t color = panel->GetBackgroundColor();
  int wrong = color == panel->GetThemeColor(CEF_ColorPrimaryBackground) ? 1 : 0;
  for (size_t i = 0; i < panel->GetChildViewCount(); ++i) {
    CefRefPtr<CefView> child = panel->GetChildViewAt(static_cast<int>(i));
    if (!child) continue;
    if (CefRefPtr<CefPanel> inner = child->AsPanel()) {
      wrong += WrongColors(inner);
    } else if (child->AsButton() && child->GetBackgroundColor() != color) {
      ++wrong;
    }
  }
  return wrong;
}

}  // namespace argo
