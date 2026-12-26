// Paints the sidebar's rows, each as one shape. The engine's own highlight (its ink drop) is a button's, so a row of
// several buttons lit up in pieces, and stayed lit after the row had moved from under the pointer.
#pragma once

#include "core/row_look.h"
#include "include/cef_image.h"
#include "include/views/cef_panel.h"
#include "include/views/cef_window.h"

namespace argo {

constexpr int kLowRow = 28;  // a row of small words

// Lays the row's views side by side, `label` taking the room, indented for each folder it is in. The row's own views are
// in it already; the first call puts its rounded ends around them.
void LayoutRow(CefRefPtr<CefPanel> row, CefRefPtr<CefView> label, int depth, int height = core::kRowHeight);

// The whole row in `fill`, rounded where that differs from the `ground` it is on.
void PaintRow(CefRefPtr<CefPanel> row, cef_color_t fill, cef_color_t ground);

// Whether the pointer is on one of the row's buttons, as the engine last told them.
bool RowPointed(CefRefPtr<CefPanel> row);

// Its buttons forget the pointer, until it moves on them again.
void RestRow(CefRefPtr<CefPanel> row);

// For the website check: every view of the row has the row's colour.
bool PaintedWhole(CefRefPtr<CefPanel> row);

CefRefPtr<CefImage> RowIcon(core::RowGlyph glyph, cef_color_t color);

// The window's title bar in the sidebar's colour, on Windows 11; Windows 10 and high contrast keep Windows' own.
void PaintTitleBar(CefRefPtr<CefWindow> window, cef_color_t color, cef_color_t ink, bool dark);

}  // namespace argo
