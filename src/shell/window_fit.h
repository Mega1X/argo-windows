// A small window as big as what's in it. A CefWindow's size is the whole window's, its title bar and edges too, while
// its preferred size is its contents': given that alone, the last row goes under the bottom edge.
#pragma once

#include <algorithm>
#include <string>

#include "core/tabs.h"
#include "include/base/cef_logging.h"
#include "include/views/cef_window.h"
#include "shell/sheet_color.h"

namespace argo {

// The work area of the screen that Argo's window last in front is on, the main screen without one (browser_window.cc).
CefRect ScreenInFront();

// CefWindow::CenterWindow puts a new window on the main screen, wherever Argo is: a person with two then sees nothing
// open. This is for a window that isn't up yet.
inline void CenterInFront(CefRefPtr<CefWindow> window, const CefSize& size) {
  const CefRect area = ScreenInFront();
  const int width = (std::min)(size.width, area.width), height = (std::min)(size.height, area.height);
  const core::WindowSpot at = core::CenteredSpot(width, height, {area.x, area.y}, area.width, area.height);
  window->SetBounds(CefRect(at.x, at.y, width, height));
}

// The window's size for `width` by its contents' height, or `least` when the contents don't say; wider when they need it.
inline CefSize SizeAroundContents(CefRefPtr<CefWindow> window, int width, int least) {
  const CefSize wanted = window->GetPreferredSize();
  const CefRect whole = window->GetBounds();
  const CefRect inside = window->GetClientAreaBoundsInScreen();
  const int across = std::clamp(whole.width - inside.width, 0, 60);
  const int down = std::clamp(whole.height - inside.height, 0, 100);
  return CefSize((std::max)(width, wanted.width + across), (wanted.height > 0 ? wanted.height : least) + down);
}

// For a window that's already up: the size again, now that Windows has given it its frame. In a check, says whether
// everything in it shows, in its colours.
inline void FitWindow(CefRefPtr<CefWindow> window, int width, int least, const std::string& name, bool checking) {
  const CefSize size = SizeAroundContents(window, width, least);
  const CefRect now = window->GetBounds();
  if (now.width != size.width || now.height != size.height) window->SetSize(size);
  // At 125% or 150% the title bar isn't a whole number of points: the last row can still be one short.
  const int missing = window->GetPreferredSize().height - window->GetClientAreaBoundsInScreen().height;
  if (missing > 0 && missing <= 2) window->SetSize(CefSize(size.width, size.height + missing));
  if (!checking) return;
  const int wanted = window->GetPreferredSize().height;
  const int given = window->GetClientAreaBoundsInScreen().height;
  LOG(WARNING) << "check: " << name << (given >= wanted ? " shows all of itself, " : " is cut off, ") << given << " of " << wanted;
  const int wrong = WrongColors(window);
  LOG(WARNING) << "check: " << name << (wrong == 0 ? " is in its colors" : " has wrong colors: " + std::to_string(wrong));
}

}  // namespace argo
