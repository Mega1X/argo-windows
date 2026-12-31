// Argo's menu, under the button at the sidebar's top (Alt+F): Windows has no menu bar, so what the Mac keeps in its
// menus is one press away here. What it holds, in order, and what is left out where it can't work.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace argo::core {

struct AppMenuRow {
  // The command it runs; "-" a line, ">" a submenu named `title`, "<" the submenu's end, "#" words alone, "zoom" the row
  // with the zoom's own buttons, "show:<tab>" a saved tab.
  std::string id;
  std::string title;
  bool enabled = true;
  std::string keys;   // the action whose keys it shows, when that isn't `id`
  std::string glyph;  // its icon, a character of Windows' own icon font
};

// A favorite or pinned tab of the space.
struct AppMenuSaved {
  int tab = 0;
  std::string title;
  bool favorite = false;
};

struct AppMenuState {
  bool page = false;       // a website is shown, not one of Argo's own pages
  bool incognito = false;
  size_t spaces = 1;
  bool own_space = false;  // incognito or blank: a window without the person's spaces
  bool full_screen = false;
  bool toolbar = false;        // above the page, not in the sidebar
  bool toolbar_hides = false;  // and out of sight until it is needed
  std::string update;      // the version of an update that waits for a restart
  std::string section;     // where the shown tab is: "favorite", "pinned" or "today"
  std::vector<AppMenuSaved> saved;
};

std::vector<AppMenuRow> AppMenu(const AppMenuState& state);

// How the menu's card is measured, in points; its page (start_page.cc) draws to the same numbers.
constexpr int kAppMenuWidth = 312, kAppMenuRow = 30, kAppMenuLine = 9, kAppMenuEdge = 7;
// The height of the menu itself, or of the submenu whose ">" is row `open`: it opens in the menu's place, under a row
// that goes back.
int AppMenuHeight(const std::vector<AppMenuRow>& rows, int open = -1);

}  // namespace argo::core
