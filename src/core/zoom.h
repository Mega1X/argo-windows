// Page zoom, as the Mac's View menu has it (Zoom In, Zoom Out, Zoom to Actual
// Size): half a Chromium zoom level a step, 0 for actual size.
#pragma once

#include <string>

namespace argo::core {

// What a step does: in, out, or back to actual size.
enum class ZoomStep { kIn, kOut, kReset };

// The zoom level after `step` from `level`, as the Mac's zoom(by: ±0.5) and
// setZoomLevel(0), kept within Chromium's 25% to 500%.
double ZoomedLevel(double level, ZoomStep step);

// A zoom level as a percentage of actual size ("110%"); Chromium's level is the
// power of 1.2.
std::string ZoomPercent(double level);

}  // namespace argo::core
