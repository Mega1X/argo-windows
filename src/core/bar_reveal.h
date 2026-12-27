// A toolbar that floats over its page and stays out of sight until the pointer comes to the page's top (the Mac's
// ToolbarAutoHide, with its distances and delays). Points are from the page's top left corner, y growing downward.
#pragma once

#include <cstdint>

namespace argo::core {

class BarReveal {
 public:
  static constexpr int kInside = 6;    // how far into the page the strip that brings it out reaches
  static constexpr int kSlack = 16;    // how far under the toolbar the pointer may drift
  static constexpr int kEvery = 100;   // how often to look, in ms

  // One look: the pointer (`seen` false when there is none), the page's width, how far above the page still counts, and
  // the toolbar's height. `held` keeps it out: its field is typed in, or its menu is open. Returns whether it is out.
  bool Look(bool seen, int x, int y, int width, int above, int bar, bool held, int64_t now);
  // Out now, whatever the pointer does; it goes the usual way.
  void BringOut();
  bool shown() const { return shown_; }

 private:
  bool shown_ = false;
  int64_t since_ = -1;  // when the pointer came to the strip, or left the toolbar
};

// Where the window's toolbar is: in the sidebar's top rows, in a bar above the page, or in one that floats over it.
enum class ToolbarPlace { kSidebar, kAbove, kFloats };
inline constexpr int kToolbarHeight = 44;

// `shown` and `hides` are the settings showToolbar and autoHideToolbar. A split's panes keep the toolbar in sight, as on
// the Mac (ToolbarAutoHide.floats).
ToolbarPlace ToolbarPlaceFor(bool shown, bool hides, bool split);

}  // namespace argo::core
