// Presses of the mouse's left button anywhere in Argo's windows, pages included,
// for Lookout: a press on a link starts its page before the click lands, as on the
// Mac. Windows only; elsewhere nothing is watched.
//
// Runs on CEF's UI thread, where Argo's windows and its pages' windows live.
#pragma once

#include <functional>

namespace argo {

// From now on, `pressed` runs at each plain left press (no Ctrl, Shift or Alt: those
// open the link in another tab or window, where a speculation in this page can't
// be used), before the page has it.
void WatchPointerPresses(std::function<void()> pressed);

}  // namespace argo
