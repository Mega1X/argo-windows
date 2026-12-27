// Change Icon…'s picture for a tab. As on the Mac, whatever is picked is drawn into a picture and kept beside the
// sites' icons, in the data folder's Favicons, under a key of the tab's own (its customIconKey in sidebar.json).
// UI thread.
#pragma once

#include <string>
#include <vector>

#include "include/cef_image.h"

namespace argo {

// The icon kept under `key`, 16 points wide, or null when there is none.
CefRefPtr<CefImage> KeptTabIcon(const std::string& key);

// Draws `emoji`, or `picture` (an image file's bytes) when there's no emoji, as the icon of `key`. False when it
// can't be drawn. `keep` false: only until Argo closes, for an incognito window's tab.
bool MakeTabIcon(const std::string& key, const std::string& emoji, const std::string& picture, bool keep);

// The tab has another icon now, or its site's again.
void RemoveTabIcon(const std::string& key);

// What was drawn, for the checks: "in color, 512 of 1024 pixels".
std::string DescribeTabIcon(const std::string& key);

// A sidebar icon as a picture for a page of Argo's own (a data address), empty where there is none.
std::string IconData(CefRefPtr<CefImage> icon);

}  // namespace argo
