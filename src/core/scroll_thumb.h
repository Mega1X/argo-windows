// The tab list's scroll bar. The engine draws Windows' own, which follows Windows and not the space: a white strip in a
// dark sidebar, a grey one in a coloured. Argo draws a thin one instead; this is where it goes.
#pragma once

namespace argo::core {

constexpr int kThumbWide = 4;     // the bar itself
constexpr int kThumbRoom = 10;    // what it and the gap beside it take from the rows
constexpr int kThumbLeast = 32;   // a very long list's is still there to take hold of

struct ScrollThumb {
  int top = 0;
  int length = 0;  // 0: everything is in sight, no bar
};

// For `view` points of a list that is `content` long, scrolled down by `offset`.
ScrollThumb ThumbFor(int view, int content, int offset);

// `offset` kept inside the list.
int ScrollInside(int view, int content, int offset);

// Where the list is with the thumb's top at `top`.
int OffsetForThumb(int view, int content, int top);

// The least scroll from `offset` that brings all of a row into sight.
int OffsetToShow(int view, int content, int offset, int row_top, int row_height);

}  // namespace argo::core
