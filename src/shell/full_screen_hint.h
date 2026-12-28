// Words over the page for four seconds: whose page filled the screen and that Esc leaves, or that a tab opened behind.
#pragma once

#include <functional>
#include <string>

#include "include/views/cef_overlay_controller.h"
#include "include/views/cef_window.h"

namespace argo {

class FullScreenHint {
 public:
  // `pressed`: what a click on them does, if anything.
  void Show(CefRefPtr<CefWindow> window, const std::string& text, std::function<void()> pressed = nullptr);
  void Hide();
  CefRefPtr<CefOverlayController> overlay() const { return overlay_; }
  // The window is gone, and the overlay with it.
  void Forget() { overlay_ = nullptr; }

 private:
  CefRefPtr<CefOverlayController> overlay_;
};

}  // namespace argo
