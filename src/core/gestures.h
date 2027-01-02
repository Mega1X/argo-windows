// The touchpad's gestures the Mac's Argo has: two fingers sideways over the sidebar change the space, and a page pinched
// inward at its actual size is summarized. What they are is decided here, away from Windows.
#pragma once

#include <string>

namespace argo::core {

// A swipe over the sidebar, from the wheel's messages: Windows says neither when the fingers land nor when they lift, and
// goes on for a while after they do. So a swipe keeps to the direction it began in, changes one space, and is over once
// the wheel rests, or turns quick again after it had slowed down: the next swipe.
class SpaceSwipe {
 public:
  // `right` and `down` are the wheel's units, 120 to a mouse's notch; `at` is in seconds. A wheel turned with Shift is
  // one turned sideways.
  struct Step {
    int spaces = 0;      // 1: the next space, -1: the one before
    bool taken = false;  // the sidebar's list doesn't scroll by it
  };
  Step Wheel(double right, double down, bool shift, double at);

 private:
  enum class Way { kUndecided, kSideways, kList };
  Way way_ = Way::kUndecided;
  double last_ = -1000;    // when the wheel last turned
  double right_ = 0, down_ = 0;
  bool changed_ = false;   // this swipe has had its space
  double changed_at_ = 0;
  double slowest_ = 0;     // since then
};

// Tells of a page pinched inward at its actual size, by a line in the console: `mark` then "start" as the fingers move,
// "in" once they rest. For Argo's own world; a page that uses the pinch itself (a map, a drawing) keeps it.
std::string PinchScript(const std::string& mark);

}  // namespace argo::core
