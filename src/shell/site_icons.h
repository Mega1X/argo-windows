// The sites' icons beside their tabs. A page names its icon and the engine fetches it from there, without cookies, as
// it does for any browser (never from an icon service); a copy is kept per site in the data folder's Favicons, as the
// Mac's FaviconCache keeps them, so tabs that haven't loaded have theirs. UI thread.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "include/cef_browser.h"
#include "include/cef_image.h"

namespace argo {

// The kept icon of `file` (core::SiteIconFile), 16 points wide, or null.
CefRefPtr<CefImage> KeptSiteIcon(const std::string& file);

// Fetches one of the icons `browser`'s page names; `done` gets it unless there is none to draw. `keep`: under `file`
// for the next time, which no incognito window does.
void FetchSiteIcon(CefRefPtr<CefBrowser> browser, const std::vector<CefString>& urls, const std::string& file, bool keep,
                   std::function<void(CefRefPtr<CefImage>)> done);

// Icons came into the folder (an import): the sites found without one are asked for again.
void LookAgainForSiteIcons();

// A quiet ring, for a page without an icon.
CefRefPtr<CefImage> BlankSiteIcon();

// The history went, and the sites these name with it.
void ForgetSiteIcons();

}  // namespace argo
