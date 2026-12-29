#include "core/scroll_thumb.h"

#include <algorithm>
#include <cstdint>

namespace argo::core {

ScrollThumb ThumbFor(int view, int content, int offset) {
  if (view <= 0 || content <= view) return {};
  ScrollThumb thumb;
  thumb.length = std::clamp(static_cast<int>(static_cast<int64_t>(view) * view / content), (std::min)(kThumbLeast, view), view);
  thumb.top = static_cast<int>(static_cast<int64_t>(view - thumb.length) * ScrollInside(view, content, offset) / (content - view));
  return thumb;
}

int ScrollInside(int view, int content, int offset) { return std::clamp(offset, 0, (std::max)(0, content - view)); }

int OffsetForThumb(int view, int content, int top) {
  const int way = view - ThumbFor(view, content, 0).length;
  if (content <= view || way <= 0) return 0;
  return ScrollInside(view, content, static_cast<int>((static_cast<int64_t>(top) * (content - view) + way / 2) / way));
}

int OffsetToShow(int view, int content, int offset, int row_top, int row_height) {
  if (row_top + row_height > offset + view) offset = row_top + row_height - view;
  if (row_top < offset) offset = row_top;
  return ScrollInside(view, content, offset);
}

}  // namespace argo::core
