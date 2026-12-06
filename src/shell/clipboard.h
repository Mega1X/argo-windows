// The system clipboard, for Copy URL.
#pragma once

#include <string>

namespace argo {

// Puts `text` (UTF-8) on the clipboard as plain text. False where it couldn't, and
// on systems other than Windows.
bool CopyToClipboard(const std::string& text);

}  // namespace argo
