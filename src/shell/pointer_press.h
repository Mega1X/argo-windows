// Presses of the mouse anywhere in Argo's windows, pages included. The left button,
// for Lookout: a press on a link starts its page before the click lands, as on the
// Mac. The right one, for the menus of Back and Forward: a CEF button hears only the left.
// Windows only; elsewhere nothing is watched.
//
// Runs on CEF's UI thread, where Argo's windows and its pages' windows live.
#pragma once

#include <functional>

namespace argo {

// From now on, `pressed` runs at each plain left press (no Ctrl, Shift or Alt: those
// open the link in another tab or window, where a speculation in this page can't
// be used), before the page has it.
void WatchPointerPresses(std::function<void()> pressed);

// `pressed` runs at each right press; true takes the press, and what is under it never sees it.
void WatchRightPresses(std::function<bool()> pressed);

// Whether Ctrl is down now. Always false off Windows.
bool ControlHeld();

}  // namespace argo
