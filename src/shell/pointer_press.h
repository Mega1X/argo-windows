// Presses of the mouse anywhere in Argo's windows, pages included. The left button,
// for Lookout: a press on a link starts its page before the click lands, as on the
// Mac. The right one, for the menus of Back, Forward and the sidebar: a CEF button hears only the left.
// Windows only; elsewhere nothing is watched.
//
// Runs on CEF's UI thread, where Argo's windows and its pages' windows live.
#pragma once

#include <functional>
#include <optional>

#include "include/views/cef_window.h"

namespace argo {

// From now on, `pressed` runs at each plain left press (no Ctrl, Shift or Alt: those
// open the link in another tab or window, where a speculation in this page can't
// be used), before the page has it.
void WatchPointerPresses(std::function<void()> pressed);

// `pressed` runs at each right press with where it is; true takes the press, and what is under it never sees it.
void WatchRightPresses(std::function<bool(const CefPoint&)> pressed);

// The left button held and moved: the sidebar's edge and its rows. Points are on the screen, in DIPs.
struct PointerDrag {
  enum class Press { kNotMine, kWatch, kTake };
  // At a left press (two quick ones are two): kWatch follows the pointer until the button is up while what is under it
  // has the press too; kTake keeps the press, and every move, for this alone.
  std::function<Press(const CefPoint&)> pressed;
  std::function<void(const CefPoint&)> moved;
  std::function<void(const CefPoint&)> released;
  // Whether a pointer that only passes is over an edge to drag sideways: it shows as one.
  std::function<bool(const CefPoint&)> over_edge;
  // A pointer that only passes, wherever it is: a rest on a folder previews it.
  std::function<void(const CefPoint&)> passed;
};
void WatchPointerDrags(PointerDrag drag);

// `turned` runs at each turn of the wheel, or of two fingers on a touchpad, over Argo's own controls: how far right and
// down, 120 to a notch, and whether Shift is held. True takes it, and what is under it never scrolls. Over a page the
// touchpad's own turns go to the engine without passing here.
void WatchWheel(std::function<bool(const CefPoint& at, double right, double down, bool shift)> turned);

// Whether what is under the pointer is `window`, not another one over it; and whether Escape is down now.
bool PointerIn(cef_window_handle_t window);
bool EscapeHeld();
// Where the pointer is on the screen, in DIPs, none off Windows; and whether `window` is the one in front.
std::optional<CefPoint> PointerAt();
bool InFront(cef_window_handle_t window);

// Seconds since the middle button was let go over Argo with no key held, -1 for never; `taken` forgets it.
double MiddleClickAge();
void MiddleClickTaken();

// Whether Ctrl, Shift, Alt or the left button is down now. Always false off Windows.
bool ControlHeld();
bool ShiftHeld();
bool AltHeld();
bool LeftButtonHeld();
// Runs `then` once the right button is up, at once when it is: a menu opened under a held button gets its release.
void AfterRightRelease(std::function<void()> then);

}  // namespace argo
