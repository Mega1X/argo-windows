#include "core/bar_reveal.h"

namespace argo::core {
namespace {
constexpr int64_t kDwell = 100;  // the pointer rests this long: one passing by brings nothing out
constexpr int64_t kLeave = 350;  // a hand that slips off and comes back keeps it
}  // namespace

bool BarReveal::Look(bool seen, int x, int y, int width, int above, int bar, bool held, int64_t now) {
  const bool inside = seen && x >= 0 && x <= width && y >= -above;
  const bool turning = shown_ ? !held && !(inside && y <= bar + kSlack) : held || (inside && y <= kInside);
  if (!turning) {
    since_ = -1;
    return shown_;
  }
  if (since_ < 0) since_ = now;
  if (held || now - since_ >= (shown_ ? kLeave : kDwell)) {
    shown_ = !shown_;
    since_ = -1;
  }
  return shown_;
}

void BarReveal::BringOut() {
  shown_ = true;
  since_ = -1;
}

ToolbarPlace ToolbarPlaceFor(bool shown, bool hides, bool split) {
  if (!shown) return ToolbarPlace::kSidebar;
  return hides && !split ? ToolbarPlace::kFloats : ToolbarPlace::kAbove;
}

}  // namespace argo::core
