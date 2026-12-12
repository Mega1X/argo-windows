// Help ▸ Essential Keyboard Shortcuts (the Mac's EssentialShortcutsWindow): the five shortcuts that matter most,
// in the Mac's order, with what each does and its keys on Windows.
#pragma once

#include <string>
#include <vector>

namespace argo::core {

struct EssentialShortcut {
  std::string title;
  std::string detail;
  std::vector<std::string> keys;  // the key caps, in the order they're pressed
};

std::vector<EssentialShortcut> EssentialShortcuts();

}  // namespace argo::core
