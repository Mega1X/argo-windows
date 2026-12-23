#include "shell/tab_key.h"

#if defined(_WIN32)
#include <windows.h>
#endif

namespace argo {
namespace {

std::function<bool()>& Pressed() {
  static std::function<bool()> pressed;
  return pressed;
}

#if defined(_WIN32)
LRESULT CALLBACK KeyHook(int code, WPARAM key, LPARAM info) {
  // Bit 31 is clear while the key goes down. HC_NOREMOVE (a peek) doesn't count.
  if (code == HC_ACTION && key == VK_TAB && !(info & (LPARAM{1} << 31)) && Pressed() && GetKeyState(VK_CONTROL) >= 0 &&
      GetKeyState(VK_SHIFT) >= 0 && GetKeyState(VK_MENU) >= 0 && Pressed()()) {
    return 1;
  }
  return CallNextHookEx(nullptr, code, key, info);
}
#endif

}  // namespace

void WatchTabKey(std::function<bool()> pressed) {
  const bool first = !Pressed();
  Pressed() = std::move(pressed);
#if defined(_WIN32)
  // A hook on this thread only: it sees the keys meant for Argo's own windows.
  if (first) SetWindowsHookExW(WH_KEYBOARD, KeyHook, nullptr, GetCurrentThreadId());
#else
  (void)first;
#endif
}

}  // namespace argo
