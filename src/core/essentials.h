// Help ▸ Essential Keyboard Shortcuts (the Mac's EssentialShortcutsWindow): the five shortcuts that matter most,
// in the Mac's order, with what each does.
#pragma once

#include <string>
#include <vector>

namespace argo::core {

struct EssentialShortcut {
  std::string id;  // the action whose keys the window shows, changed ones too
  std::string title;
  std::string detail;
};

std::vector<EssentialShortcut> EssentialShortcuts();

}  // namespace argo::core
