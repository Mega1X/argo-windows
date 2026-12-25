#include "core/incognito.h"

#include <array>

namespace argo::core {

bool IncognitoAllowsFor(std::string_view command) {
  static constexpr std::array<std::string_view, 19> kLeftOut = {
      "newSpace", "editSpace", "deleteSpace", "newProfile", "shareFavorites", "importBookmarks", "exportSpaces",
      "pinTab", "favoriteTab", "newFolder", "newLiveFolder", "renameFolder", "collapseAllFolders", "expandAllFolders",
      "addSplitView", "closeSplitPane", "separateFromSplit", "flipSplitOrientation", "reopenClosedTab",
  };
  if (command.starts_with("spaceEngine:")) return false;
  for (std::string_view left : kLeftOut) {
    if (command == left) return false;
  }
  return true;
}

}  // namespace argo::core
