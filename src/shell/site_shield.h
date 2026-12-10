// The shield for sites the person doesn't know yet (ArgoCore's SiteShield decides):
// the engine keeps Chromium's JavaScript JIT setting blocked, and USB, HID and serial
// devices blocked, for every site but the ones ArgoCore says open, as the Mac's engine
// does (cra::ApplyShield). CEF can't clear a setting type's exceptions, so each
// navigation sets its own site's: allowed when it opens, back to blocked when it
// doesn't any more (history cleared, unpinned, turned back on).
//
// Everything here runs on CEF's UI thread.
#pragma once

#include <string>

#include "include/cef_request_context.h"

namespace argo {

// A profile's defaults: blocked with ArgoCore, Chromium's own without it.
void ShieldContext(CefRefPtr<CefRequestContext> context);

// A frame of a page in `context` is about to load `url`: its site's settings as
// ArgoCore decides. `trace`: the website check logs the decision and the engine's value.
void ShieldNavigation(CefRefPtr<CefRequestContext> context, const std::string& url, bool trace);

}  // namespace argo
