#include "core/zoom.h"

#include <algorithm>
#include <cmath>

namespace argo::core {

namespace {
// Chromium's limits (blink::kMinimumBrowserZoomFactor, kMaximumBrowserZoomFactor) as levels.
const double kMinLevel = std::log(0.25) / std::log(1.2);
const double kMaxLevel = std::log(5.0) / std::log(1.2);
}  // namespace

double ZoomedLevel(double level, ZoomStep step) {
  switch (step) {
    case ZoomStep::kReset:
      return 0;
    case ZoomStep::kIn:
      return std::min(kMaxLevel, std::max(kMinLevel, level) + 0.5);
    case ZoomStep::kOut:
      return std::max(kMinLevel, std::min(kMaxLevel, level) - 0.5);
  }
  return level;
}

std::string ZoomPercent(double level) {
  return std::to_string(static_cast<int>(std::lround(std::pow(1.2, level) * 100))) + "%";
}

}  // namespace argo::core
