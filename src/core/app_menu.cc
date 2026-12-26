#include "core/app_menu.h"

#include <utility>

#include "core/incognito.h"

namespace argo::core {

std::vector<AppMenuRow> AppMenu(const AppMenuState& state) {
  std::vector<AppMenuRow> all = {
      {"newTab", "New tab"},
      {"newWindow", "New window"},
      {"newIncognitoWindow", "New incognito window"},
      {"openStronghold", "New Stronghold window"},
      {"-", ""},
      {">", state.zoom.empty() ? "Zoom" : "Zoom (" + state.zoom + ")"},
      {"zoomIn", "Zoom in"},
      {"zoomOut", "Zoom out"},
      {"resetZoom", "Actual size"},
      {"<", ""},
      {"toggleFullScreen", state.full_screen ? "Exit full screen" : "Full screen"},
      {"-", ""},
      {"viewArchive", "History", true, "viewHistory"},
      {"viewDownloads", "Downloads"},
      {"openLibrary", "Library"},
      {"showArchive", "Archived tabs"},
  };
  const auto add = [&all](std::vector<AppMenuRow> rows) {
    for (AppMenuRow& row : rows) all.push_back(std::move(row));
  };
  if (!state.own_space) {
    add({{">", "Spaces"},
         {"newSpace", "New space\xE2\x80\xA6"},
         {"editSpace", "Edit space\xE2\x80\xA6"},
         {"manageSpaces", "Manage spaces\xE2\x80\xA6"},
         {"-", ""},
         {"importBookmarks", "Import bookmarks\xE2\x80\xA6"},
         {"exportSpaces", "Export spaces\xE2\x80\xA6"},
         {"<", ""}});
  }
  add({{"-", ""},
       {"clearBrowsingData", "Clear browsing data\xE2\x80\xA6"},
       {"print", "Print\xE2\x80\xA6"},
       {"addSplitView", "Split view"},
       {"captureFullPage", "Capture full page", state.page},
       {"find", "Find on page\xE2\x80\xA6"},
       {">", "More tools"},
       {"savePageAs", "Save page as\xE2\x80\xA6", state.page},
       {"share", "Share\xE2\x80\xA6", state.page},
       {"copyURL", "Copy address", state.page},
       {"pictureInPicture", "Picture in picture", state.page},
       {"siteControls", "Site controls", state.page},
       {"-", ""},
       {"taskManager", "Task manager"},
       {"devTools", "Developer tools", state.page},
       {"<", ""},
       {"-", ""},
       {"settings", "Settings\xE2\x80\xA6"},
       {">", "Help"},
       {"essentialShortcuts", "Keyboard shortcuts"},
       {"editShortcuts", "Change keyboard shortcuts\xE2\x80\xA6"},
       {"releaseNotes", "Release notes"},
       {"copyAppInfo", "Copy browser info"},
       {"revealData", "Show browser data"},
       {"<", ""}});
  if (state.update.empty()) {
    add({{"aboutUpdates", "Check for updates\xE2\x80\xA6"}});
  } else {
    add({{"restartToUpdate", "Restart to update to " + state.update}});
  }
  add({{"about", "About Argo"}, {"-", ""}, {"quit", "Quit Argo"}});

  if (!state.incognito) return all;
  std::vector<AppMenuRow> rows;
  for (AppMenuRow& row : all) {
    if (IncognitoAllowsFor(row.id)) rows.push_back(std::move(row));
  }
  return rows;
}

}  // namespace argo::core
