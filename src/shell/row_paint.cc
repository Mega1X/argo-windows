#if defined(_WIN32)
#include <windows.h>
#include <dwmapi.h>
#endif

#include "shell/row_paint.h"

#include <functional>
#include <map>
#include <utility>
#include <vector>

#include "include/base/cef_callback.h"
#include "include/cef_task.h"
#include "include/views/cef_box_layout.h"
#include "include/views/cef_button_delegate.h"
#include "include/views/cef_label_button.h"
#include "include/views/cef_panel_delegate.h"
#include "include/wrapper/cef_closure_task.h"
#include "shell/overlay_paint.h"

namespace argo {
namespace {

// The views' ids: a row's ends, and the corners in them (kCornerId, +1 at the right, +2 at the bottom).
constexpr int kEndId = 7100;
constexpr int kCornerId = 7110;
constexpr int kHighlightId = 7120;  // a button with the engine's highlight on
constexpr size_t kMostImages = 96;  // colours being tried in the theme editor would pile up

bool IsCorner(int id) { return id >= kCornerId && id < kCornerId + 4; }

core::RowColor Parts(cef_color_t color) {
  return {static_cast<uint8_t>(CefColorGetR(color)), static_cast<uint8_t>(CefColorGetG(color)),
          static_cast<uint8_t>(CefColorGetB(color))};
}

// An image drawn once at each whole scale.
CefRefPtr<CefImage> Drawn(int kind, cef_color_t color, int wide, int high,
                          const std::function<std::vector<uint8_t>(int)>& pixels) {
  static std::map<std::pair<int, cef_color_t>, CefRefPtr<CefImage>> images;
  const std::pair<int, cef_color_t> key(kind, color);
  if (const auto it = images.find(key); it != images.end()) return it->second;
  if (images.size() >= kMostImages) images.clear();
  CefRefPtr<CefImage> image = CefImage::CreateImage();
  for (int scale = 1; scale <= 3; ++scale) {
    const std::vector<uint8_t> bgra = pixels(scale);
    image->AddBitmap(static_cast<float>(scale), wide * scale, high * scale, CEF_COLOR_TYPE_BGRA_8888,
                     CEF_ALPHA_TYPE_PREMULTIPLIED, bgra.data(), bgra.size());
  }
  images[key] = image;
  return image;
}

CefRefPtr<CefImage> CornerImage(int corner, cef_color_t outside) {
  return Drawn(corner, outside, core::kRowEdge, core::kRowCorner, [&](int scale) {
    return core::RowCornerPixels(scale, (corner & 1) != 0, (corner & 2) != 0, Parts(outside));
  });
}

// Corners are pictures; nothing presses them.
class NoPresses : public CefButtonDelegate {
 public:
  void OnButtonPressed(CefRefPtr<CefButton> button) override {}

 private:
  IMPLEMENT_REFCOUNTING(NoPresses);
};

// What a row's ends ask for. Left to their layout they would ask for all the height the sidebar has: the box layout
// gives a flexible child the whole room it is offered, even while it is only being measured. And a panel with nothing
// in it asks for the size it last had (CEF's view_view.h). The row's own layout stretches the ends to its height.
class AsksFor : public CefPanelDelegate {
 public:
  explicit AsksFor(int width) : width_(width) {}
  void SetWidth(int width) { width_ = width; }
  CefSize GetPreferredSize(CefRefPtr<CefView> view) override { return CefSize(width_, 1); }

 private:
  int width_;
  IMPLEMENT_REFCOUNTING(AsksFor);
};

CefRefPtr<CefPanel> MakeEnd(bool right) {
  CefRefPtr<CefPanel> end = CefPanel::CreatePanel(new AsksFor(core::kRowEdge));
  end->SetID(kEndId);
  for (const int bottom : {0, 2}) {
    CefRefPtr<CefLabelButton> corner = CefLabelButton::CreateLabelButton(new NoPresses(), CefString());
    corner->SetID(kCornerId + bottom + (right ? 1 : 0));
    corner->SetInsets(CefInsets());
    corner->SetFocusable(false);
    corner->SetEnabled(false);
    corner->SetMinimumSize(CefSize(core::kRowEdge, core::kRowCorner));
    corner->SetMaximumSize(CefSize(core::kRowEdge, core::kRowCorner));
    corner->SetVisible(false);
    end->AddChildView(corner);
    if (!bottom) end->AddChildView(CefPanel::CreatePanel(new AsksFor(1)));  // holds the corners apart
  }
  return end;
}

void LayoutEnd(CefRefPtr<CefView> view, bool right, int width) {
  CefRefPtr<CefPanel> end = view->AsPanel();
  CefBoxLayoutSettings settings;
  settings.horizontal = false;
  settings.cross_axis_alignment = right ? CEF_AXIS_ALIGNMENT_END : CEF_AXIS_ALIGNMENT_START;
  static_cast<AsksFor*>(end->GetDelegate().get())->SetWidth(width);  // MakeEnd's
  end->SetToBoxLayout(settings)->SetFlexForView(end->GetChildViewAt(1), 1);
}

void PaintIn(CefRefPtr<CefView> view, cef_color_t fill, cef_color_t ground) {
  view->SetBackgroundColor(fill);
  if (CefRefPtr<CefPanel> panel = view->AsPanel()) {
    for (size_t i = 0; i < panel->GetChildViewCount(); ++i) PaintIn(panel->GetChildViewAt(static_cast<int>(i)), fill, ground);
  } else if (IsCorner(view->GetID())) {
    // Only in a row that stands out: out of sight, a corner is nothing to a screen reader either.
    const bool rounded = fill != ground;
    if (rounded) {
      CefRefPtr<CefLabelButton> corner = view->AsButton()->AsLabelButton();
      const CefRefPtr<CefImage> image = CornerImage(view->GetID() - kCornerId, ground);
      // Disabled too, or the engine draws its own faded copy.
      corner->SetImage(CEF_BUTTON_STATE_NORMAL, image);
      corner->SetImage(CEF_BUTTON_STATE_DISABLED, image);
    }
    if (view->IsVisible() != rounded) view->SetVisible(rounded);
  }
}

// The row's own buttons, which are its direct children.
void EachButton(CefRefPtr<CefPanel> row, const std::function<void(CefRefPtr<CefButton>)>& use) {
  if (!row) return;
  for (size_t i = 0; i < row->GetChildViewCount(); ++i) {
    if (CefRefPtr<CefButton> button = row->GetChildViewAt(static_cast<int>(i))->AsButton()) use(button);
  }
}

bool Pointed(CefRefPtr<CefButton> button) {
  return button->GetState() == CEF_BUTTON_STATE_HOVERED || button->GetState() == CEF_BUTTON_STATE_PRESSED;
}

}  // namespace

void LayoutRow(CefRefPtr<CefPanel> row, CefRefPtr<CefView> label, int depth, int height) {
  if (row->GetChildViewCount() == 0 || row->GetChildViewAt(0)->GetID() != kEndId) {
    row->AddChildViewAt(MakeEnd(false), 0);
    row->AddChildView(MakeEnd(true));
  }
  LayoutEnd(row->GetChildViewAt(0), false, core::kRowEdge + 16 * depth);
  LayoutEnd(row->GetChildViewAt(static_cast<int>(row->GetChildViewCount()) - 1), true, core::kRowEdge);
  CefBoxLayoutSettings settings;
  settings.horizontal = true;
  settings.cross_axis_alignment = CEF_AXIS_ALIGNMENT_STRETCH;
  settings.minimum_cross_axis_size = height;
  row->SetToBoxLayout(settings)->SetFlexForView(label, 1);
}

void PaintRow(CefRefPtr<CefPanel> row, cef_color_t fill, cef_color_t ground) {
  if (row) PaintIn(row, fill, ground);
}

bool RowPointed(CefRefPtr<CefPanel> row) {
  bool pointed = false;
  EachButton(row, [&](CefRefPtr<CefButton> button) { pointed |= Pointed(button); });
  return pointed;
}

void RestRow(CefRefPtr<CefPanel> row) {
  EachButton(row, [](CefRefPtr<CefButton> button) {
    if (Pointed(button)) button->SetState(CEF_BUTTON_STATE_NORMAL);
  });
}

bool PaintedWhole(CefRefPtr<CefPanel> row) {
  bool whole = true;
  EachButton(row, [&](CefRefPtr<CefButton> button) { whole &= button->GetBackgroundColor() == row->GetBackgroundColor(); });
  return whole;
}

void TurnHighlightOn(CefRefPtr<CefButton> button) {
  button->SetID(kHighlightId);
  button->SetInkDropEnabled(true);
}

void TurnHighlightOff(CefRefPtr<CefButton> button) {
  button->SetID(0);
  button->SetInkDropEnabled(false);
}

void LetHighlightGo(CefRefPtr<CefButton> button, const std::string& name, cef_color_t ground) {
  if (button->GetID() != kHighlightId || Pointed(button)) return;
  // After the engine is done with the change it is telling of.
  CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<CefButton> left, std::string called, cef_color_t under) {
                if (!left->IsValid() || left->GetID() != kHighlightId || Pointed(left)) return;
                // Turned off, the engine drops what it draws; on again, it starts with nothing lit.
                left->SetInkDropEnabled(false);
                left->SetInkDropEnabled(true);
                if (!called.empty()) WatchOverlayPaint(called, left, under);
              }, button, name, ground));
}

CefRefPtr<CefImage> RowIcon(core::RowGlyph glyph, cef_color_t color) {
  return Drawn(4 + static_cast<int>(glyph), color, core::kGlyphSide, core::kGlyphSide,
               [&](int scale) { return core::RowGlyphPixels(scale, glyph, Parts(color)); });
}

void PaintTitleBar(CefRefPtr<CefWindow> window, cef_color_t color, cef_color_t ink, bool dark) {
#if defined(_WIN32)
  HWND handle = window ? window->GetWindowHandle() : nullptr;
  if (!handle) return;
  HIGHCONTRASTW contrast = {};
  contrast.cbSize = sizeof(contrast);
  if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0) && (contrast.dwFlags & HCF_HIGHCONTRASTON)) return;
  // By number, for older SDKs: DWMWA_USE_IMMERSIVE_DARK_MODE (the buttons' ink), DWMWA_CAPTION_COLOR, DWMWA_TEXT_COLOR.
  const BOOL dark_buttons = dark ? TRUE : FALSE;
  const COLORREF bar = RGB(CefColorGetR(color), CefColorGetG(color), CefColorGetB(color));
  const COLORREF words = RGB(CefColorGetR(ink), CefColorGetG(ink), CefColorGetB(ink));
  DwmSetWindowAttribute(handle, 20, &dark_buttons, sizeof(dark_buttons));
  DwmSetWindowAttribute(handle, 35, &bar, sizeof(bar));
  DwmSetWindowAttribute(handle, 36, &words, sizeof(words));
#else
  static_cast<void>(window);
  static_cast<void>(color);
  static_cast<void>(ink);
  static_cast<void>(dark);
#endif
}

}  // namespace argo
