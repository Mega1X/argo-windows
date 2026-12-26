// The colours of what floats over a page: a view loses the colour it was given when it joins a window, so a floating panel
// takes its own once it has. Without one the page shows through its words.
#pragma once

#include <string>

#include "include/internal/cef_types.h"
#include "include/views/cef_view.h"

namespace argo {

// `view`, its panels and its buttons take `color`. After AddOverlayView, never before.
void PaintOverlay(CefRefPtr<CefView> view, cef_color_t color);

// For the website checks: says in the log once the screen shows `color` 3 points in from the view's top left corner.
void WatchOverlayPaint(const std::string& name, CefRefPtr<CefView> view, cef_color_t color);

}  // namespace argo
