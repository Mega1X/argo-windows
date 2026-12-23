// The Tab key while one of Argo's own fields has the cursor. Chromium moves the
// focus on Tab before a field's delegate hears of the key, so the command bar's
// scopes ("youtube" Tab) take it here first. Windows only; elsewhere nothing is
// watched.
//
// Runs on CEF's UI thread, where Argo's windows live.
#pragma once

#include <functional>

namespace argo {

// From now on, `pressed` runs at each plain Tab (no Shift, Ctrl or Alt). True takes
// the key: the focus stays where it is.
void WatchTabKey(std::function<bool()> pressed);

}  // namespace argo
