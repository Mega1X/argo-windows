// Draws a tab's own icon with Windows: an emoji in colour (Direct2D), or a picture made smaller (WIC).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace argo {

// `side` x `side` pixels, blue, green, red, alpha, premultiplied, from the top left. Empty when it couldn't be drawn.
std::vector<std::uint8_t> EmojiPixels(const std::string& emoji, int side);

// A picture file's bytes (PNG, JPEG and what else Windows reads), whole and centered.
std::vector<std::uint8_t> PicturePixels(const std::string& file, int side);

}  // namespace argo
