// The system clipboard, for Copy URL and Paste and Go.
#pragma once

#include <optional>
#include <string>

namespace argo {

// Puts `text` (UTF-8) on the clipboard as plain text. False where it couldn't, and
// on systems other than Windows.
bool CopyToClipboard(const std::string& text);

// The clipboard's plain text (UTF-8), or nullopt when it holds none, and on
// systems other than Windows.
std::optional<std::string> ClipboardText();

// The right Alt key is down: AltGr on keyboards that type characters with it,
// which Windows sends as Ctrl+Alt. False on systems other than Windows.
bool AltGrDown();

// The system's sound for a key that does nothing. Silent on other systems.
void AlertSound();

}  // namespace argo
