#include "shell/pointer_press.h"

#include <chrono>
#include <utility>

#include "include/base/cef_callback.h"
#include "include/cef_task.h"
#include "include/views/cef_display.h"
#include "include/wrapper/cef_closure_task.h"

#if defined(_WIN32)
#include <windows.h>
#endif

namespace argo {
namespace {

std::function<void()>& Pressed() {
  static std::function<void()> pressed;
  return pressed;
}

std::function<bool(const CefPoint&)>& RightPressed() {
  static std::function<bool(const CefPoint&)> pressed;
  return pressed;
}

std::function<bool(const CefPoint&, double, double, bool)>& Wheel() {
  static std::function<bool(const CefPoint&, double, double, bool)> turned;
  return turned;
}

#if defined(_WIN32)
// Where the pointer last was, in pixels.
POINT& LastPoint() {
  static POINT last = [] {
    POINT at = {};
    GetCursorPos(&at);
    return at;
  }();
  return last;
}
#endif

std::optional<std::chrono::steady_clock::time_point>& MiddleClick() {
  static std::optional<std::chrono::steady_clock::time_point> at;
  return at;
}

PointerDrag& Drag() {
  static PointerDrag drag;
  return drag;
}

#if defined(_WIN32)
CefPoint PlaceOf(LPARAM info) {
  const POINT at = reinterpret_cast<const MOUSEHOOKSTRUCT*>(info)->pt;
  return CefDisplay::ConvertScreenPointFromPixels(CefPoint(at.x, at.y));
}

// A drag's share of the message; true keeps it from the window it was for.
bool TakesDrag(WPARAM message, LPARAM info) {
  static PointerDrag::Press held = PointerDrag::Press::kNotMine;
  const PointerDrag& drag = Drag();
  if (!drag.pressed) return false;
  switch (message) {
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
      held = drag.pressed(PlaceOf(info));
      if (held != PointerDrag::Press::kTake) return false;
      // The moves outside Argo's windows come here too.
      SetCapture(reinterpret_cast<const MOUSEHOOKSTRUCT*>(info)->hwnd);
      return true;
    case WM_MOUSEMOVE:
      if (held != PointerDrag::Press::kNotMine && GetKeyState(VK_LBUTTON) >= 0) {
        // Let go where Argo didn't see it.
        const bool taken = std::exchange(held, PointerDrag::Press::kNotMine) == PointerDrag::Press::kTake;
        if (taken) ReleaseCapture();
        drag.released(PlaceOf(info));
        return taken;
      }
      if (held != PointerDrag::Press::kNotMine) {
        drag.moved(PlaceOf(info));
        return held == PointerDrag::Press::kTake;
      }
      if (GetKeyState(VK_LBUTTON) < 0) return false;
      if (drag.passed) {
        // A window opening under a still pointer says it moved as well.
        const POINT now = reinterpret_cast<const MOUSEHOOKSTRUCT*>(info)->pt;
        const POINT last = std::exchange(LastPoint(), now);
        if (now.x != last.x || now.y != last.y) drag.passed(PlaceOf(info));
      }
      if (!drag.over_edge(PlaceOf(info))) return false;
      // IDC_SIZEWE, in the form LoadCursorW takes whatever UNICODE says.
      SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(32644)));
      return true;
    case WM_LBUTTONUP: {
      const PointerDrag::Press was = std::exchange(held, PointerDrag::Press::kNotMine);
      if (was == PointerDrag::Press::kNotMine) return false;
      if (was == PointerDrag::Press::kTake) ReleaseCapture();
      drag.released(PlaceOf(info));
      return was == PointerDrag::Press::kTake;
    }
    default: return false;
  }
}

LRESULT CALLBACK MouseHook(int code, WPARAM message, LPARAM info) {
  if (code == HC_ACTION && TakesDrag(message, info)) return 1;
  if (code == HC_ACTION && message == WM_LBUTTONDOWN && Pressed() && GetKeyState(VK_CONTROL) >= 0 &&
      GetKeyState(VK_SHIFT) >= 0 && GetKeyState(VK_MENU) >= 0) {
    Pressed()();
  }
  if (code == HC_ACTION && message == WM_MBUTTONUP) {
    if (GetKeyState(VK_CONTROL) >= 0 && GetKeyState(VK_SHIFT) >= 0 && GetKeyState(VK_MENU) >= 0) MiddleClick() = std::chrono::steady_clock::now();
    else MiddleClick().reset();
  }
  if (code == HC_ACTION && (message == WM_MOUSEWHEEL || message == WM_MOUSEHWHEEL) && Wheel()) {
    const short turn = static_cast<short>(HIWORD(reinterpret_cast<const MOUSEHOOKSTRUCTEX*>(info)->mouseData));
    // The wheel's own up is positive, and its right.
    const bool sideways = message == WM_MOUSEHWHEEL;
    if (Wheel()(PlaceOf(info), sideways ? turn : 0, sideways ? 0 : -turn, GetKeyState(VK_SHIFT) < 0)) return 1;
  }
  if (code == HC_ACTION && message == WM_RBUTTONDOWN && RightPressed() && RightPressed()(PlaceOf(info))) return 1;
  return CallNextHookEx(nullptr, code, message, info);
}

// A hook on this thread only: it sees the presses meant for Argo's own windows.
void Watch() {
  LastPoint();
  static HHOOK hook = SetWindowsHookExW(WH_MOUSE, MouseHook, nullptr, GetCurrentThreadId());
  (void)hook;
}
#else
void Watch() {}
#endif

}  // namespace

void WatchPointerPresses(std::function<void()> pressed) {
  Pressed() = std::move(pressed);
  Watch();
}

void WatchPointerDrags(PointerDrag drag) {
  Drag() = std::move(drag);
  Watch();
}

void WatchRightPresses(std::function<bool(const CefPoint&)> pressed) {
  RightPressed() = std::move(pressed);
  Watch();
}

void WatchWheel(std::function<bool(const CefPoint&, double, double, bool)> turned) {
  Wheel() = std::move(turned);
  Watch();
}

bool PointerIn(cef_window_handle_t window) {
#if defined(_WIN32)
  POINT at;
  if (!window || !GetCursorPos(&at)) return false;
  return GetAncestor(WindowFromPoint(at), GA_ROOT) == GetAncestor(window, GA_ROOT);
#else
  return window != 0;
#endif
}

bool EscapeHeld() {
#if defined(_WIN32)
  return GetAsyncKeyState(VK_ESCAPE) < 0;
#else
  return false;
#endif
}

std::optional<CefPoint> PointerAt() {
#if defined(_WIN32)
  POINT at;
  if (GetCursorPos(&at)) return CefDisplay::ConvertScreenPointFromPixels(CefPoint(at.x, at.y));
#endif
  return std::nullopt;
}

bool InFront(cef_window_handle_t window) {
#if defined(_WIN32)
  return window && GetForegroundWindow() == GetAncestor(window, GA_ROOT);
#else
  return window != 0;
#endif
}

double MiddleClickAge() {
  if (!MiddleClick()) return -1;
  return std::chrono::duration<double>(std::chrono::steady_clock::now() - *MiddleClick()).count();
}

void MiddleClickTaken() { MiddleClick().reset(); }

bool LeftButtonHeld() {
#if defined(_WIN32)
  return GetKeyState(VK_LBUTTON) < 0;
#else
  return false;
#endif
}

void AfterRightRelease(std::function<void()> then) {
#if defined(_WIN32)
  // The button itself, whichever hand the mouse is set for.
  if (GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON) ? VK_LBUTTON : VK_RBUTTON) < 0) {
    CefPostDelayedTask(TID_UI, base::BindOnce(&AfterRightRelease, std::move(then)), 15);
    return;
  }
#endif
  // After the release has reached the window it was over.
  CefPostTask(TID_UI, base::BindOnce([](std::function<void()> run) { run(); }, std::move(then)));
}

bool AltHeld() {
#if defined(_WIN32)
  return GetKeyState(VK_MENU) < 0;
#else
  return false;
#endif
}

bool ControlHeld() {
#if defined(_WIN32)
  return GetKeyState(VK_CONTROL) < 0;
#else
  return false;
#endif
}

bool ShiftHeld() {
#if defined(_WIN32)
  return GetKeyState(VK_SHIFT) < 0;
#else
  return false;
#endif
}

}  // namespace argo
