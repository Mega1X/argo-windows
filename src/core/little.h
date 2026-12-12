// Little Window (the Mac's, after Arc's Little Arc): a small window of one page,
// opened from New Little Window, whose "Open in <space>" moves the page into a
// browser window. What it decides without a window.
#pragma once

#include <string>
#include <string_view>

namespace argo::core {

// Its size, and the smallest it goes (the Mac's LittleMetrics), and its bar's height.
inline constexpr int kLittleWidth = 1400;
inline constexpr int kLittleHeight = 900;
inline constexpr int kLittleMinWidth = 480;
inline constexpr int kLittleMinHeight = 360;
inline constexpr int kLittleBarHeight = 46;

// What its address pill shows (the Mac's LittleAddress.host): the host alone,
// without a leading "www.", an IPv6 host in brackets; empty for a page with no
// host to show (about:blank, an internal page, a file), shown as it is.
std::string LittleHost(std::string_view url);

// A page served over plain http, which the pill marks (Arc's hasInsecureContext).
bool LittleInsecure(std::string_view url);

// Where a link asking for a new tab or window opens (the Mac's LittleWindowLinks):
// in the Little Window itself for a Shift-click (Chromium's new window) or a new
// tab in front to a page it can load in place (http, https, file). Anything else
// (a sign-in window.open with features, an about:blank its opener fills) stays a
// pop-up of its own.
bool LoadsInLittleWindow(std::string_view url, bool shift_click, bool new_tab);

// Its button: "Open in <space>", the page moving to that space's Today.
std::string OpenInLabel(const std::string& space_name);

// Where it opens on a screen whose work area is `area_width` by `area_height`:
// its size (the one it was left at, or 1400 by 900), made to fit, and centred.
struct LittleFrame {
  int x = 0, y = 0, width = 0, height = 0;
};
LittleFrame LittleFrameIn(int area_x, int area_y, int area_width, int area_height, int width = kLittleWidth,
                          int height = kLittleHeight);

}  // namespace argo::core
