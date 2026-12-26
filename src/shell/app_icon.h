// Argo's icon on its windows: the fluid A on a cream plate, in the title bar and on the taskbar.
#pragma once

#include "include/cef_image.h"
#include "include/views/cef_window.h"

namespace argo {

// Puts Argo's icon on the window. Read once from argo.png next to argo.exe; a build without the picture keeps
// the window's own.
void SetArgoIcon(CefRefPtr<CefWindow> window);

// The same picture for a view, 64 points wide; null for a build without it.
CefRefPtr<CefImage> ArgoPicture();

}  // namespace argo
