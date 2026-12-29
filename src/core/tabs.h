// Decisions about tabs that need no window: what a tab's button says and
// which tab is shown after the shown one closes.
#pragma once

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace argo::core {

// Longest tab label, in characters, before it ends in an ellipsis.
inline constexpr size_t kTabLabelMax = 24;

// The page's title, else its host, else "New tab", shortened to kTabLabelMax.
std::string TabLabel(std::string_view title, std::string_view url);

// The tab shown after `closing` closes, as on the Mac (ArgoCore's CloseSuccessor):
// the tab shown just before it if that one is still open, else its neighbour on the
// left, else on the right. Nothing when it was the last tab.
template <typename Id>
std::optional<Id> CloseSuccessor(const Id& closing, const std::optional<Id>& previous,
                                 const std::vector<Id>& tabs) {
  const auto it = std::find(tabs.begin(), tabs.end(), closing);
  if (previous && *previous != closing &&
      std::find(tabs.begin(), tabs.end(), *previous) != tabs.end()) {
    return previous;
  }
  if (it == tabs.end()) return std::nullopt;
  if (it != tabs.begin()) return *(it - 1);
  if (it + 1 != tabs.end()) return *(it + 1);
  return std::nullopt;
}

// Closing a window's last page. The window stays, as on the Mac, where one without tabs stays open; Windows shows
// a new tab then. Only the window closing (its own button, Close Window, Quit) lets it go.
enum class AfterPage {
  kNothing,      // other pages are open
  kNewTab,       // it was the last one
  kCloseWindow,  // the window waited for it to close
};
AfterPage AfterPageGone(bool pages_left, bool window_closing);
// Whether closing a tab leaves it as it is: a new tab with no other page open would only make way for another.
bool CloseKeepsTab(bool start_page, bool others_open);

// The Mac's numbered and stepping shortcuts (ArgoCore's NumberedSidebarTab and
// WheelSpaceSwitch.menuTarget), for the window's own lists:
// The place among `count` tabs, in the sidebar's order, that Go to Tab `number`
// shows: 1-8 count from the top, 9 is the last tab. Nothing for none.
std::optional<size_t> NumberedTab(int number, size_t count);
// The space Go to Space `number` (1-9) shows among `count`.
std::optional<size_t> NumberedSpace(int number, size_t count);
// The space Next Space (`step` 1) or Previous Space (-1) shows from the one at
// `index`, wrapping round; nothing with one space.
std::optional<size_t> SteppedSpace(int step, size_t index, size_t count);

// Next Recent Tab and Previous Recent Tab, the Mac's ⌃Tab and ⌃⇧Tab (ArgoCore's
// RecentTabOrder): the tab on screen first, then the others by when each was last
// shown (a split as one, as recent as its newest pane), a tab never shown left out,
// and a pinned tab or favorite only while its page is loaded. Next (`step` 1) is the
// tab shown before this one, Previous (-1) the one shown longest ago.
struct RecentTab {
  double age = -1;  // seconds since it was last shown, -1 for never
  int split = 0;    // its split, 0 for none
  bool pinned = false;
  bool loaded = true;
};
std::optional<size_t> RecentTabFor(const std::vector<RecentTab>& tabs, size_t current, int step);

// Duplicate Tab, as the Mac's SidebarStore.duplicateTab (Arc's Duplicate): where
// the copy of a tab in `section` ("favorite", "pinned" or "today") goes. It stays in
// the background either way.
enum class DuplicatePlace {
  kAfter,       // right after the tab, in the same list and folder (a pinned tab's copy is pinned)
  kAfterSplit,  // right after the split the tab is a pane of, not in it as one pane more
  kTodayEnd,    // a favorite's copy is a Today tab, where new tabs go
};
DuplicatePlace DuplicatePlaceFor(std::string_view section, bool in_split);

// More than one window. Each space is shown in one window at a time, so its tabs
// have one owner (a window keeps the spaces it left open, out of sight, until
// another window wants one).
//
// The space New Window (Ctrl+N) opens on: the first of `spaces`, in the
// sidebar's order, that no window shows. Nothing when every one is shown; the
// window then gets a new space.
std::optional<std::string> FreeSpace(const std::vector<std::string>& spaces, const std::vector<std::string>& shown);

// Where a new window goes: `step` pixels right and down from the window it
// came from, back to the top left corner of `area` when it wouldn't fit.
struct WindowSpot {
  int x = 0, y = 0;
};
WindowSpot CascadedSpot(WindowSpot from, int width, int height, WindowSpot area_origin, int area_width,
                        int area_height, int step = 32);

// The smallest a browser window goes (the Mac's MainWindowController): below it the sidebar leaves the page no room.
constexpr int kWindowMinWidth = 640, kWindowMinHeight = 420;

// Whether a sidebar `wide` points wide has room for the word on the menu's button, beside Back, Forward, Reload and
// `more` buttons: cut off it read "☰…".
constexpr bool MenuButtonInFull(int wide, int more) { return wide >= 208 + 32 * more; }

// Where a window opens in the middle of a screen's work area; one that is too big keeps its title bar on it.
WindowSpot CenteredSpot(int width, int height, WindowSpot area_origin, int area_width, int area_height);

// Whether a window restored at `x`,`y` (`width` by `height`) can be taken hold of on a
// screen whose work area starts at `area_origin`: enough of its title bar is inside
// to drag it, 100 pixels across and 24 of its top 40. One that can't opens centred.
bool FrameShows(WindowSpot at, int width, int height, WindowSpot area_origin, int area_width, int area_height);

// Split View's panes along its length, after the Mac's SplitPaneLayout: each pane gets its
// stored share (`widths`, the split's width factors in pane order, negative for none: equal
// shares, and a stored one keeps its share of what is left) of `length` less the 10 pt gaps,
// and none drops below 220, the others giving up room. Stacked (`vertical`), a pane above a
// gap counts the gap in its minimum. With no room for the minimum, equal shares.
std::vector<double> SplitPaneLengths(const std::vector<double>& widths, size_t panes, double length,
                                     bool vertical, double gap = 10, double minimum = 220);

// Expand Current Split (the Mac's, Arc's): `pane` takes everything and the others the
// minimum, kept as width factors 1 and 0. On the Mac a drag or a double-click on a divider
// brings the panes back; Windows has no dividers, so Expand on the pane already expanded
// gives back equal shares (no factors).
std::vector<double> ExpandedSplitWidths(const std::vector<double>& widths, size_t panes, size_t pane);

}  // namespace argo::core
