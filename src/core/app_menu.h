// Argo's menu, under the button at the sidebar's top (Alt+F): Windows has no menu bar, so what the Mac keeps in its
// menus is one press away here. What it holds, in order, and what is left out where it can't work.
#pragma once

#include <string>
#include <vector>

namespace argo::core {

struct AppMenuRow {
  std::string id;     // the command it runs; "-" a line, ">" a submenu named `title`, "<" the submenu's end
  std::string title;
  bool enabled = true;
  std::string keys;   // the action whose keys it shows, when that isn't `id`
};

struct AppMenuState {
  bool page = false;       // a website is shown, not one of Argo's own pages
  bool incognito = false;
  bool own_space = false;  // incognito or blank: a window without the person's spaces
  bool full_screen = false;
  std::string zoom;        // the shown page's, "110%"
  std::string update;      // the version of an update that waits for a restart
};

std::vector<AppMenuRow> AppMenu(const AppMenuState& state);

}  // namespace argo::core
