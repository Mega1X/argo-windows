#include "core/gestures.h"

#include <algorithm>
#include <cmath>

namespace argo::core {
namespace {

constexpr double kRest = 0.2;        // seconds without the wheel that end a swipe
constexpr double kDecided = 24;      // how far the fingers go before their direction counts
constexpr double kFar = 120;         // more than one notch, as on the Mac: one slow notch does nothing
constexpr double kAgain = 0.3;       // the least time between two spaces

}  // namespace

SpaceSwipe::Step SpaceSwipe::Wheel(double right, double down, bool shift, double at) {
  if (shift && right == 0) std::swap(right, down);
  if (at - last_ > kRest) {
    way_ = Way::kUndecided;
    right_ = down_ = 0;
    changed_ = false;
  }
  last_ = at;
  if (way_ == Way::kList) return {};
  if (way_ == Way::kUndecided) {
    down_ += down;
    if (std::abs(right_ + right) < kDecided && std::abs(down_) < kDecided) {
      right_ += right;
      return {};
    }
    if (std::abs(right_ + right) <= std::abs(down_) * 1.2) {
      way_ = Way::kList;
      return {};
    }
    way_ = Way::kSideways;
  }
  if (changed_) {
    // What is left of the last swipe runs out, slower and slower. Quick again: the fingers are back.
    const double speed = std::abs(right);
    if (at - changed_at_ < kAgain || speed < slowest_ * 3 + 8) {
      if (speed > 0) slowest_ = std::min(slowest_, speed);
      return {0, true};
    }
    changed_ = false;
    right_ = 0;
  }
  right_ += right;
  if (std::abs(right_) <= kFar) return {0, true};
  changed_ = true;
  changed_at_ = at;
  slowest_ = std::abs(right);
  return {right_ > 0 ? 1 : -1, true};
}

std::string PinchScript(const std::string& mark) {
  // The engine gives a page the touchpad's pinch as a wheel turned with Ctrl, in small steps: 100 times the logarithm of
  // the scale. A mouse's notch is far more. The Mac's rule: it began inward and came to 0.12 at least.
  return "(() => { if (window !== top || globalThis.argoPinch) return; globalThis.argoPinch = true;"
         " let sum = 0, first = 0, bad = false, end = 0;"
         " const rest = () => { const inward = !bad && first > 0 && sum >= 12; sum = 0; first = 0; bad = false; end = 0;"
         " if (inward) console.debug('" + mark + "in'); };"
         " addEventListener('wheel', e => { if (!e.ctrlKey || !e.isTrusted || !e.deltaY) return;"
         " if (!end) { console.debug('" + mark + "start');"
         " bad = Math.abs((window.visualViewport ? visualViewport.scale : 1) - 1) >= .01; }"
         " first = first || e.deltaY; sum += e.deltaY; if (Math.abs(e.deltaY) > 60) bad = true;"
         " clearTimeout(end); end = setTimeout(rest, 250);"
         // After the page has had it.
         " setTimeout(() => { if (e.defaultPrevented) bad = true; }, 0);"
         " }, {capture: true, passive: true}); })();";
}

}  // namespace argo::core
