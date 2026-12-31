#include "core/row_look.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace argo::core {
namespace {

void Put(std::vector<uint8_t>& bgra, size_t pixel, RowColor color, double cover) {
  bgra[pixel * 4] = static_cast<uint8_t>(std::lround(color.blue * cover));
  bgra[pixel * 4 + 1] = static_cast<uint8_t>(std::lround(color.green * cover));
  bgra[pixel * 4 + 2] = static_cast<uint8_t>(std::lround(color.red * cover));
  bgra[pixel * 4 + 3] = static_cast<uint8_t>(std::lround(255 * cover));
}

// How far (x, y) is from the line between two points.
double FromLine(double x, double y, double x1, double y1, double x2, double y2) {
  const double dx = x2 - x1, dy = y2 - y1;
  const double along = std::clamp(((x - x1) * dx + (y - y1) * dy) / (dx * dx + dy * dy), 0.0, 1.0);
  return std::hypot(x - x1 - along * dx, y - y1 - along * dy);
}

}  // namespace

RowFill FillOfRow(bool shown, bool pointed) {
  return shown ? RowFill::kShown : pointed ? RowFill::kPointed : RowFill::kPlain;
}

bool RowOffersClose(bool shown, bool pointed, bool focused) { return shown || pointed || focused; }

std::vector<uint8_t> RowCornerPixels(int scale, bool right, bool bottom, RowColor outside) {
  const int wide = kRowEdge * scale, high = kRowCorner * scale;
  std::vector<uint8_t> bgra(static_cast<size_t>(wide) * high * 4);
  for (int y = 0; y < high; ++y) {
    for (int x = 0; x < wide; ++x) {
      // From the corner itself, whichever it is; the edge is smoothed over a pixel.
      const double from_side = (right ? wide - 1 - x : x) + 0.5, from_end = (bottom ? high - 1 - y : y) + 0.5;
      const double past = std::hypot(high - from_side, high - from_end) - high;
      Put(bgra, static_cast<size_t>(y) * wide + x, outside, std::clamp(past + 0.5, 0.0, 1.0));
    }
  }
  return bgra;
}

std::vector<uint8_t> RowGlyphPixels(int scale, RowGlyph glyph, RowColor color) {
  const int side = kGlyphSide * scale;
  std::vector<uint8_t> bgra(static_cast<size_t>(side) * side * 4);
  for (int row = 0; row < side; ++row) {
    for (int column = 0; column < side; ++column) {
      const double x = (column + 0.5) / scale, y = (row + 0.5) / scale;  // in points
      double away = 0;
      switch (glyph) {
        case RowGlyph::kRing: away = std::fabs(std::hypot(x - 8, y - 8) - 5); break;
        case RowGlyph::kPlus: away = (std::min)(FromLine(x, y, 8, 3.5, 8, 12.5), FromLine(x, y, 3.5, 8, 12.5, 8)); break;
        case RowGlyph::kOpen: away = (std::min)(FromLine(x, y, 4.5, 6.5, 8, 10), FromLine(x, y, 8, 10, 11.5, 6.5)); break;
        case RowGlyph::kClosed: away = (std::min)(FromLine(x, y, 6.5, 4.5, 10, 8), FromLine(x, y, 10, 8, 6.5, 11.5)); break;
        case RowGlyph::kPause: away = (std::min)(FromLine(x, y, 5.5, 4, 5.5, 12), FromLine(x, y, 10.5, 4, 10.5, 12)) - 0.6; break;
        // Inside its three sides, or on them.
        case RowGlyph::kPlay: away = (std::max)(5.5 - x, (std::fabs(y - 8) * 6.5 + (x - 12) * 4.5) / std::hypot(6.5, 4.5)); break;
        case RowGlyph::kDot: away = std::hypot(x - 8, y - 8) - 2.85; break;  // the Mac's, 7 points across
      }
      const double cover = std::clamp((0.65 - away) * scale + 0.5, 0.0, 1.0);
      Put(bgra, static_cast<size_t>(row) * side + column, color, glyph == RowGlyph::kRing ? cover * 0.6 : cover);
    }
  }
  return bgra;
}

}  // namespace argo::core
