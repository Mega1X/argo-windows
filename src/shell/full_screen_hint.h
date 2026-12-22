// The words over a page that filled the screen, for four seconds: whose page it is and that Esc leaves.
#pragma once

#include <string>

#include "include/views/cef_overlay_controller.h"
#include "include/views/cef_window.h"

namespace argo {

class FullScreenHint {
 public:
  void Show(CefRefPtr<CefWindow> window, const std::string& text);
  void Hide();
  // The window is gone, and the overlay with it.
  void Forget() { overlay_ = nullptr; }

 private:
  CefRefPtr<CefOverlayController> overlay_;
};

}  // namespace argo
