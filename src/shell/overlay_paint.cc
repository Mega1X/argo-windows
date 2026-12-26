#if defined(_WIN32)
#include <windows.h>
#endif

#include "shell/overlay_paint.h"

#include <cstdlib>
#include <optional>

#include "include/base/cef_callback.h"
#include "include/base/cef_logging.h"
#include "include/cef_task.h"
#include "include/views/cef_button.h"
#include "include/views/cef_display.h"
#include "include/views/cef_panel.h"
#include "include/wrapper/cef_closure_task.h"

namespace argo {
namespace {

constexpr int kLookEveryMs = 100;
constexpr int kLooks = 30;
constexpr int kInset = 3;

// What the screen shows there, whoever painted it.
std::optional<cef_color_t> ScreenColor(const CefPoint& at) {
#if defined(_WIN32)
  const CefPoint pixel = CefDisplay::ConvertScreenPointToPixels(at);
  HDC screen = GetDC(nullptr);
  if (!screen) return std::nullopt;
  const COLORREF color = GetPixel(screen, pixel.x, pixel.y);
  ReleaseDC(nullptr, screen);
  if (color == CLR_INVALID) return std::nullopt;
  return CefColorSetARGB(255, GetRValue(color), GetGValue(color), GetBValue(color));
#else
  static_cast<void>(at);
  return std::nullopt;
#endif
}

bool Near(cef_color_t one, cef_color_t other) {
  const auto close = [](int a, int b) { return std::abs(a - b) <= 2; };
  return close(CefColorGetR(one), CefColorGetR(other)) && close(CefColorGetG(one), CefColorGetG(other)) &&
         close(CefColorGetB(one), CefColorGetB(other));
}

void Look(std::string name, CefRefPtr<CefView> view, cef_color_t color, int left) {
  if (!view->IsValid() || !view->IsAttached()) return;
  const CefRect at = view->GetBoundsInScreen();
  const std::optional<cef_color_t> seen = ScreenColor(CefPoint(at.x + kInset, at.y + kInset));
  if (view->IsDrawn() && seen && Near(*seen, color)) {
    LOG(WARNING) << "check: " << name << " is painted";
    return;
  }
  if (left <= 0) {
    LOG(WARNING) << "check: " << name << " isn't painted: " << std::hex << (seen ? *seen : 0) << " for " << color;
    return;
  }
  CefPostDelayedTask(TID_UI, base::BindOnce(&Look, name, view, color, left - 1), kLookEveryMs);
}

}  // namespace

void PaintOverlay(CefRefPtr<CefView> view, cef_color_t color) {
  if (!view) return;
  if (CefRefPtr<CefPanel> panel = view->AsPanel()) {
    panel->SetBackgroundColor(color);
    for (size_t i = 0; i < panel->GetChildViewCount(); ++i) PaintOverlay(panel->GetChildViewAt(static_cast<int>(i)), color);
  } else if (view->AsButton()) {
    view->SetBackgroundColor(color);
  }
}

void WatchOverlayPaint(const std::string& name, CefRefPtr<CefView> view, cef_color_t color) {
  if (!view || !std::getenv("ARGO_CHECK_FILE")) return;
  CefPostDelayedTask(TID_UI, base::BindOnce(&Look, name, view, color, kLooks), kLookEveryMs);
}

}  // namespace argo
