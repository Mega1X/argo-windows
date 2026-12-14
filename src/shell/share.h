// Share… (the Mac's File ▸ Share…, its share menu): the shown page's link, in Windows' Share window, from which the
// person picks an app, a nearby PC or a contact. Argo sends nothing itself.
#pragma once

#include <string>

#include "include/views/cef_window.h"

namespace argo {

// Opens Windows' Share window on `window` with the page's title and address. `show` false (the website check): all
// but the window itself, to see that Windows took the link. A short word for the log: "shared", "ready", or why not.
std::string SharePage(CefRefPtr<CefWindow> window, const std::string& title, const std::string& url, bool show);

}  // namespace argo
