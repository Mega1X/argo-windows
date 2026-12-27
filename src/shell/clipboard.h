// The system clipboard, for Copy URL and Paste and Go.
#pragma once

#include <optional>
#include <cstdint>
#include <string>
#include <vector>

namespace argo {

// Puts `text` (UTF-8) on the clipboard as plain text. False where it couldn't, and
// on systems other than Windows.
bool CopyToClipboard(const std::string& text);

// Puts an image on the clipboard: its PNG bytes (the "PNG" format, which keeps
// transparency) and a CF_DIB for apps that take only bitmaps. False where it
// couldn't, and on systems other than Windows.
bool CopyImageToClipboard(const std::vector<unsigned char>& png, const std::vector<std::uint8_t>& dib);

// The clipboard's plain text (UTF-8), or nullopt when it holds none, and on
// systems other than Windows.
std::optional<std::string> ClipboardText();

// The right Alt key is down: AltGr on keyboards that type characters with it,
// which Windows sends as Ctrl+Alt. False on systems other than Windows.
bool AltGrDown();
// Whether the key with Windows' virtual-key code `vk` is down now (false off Windows).
bool KeyHeld(int vk);
// Whether the key is held down, or was pressed and let go since this was last asked about it: a tap while
// Argo's window was busy.
bool KeyPressed(int vk);

// The system's sound for a key that does nothing. Silent on other systems.
void AlertSound();

}  // namespace argo
