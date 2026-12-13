// A page's DevTools for the Mac's developer commands: Developer Tools (F12, Ctrl+Alt+I) opens or closes them;
// JavaScript Console (Ctrl+Alt+J) and Inspect Elements (Ctrl+Alt+C) open them on the console or with the element
// picker armed, and the console closes them when it already shows. The frontend runs ArgoCore's script for the command
// (DevToolsFrontendCalls) once it has loaded, or at once when it's up.
#pragma once

#include <string>

#include "include/cef_browser.h"
#include "include/cef_client.h"

namespace argo {

enum class DevToolsCommand { kToggle, kConsole, kInspect };

// Runs `command` on `page`'s DevTools. `trace`: the website check's log.
void RunDevTools(CefRefPtr<CefBrowser> page, DevToolsCommand command, bool trace);

}  // namespace argo
