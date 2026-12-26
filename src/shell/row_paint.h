// Paints the sidebar's rows, each as one shape. The engine's own highlight (its ink drop) is a button's, so a row of
// several buttons lit up in pieces, and stayed lit after the row had moved from under the pointer.
#pragma once

#include <string>

#include "core/row_look.h"
#include "include/cef_image.h"
#include "include/views/cef_button.h"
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

// The engine's highlight, for a button that stands alone. On its own it stays on a button that was pressed after the
// pointer has gone, as if the button were still chosen: the window's OnButtonStateChanged calls LetHighlightGo.
void TurnHighlightOn(CefRefPtr<CefButton> button);
void TurnHighlightOff(CefRefPtr<CefButton> button);
// Takes it away once the pointer has left the button, or the button is off. In the website check, with a `name`, looks
// at the screen for `ground` where it was.
void LetHighlightGo(CefRefPtr<CefButton> button, const std::string& name, cef_color_t ground);

CefRefPtr<CefImage> RowIcon(core::RowGlyph glyph, cef_color_t color);

// The window's title bar in the sidebar's colour, on Windows 11; Windows 10 and high contrast keep Windows' own.
void PaintTitleBar(CefRefPtr<CefWindow> window, cef_color_t color, cef_color_t ink, bool dark);

}  // namespace argo
