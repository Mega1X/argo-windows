#include "core/essentials.h"

namespace argo::core {

std::vector<EssentialShortcut> EssentialShortcuts() {
  // The Mac's rows, with what they do on Windows: Ctrl+T opens a start page, where the Mac's opens the bar.
  return {
      {"newTab", "Open a New Tab", "Start a new tab with the address ready to type"},
      {"recentTab", "Switch to a Recent Tab", "Go back to the tab you used before"},
      {"copyURL", "Copy Page URL", "Copy the current tab's URL without trackers"},
      {"addSplitView", "Add Split View", "View multiple websites side-by-side"},
      {"newLittleWindow", "Open Little Window", "Use a smaller browser window for quick searches"},
  };
}

}  // namespace argo::core
