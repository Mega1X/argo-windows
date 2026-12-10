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

#if defined(_WIN32)
LRESULT CALLBACK MouseHook(int code, WPARAM message, LPARAM info) {
  if (code == HC_ACTION && message == WM_LBUTTONDOWN && Pressed() && GetKeyState(VK_CONTROL) >= 0 &&
      GetKeyState(VK_SHIFT) >= 0 && GetKeyState(VK_MENU) >= 0) {
    Pressed()();
  }
  return CallNextHookEx(nullptr, code, message, info);
}
#endif

}  // namespace

void WatchPointerPresses(std::function<void()> pressed) {
  const bool first = !Pressed();
  Pressed() = std::move(pressed);
#if defined(_WIN32)
  // A hook on this thread only: it sees the presses meant for Argo's own windows.
  if (first) SetWindowsHookExW(WH_MOUSE, MouseHook, nullptr, GetCurrentThreadId());
#else
  (void)first;
#endif
}

}  // namespace argo
