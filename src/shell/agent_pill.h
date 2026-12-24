// What an agent is doing, at the bottom of the window it works in, with Take Over beside it (the Mac's agent pill).
#pragma once

#include <string>

#include "include/views/cef_window.h"

namespace argo {

class AgentPill {
 public:
  static void Show(CefRefPtr<CefWindow> window, const std::string& text);
  static void Hide();
  static bool Shown();
  // The window has a new size, or is gone with the pill in it.
  static void Place(CefRefPtr<CefWindow> window);
  static void Forget(CefRefPtr<CefWindow> window);
};

}  // namespace argo
