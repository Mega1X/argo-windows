// How a row of the sidebar looks: one rounded shape for the whole row, the Mac's (its corner is 10 points), whatever
// buttons the row holds. The pixels here are drawn by src/shell/row_paint.cc.
#pragma once

#include <cstdint>
#include <vector>

namespace argo::core {

enum class RowFill { kPlain, kPointed, kShown };

// The shown tab, and the picked ones, keep their colour under the pointer.
RowFill FillOfRow(bool shown, bool pointed);

// Whether a tab's × is in sight: on the shown tab, under the pointer, and when the Tab key has come to it.
bool RowOffersClose(bool shown, bool pointed, bool focused);

constexpr int kRowHeight = 36;
constexpr int kRowCorner = 10;  // the radius
// Room at a row's ends for its corners. Past it the curve is under a quarter of a point from the edge.
constexpr int kRowEdge = 8;

struct RowColor {
  uint8_t red = 0, green = 0, blue = 0;
};

// A row's top left corner (or the one `right` and `bottom` name): what is outside the curve, in `outside`, over nothing.
// kRowEdge by kRowCorner points at `scale` pixels to the point; premultiplied BGRA.
std::vector<uint8_t> RowCornerPixels(int scale, bool right, bool bottom, RowColor outside);

// What stands where a site's icon would: a quiet ring for a page without one, a plus for New tab, and a folder's arrow. A
// playing tab's card has the pause and play signs, and a tab that uses the camera or the microphone a dot.
enum class RowGlyph { kRing, kPlus, kOpen, kClosed, kPause, kPlay, kDot };
constexpr int kGlyphSide = 16;
std::vector<uint8_t> RowGlyphPixels(int scale, RowGlyph glyph, RowColor color);

}  // namespace argo::core
