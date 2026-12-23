#include "shell/pointer_press.h"

#if defined(_WIN32)
#include <windows.h>
#endif

namespace argo {
namespace {

std::function<void()>& Pressed() {
  static std::function<void()> pressed;
  return pressed;
}

std::function<bool()>& RightPressed() {
  static std::function<bool()> pressed;
  return pressed;
}

#if defined(_WIN32)
LRESULT CALLBACK MouseHook(int code, WPARAM message, LPARAM info) {
  if (code == HC_ACTION && message == WM_LBUTTONDOWN && Pressed() && GetKeyState(VK_CONTROL) >= 0 &&
      GetKeyState(VK_SHIFT) >= 0 && GetKeyState(VK_MENU) >= 0) {
    Pressed()();
  }
  if (code == HC_ACTION && message == WM_RBUTTONDOWN && RightPressed() && RightPressed()()) return 1;
  return CallNextHookEx(nullptr, code, message, info);
}

// A hook on this thread only: it sees the presses meant for Argo's own windows.
void Watch() {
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

void WatchRightPresses(std::function<bool()> pressed) {
  RightPressed() = std::move(pressed);
  Watch();
}

bool ControlHeld() {
#if defined(_WIN32)
  return GetKeyState(VK_CONTROL) < 0;
#else
  return false;
#endif
}

}  // namespace argo
