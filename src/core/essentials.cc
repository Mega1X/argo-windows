#include "core/essentials.h"

namespace argo::core {

std::vector<EssentialShortcut> EssentialShortcuts() {
  // The Mac's rows, with what the keys do on Windows: Ctrl+T opens a start page, where the Mac's opens the bar.
  return {
      {"Open a New Tab", "Start a new tab with the address ready to type", {"Ctrl", "T"}},
      {"Switch to a Recent Tab", "Go back to the tab you used before", {"Ctrl", "Tab"}},
      {"Copy Page URL", "Copy the current tab's URL without trackers", {"Ctrl", "Shift", "C"}},
      {"Add Split View", "View multiple websites side-by-side", {"Alt", "Shift", "="}},
      {"Open Little Window", "Use a smaller browser window for quick searches", {"Ctrl", "Alt", "N"}},
  };
}

}  // namespace argo::core
