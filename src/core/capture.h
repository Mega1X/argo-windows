// Capture Full Page and Capture in Portrait Mode (the Mac's File menu, Arc's):
// the page as a PNG, copied to the clipboard.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace argo::core {

// The tallest full-page capture, in CSS pixels, as the Mac clips it.
constexpr double kCaptureMaxHeight = 16384;

// The phone the portrait capture lays the page out for: 390 × 844 at 3x (the
// layout a site gives an iPhone 15), as the Mac's capturePortrait.
constexpr int kPortraitWidth = 390;
constexpr int kPortraitHeight = 844;
constexpr int kPortraitScale = 3;

// Page.captureScreenshot's parameters for the whole page of `width` × `height`
// CSS pixels (Page.getLayoutMetrics' cssContentSize), clipped to the tallest.
std::string FullPageCaptureParams(double width, double height);

// Capture… (the Mac's ⇧⌘2): the page dims, a click takes the part under the pointer and a drag a rectangle, Escape or a
// right click neither. A promise of {x, y, width, height} in the page's CSS pixels, from its top left corner, or null.
// For a world of Argo's own in the page's top frame.
extern const char kCaptureAreaScript[];
// Page.captureScreenshot's parameters for that part of the page.
std::string AreaCaptureParams(double x, double y, double width, double height);

// The clipboard's CF_DIB for top-down BGRA pixels: a BITMAPINFOHEADER (40 bytes,
// 32 bits a pixel, no compression) and the rows bottom-up. Empty when the pixels
// don't fill `width` × `height`.
std::vector<std::uint8_t> DibFromBgra(int width, int height, const std::vector<std::uint8_t>& bgra);

// The notices, in the Mac's words.
constexpr const char* kCaptureInProgress = "Capture in Progress";
constexpr const char* kCaptureCopied = "Screenshot Copied to Clipboard";
constexpr const char* kCaptureFailed = "Capture Failed";

}  // namespace argo::core
