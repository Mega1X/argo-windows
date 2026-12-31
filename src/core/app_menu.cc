#include "core/app_menu.h"

#include <utility>

#include "core/incognito.h"

namespace argo::core {

std::vector<AppMenuRow> AppMenu(const AppMenuState& state) {
  std::vector<AppMenuRow> all = {
      {"newTab", "New tab", true, "", "\xEE\x9C\x90"},                                // E710
      {"newWindow", "New window", true, "", "\xEE\x9E\x8B"},                          // E78B
      {"newIncognitoWindow", "New incognito window", true, "", "\xEE\xB4\x9A"},       // ED1A
      {"openStronghold", "New Stronghold window", true, "", "\xEE\x9C\xAE"},          // E72E
      {"-", ""},
      // On one of Argo's own pages its size would be every such page's, this menu's too.
      {"zoom", "Zoom", state.page, "", "\xEE\x9C\x9E"},                               // E71E
      {"-", ""},
  };
  const auto add = [&all](std::vector<AppMenuRow> rows) {
    for (AppMenuRow& row : rows) all.push_back(std::move(row));
  };
  if (!state.own_space) {
    // Argo's bookmarks are its favorites and pinned tabs.
    add({{">", "Bookmarks", true, "", "\xEE\x9C\xB4"},                                // E734
         {"favoriteTab", state.section == "favorite" ? "Remove from favorites" : "Add page to favorites", state.page, "",
          "\xEE\x9C\xB4"},
         {"pinTab", state.section == "pinned" ? "Unpin page" : "Pin page", state.page, "", "\xEE\x9C\x98"}});  // E718
    for (const bool favorite : {true, false}) {
      bool named = false;
      for (const AppMenuSaved& saved : state.saved) {
        if (saved.favorite != favorite) continue;
        if (!std::exchange(named, true)) add({{"-", ""}, {"#", favorite ? "Favorites" : "Pinned"}});
        add({{"show:" + std::to_string(saved.tab), saved.title}});
      }
    }
    if (state.saved.empty()) add({{"-", ""}, {"#", "Pages you save show here"}});
    add({{"-", ""},
         {"importBookmarks", "Import bookmarks\xE2\x80\xA6"},
         {"exportSpaces", "Export bookmarks\xE2\x80\xA6"},
         {"<", ""}});
  }
  add({{"viewArchive", "History", true, "viewHistory", "\xEE\xA0\x9C"},               // E81C
       {"viewDownloads", "Downloads", true, "", "\xEE\xA2\x96"},                      // E896
       {"openLibrary", "Library", true, "", "\xEE\xA3\xB1"}});                        // E8F1
  if (!state.own_space) {
    add({{">", "Spaces", true, "", "\xEE\xA2\xA9"},                                   // E8A9
         {"newSpace", "New space\xE2\x80\xA6"},
         {"editSpace", "Edit space\xE2\x80\xA6"},
         {"manageSpaces", "Manage spaces\xE2\x80\xA6"},
         {"-", ""},
         {"nextSpace", "Next space", state.spaces > 1},
         {"previousSpace", "Previous space", state.spaces > 1},
         {"<", ""}});
  }
  add({{">", "Window", true, "", "\xEE\x9C\xB7"},                                      // E737
       {"newBlankWindow", "New blank window"},
       {"newLittleWindow", "New little window"},
       {"closeLittleWindows", "Close little windows"},
       {"-", ""},
       {"toggleSidebar", "Hide or show the sidebar"},
       {"toggleFullScreen", state.full_screen ? "Exit full screen" : "Full screen"},
       {"stayOnTop", "Stay on top"}});
  if (state.toolbar) add({{"autoHideToolbar", state.toolbar_hides ? "Keep the toolbar in sight" : "Hide the toolbar until you need it"}});
  add({{"<", ""},
       // In the menu itself: inside Window nobody found it.
       {"toggleToolbar", state.toolbar ? "Hide toolbar" : "Show toolbar above the page", true, "", "\xEE\xA2\xA0"},  // E8A0
       {"-", ""},
       {"clearBrowsingData", "Clear browsing data\xE2\x80\xA6", true, "", "\xEE\x9D\x8D"},  // E74D
       {"print", "Print\xE2\x80\xA6", true, "", "\xEE\x9D\x89"},                      // E749
       {"addSplitView", "Split view", true, "", "\xEE\xA2\x9F"},                      // E89F
       {"find", "Find on page\xE2\x80\xA6", true, "", "\xEE\x9C\xA1"},                // E721
       {">", "More tools", true, "", "\xEE\xB1\xBA"},                                 // EC7A
       {"argoAskPage", "Ask about this page", state.page},
       {"argoSummarizePage", "Summarize this page", state.page},
       {"capturePage", "Capture part of the page", state.page},
       {"captureFullPage", "Capture full page", state.page},
       {"savePageAs", "Save page as\xE2\x80\xA6", state.page},
       {"share", "Share\xE2\x80\xA6", state.page},
       {"copyURL", "Copy address", state.page},
       {"pictureInPicture", "Picture in picture", state.page},
       {"siteControls", "Site controls", state.page},
       {"-", ""},
       {"reopenClosedTab", "Reopen closed tab"},
       {"showArchive", "Archived tabs"},
       {"clearArchive", "Clear archive"},
       {"joinNextMeeting", "Join meeting"},
       {"pauseAllMedia", "Pause all media"},
       {"proofDesk", "Writing desk"},
       {"-", ""},
       {"languageSettings", "Website languages\xE2\x80\xA6"},
       {"setDefaultBrowser", "Set as default browser"},
       {"taskManager", "Task manager"},
       {"devTools", "Developer tools", state.page},
       {"<", ""},
       {"-", ""},
       {"settings", "Settings\xE2\x80\xA6", true, "", "\xEE\x9C\x93"},                // E713
       {">", "Help", true, "", "\xEE\xA2\x97"},                                       // E897
       {"essentialShortcuts", "Keyboard shortcuts"},
       {"editShortcuts", "Change keyboard shortcuts\xE2\x80\xA6"},
       {"releaseNotes", "Release notes"},
       {"copyAppInfo", "Copy browser info"},
       {"revealData", "Show browser data"},
       {"<", ""}});
  if (state.update.empty()) {
    add({{"aboutUpdates", "Check for updates\xE2\x80\xA6", true, "", "\xEE\xA2\x95"}});  // E895
  } else {
    add({{"restartToUpdate", "Restart to update to " + state.update, true, "", "\xEE\xA2\x95"}});
  }
  add({{"about", "About Argo", true, "", "\xEE\xA5\x86"},                             // E946
       {"-", ""},
       {"quit", "Quit Argo", true, "", "\xEE\x9F\xA8"}});                             // E7E8

  if (!state.incognito) return all;
  std::vector<AppMenuRow> rows;
  for (AppMenuRow& row : all) {
    if (IncognitoAllowsFor(row.id)) rows.push_back(std::move(row));
  }
  return rows;
}

int AppMenuHeight(const std::vector<AppMenuRow>& rows, int open) {
  int height = 2 * kAppMenuEdge;
  if (open >= 0 && open < static_cast<int>(rows.size()) && rows[open].id == ">") {
    height += kAppMenuRow + kAppMenuLine;
    for (size_t i = static_cast<size_t>(open) + 1; i < rows.size() && rows[i].id != "<"; ++i) {
      height += rows[i].id == "-" ? kAppMenuLine : kAppMenuRow;
    }
    return height;
  }
  bool inside = false;
  for (const AppMenuRow& row : rows) {
    if (row.id == "<") inside = false;
    else if (!inside) height += row.id == "-" ? kAppMenuLine : kAppMenuRow;
    if (row.id == ">") inside = true;
  }
  return height;
}

}  // namespace argo::core
