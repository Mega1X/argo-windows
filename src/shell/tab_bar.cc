// The tab list's scroll bar, and keeping the shown tab in sight. The engine's own bar lies past the sidebar's edge, out
// of sight: it still turns the wheel into scrolling. The list's place in it is its scroll (views' ScrollView, which on
// Windows moves its contents instead of a layer).
#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "core/scroll_thumb.h"
#include "include/base/cef_callback.h"
#include "include/cef_image.h"
#include "include/cef_task.h"
#include "include/views/cef_box_layout.h"
#include "include/wrapper/cef_closure_task.h"
#include "shell/browser_window.h"
#include "shell/pointer_press.h"

#define CHECK_TRACE(msg)                             \
  do {                                               \
    if (checking_) LOG(WARNING) << "check: " << msg; \
  } while (false)

namespace argo {
namespace {

// How far the scroll view goes past what is in sight: the engine's bar, with any width Windows gives it, is then under the
// page or past the window.
constexpr int kPastEdge = 48;

bool Holds(const CefRect& rect, const CefPoint& at) {
  return at.x >= rect.x && at.x < rect.x + rect.width && at.y >= rect.y && at.y < rect.y + rect.height;
}

}  // namespace

CefRefPtr<CefView> BrowserWindow::BuildTabScroll() {
  tab_scroll_ = CefScrollView::CreateScrollView(nullptr);
  tab_scroll_->SetContentView(tab_list_);
  tab_clip_ = CefPanel::CreatePanel(this);
  CefBoxLayoutSettings wide;
  wide.horizontal = true;
  wide.inside_border_insets = {0, 0, 0, -kPastEdge};
  CefRefPtr<CefBoxLayout> clip = tab_clip_->SetToBoxLayout(wide);
  tab_clip_->AddChildView(tab_scroll_);
  clip->SetFlexForView(tab_scroll_, 1);

  tab_bar_ = CefPanel::CreatePanel(this);
  tab_thumb_ = CefLabelButton::CreateLabelButton(this, CefString());
  tab_thumb_->SetAccessibleName("Scroll bar");
  tab_thumb_->SetFocusable(false);
  tab_thumb_->SetInkDropEnabled(false);
  tab_thumb_->SetInsets(CefInsets());
  tab_bar_->AddChildView(tab_thumb_);
  tab_bar_->SetVisible(false);

  tab_side_ = CefPanel::CreatePanel(this);
  CefBoxLayoutSettings row;
  row.horizontal = true;
  CefRefPtr<CefBoxLayout> layout = tab_side_->SetToBoxLayout(row);
  tab_side_->AddChildView(tab_clip_);
  tab_side_->AddChildView(tab_bar_);
  layout->SetFlexForView(tab_clip_, 1);
  return tab_side_;
}

void BrowserWindow::PaintTabThumb() {
  // What the rows scroll in is a layer of its own, which tab_clip_ doesn't cut off: it lies over any panel here. A
  // button's image has a layer as well, and the bar comes after the list.
  if (!tab_thumb_ || !thumb_length_) return;
  const cef_color_t color = ThumbColor();
  const std::pair<int, cef_color_t> look(thumb_length_, color);
  if (std::exchange(thumb_painted_, look) == look) return;
  CefRefPtr<CefImage> image = CefImage::CreateImage();
  for (int scale = 1; scale <= 3; ++scale) {
    const int wide = core::kThumbWide * scale, high = thumb_length_ * scale;
    std::vector<uint8_t> bgra;
    bgra.reserve(static_cast<size_t>(wide) * static_cast<size_t>(high) * 4);
    for (int i = 0; i < wide * high; ++i) {
      for (const auto part : {CefColorGetB(color), CefColorGetG(color), CefColorGetR(color)}) bgra.push_back(static_cast<uint8_t>(part));
      bgra.push_back(0xFF);
    }
    image->AddBitmap(static_cast<float>(scale), wide, high, CEF_COLOR_TYPE_BGRA_8888, CEF_ALPHA_TYPE_PREMULTIPLIED, bgra.data(), bgra.size());
  }
  tab_thumb_->SetImage(CEF_BUTTON_STATE_NORMAL, image);
}

void BrowserWindow::PlaceTabBarSoon() {
  // Outside the layout or the scroll that asks for it, once for all of them.
  if (std::exchange(tab_bar_asked_, true)) return;
  CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self) {
    self->tab_bar_asked_ = false;
    self->PlaceTabBar();
  }, CefRefPtr<BrowserWindow>(this)));
}

void BrowserWindow::PlaceTabBar() {
  if (!window_ || window_closing_ || !tab_bar_ || !tab_list_) return;
  const core::ScrollThumb thumb =
      core::ThumbFor(tab_clip_->GetBounds().height, tab_list_->GetBounds().height, -tab_list_->GetPosition().y);
  thumb_length_ = thumb.length;
  const int scrolled = -tab_list_->GetPosition().y;
  if (std::exchange(tabs_at_, scrolled) != scrolled && checking_) {
    LOG(WARNING) << "check: tabs scrolled to " << scrolled;
    TraceSidebar();
  }
  if (thumb.length) {
    CefBoxLayoutSettings column;
    column.horizontal = false;
    column.inside_border_insets = {thumb.top, 0, 0, 0};
    column.cross_axis_alignment = CEF_AXIS_ALIGNMENT_END;
    tab_bar_->SetToBoxLayout(column);
    PaintTabThumb();
  }
  if ((thumb.length > 0) != tab_bar_->IsVisible()) {
    // The rows give it its room, or have it back.
    tab_bar_->SetVisible(thumb.length > 0);
    Relayout();
  } else if (thumb.length) {
    tab_bar_->Layout();
  }
}

void BrowserWindow::WatchTabScroll(const CefPoint& at) {
  constexpr int64_t kEach = 40;
  if (tab_scroll_watched_ || !tab_bar_ || !tab_bar_->IsDrawn() || !Holds(tab_clip_->GetBoundsInScreen(), at)) return;
  tab_scroll_watched_ = true;
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self) {
    self->tab_scroll_watched_ = false;
    if (!self->window_ || self->window_closing_ || !self->tab_list_) return;
    if (-self->tab_list_->GetPosition().y != self->tabs_at_) self->PlaceTabBar();
    if (const std::optional<CefPoint> now = PointerAt()) self->WatchTabScroll(*now);
  }, CefRefPtr<BrowserWindow>(this)), kEach);
}

void BrowserWindow::ScrollTabsTo(int offset) {
  if (!tab_list_ || !tab_clip_) return;
  const int inside = core::ScrollInside(tab_clip_->GetBounds().height, tab_list_->GetBounds().height, offset);
  if (inside == -tab_list_->GetPosition().y) return;
  tab_list_->SetPosition(CefPoint(0, -inside));
  // The engine's bar takes the new place from the layout: the wheel goes on from there.
  tab_scroll_->InvalidateLayout();
  tab_clip_->Layout();
  PlaceTabBarSoon();
}

void BrowserWindow::KeepShownTabInSight() {
  // Once its row is made and laid out.
  CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self) {
    const Tab* tab = self->ShownTab();
    if (!self->window_ || self->window_closing_ || !tab || !tab->row || !self->tab_clip_ || !tab->row->IsVisible() || !tab->row->GetParentView()) return;
    const CefRect row = tab->row->GetBounds();
    self->ScrollTabsTo(core::OffsetToShow(self->tab_clip_->GetBounds().height, self->tab_list_->GetBounds().height,
                                          -self->tab_list_->GetPosition().y, row.y, row.height));
    if (!self->checking_) return;
    const CefRect list = self->tab_clip_->GetBoundsInScreen(), at = tab->row->GetBoundsInScreen();
    LOG(WARNING) << "check: shown tab " << (at.y >= list.y && at.y + at.height <= list.y + list.height ? "in sight" : "out of sight")
                 << ", scrolled " << -self->tab_list_->GetPosition().y;
  }, CefRefPtr<BrowserWindow>(this)));
}

bool BrowserWindow::PressTabBar(const CefPoint& at) {
  if (!OverSidebar(at) || !tab_bar_->IsDrawn() || !Holds(tab_bar_->GetBoundsInScreen(), at)) return false;
  const CefRect thumb = tab_thumb_->GetBoundsInScreen();
  drag_.kind = SidebarDrag::Kind::kBar;
  // Where on the thumb it was taken; beside it, the thumb comes to the pointer.
  drag_.grip = at.y >= thumb.y && at.y < thumb.y + thumb.height ? at.y - thumb.y : thumb.height / 2;
  DragTabBar(at);
  return true;
}

void BrowserWindow::DragTabBar(const CefPoint& at) {
  if (!tab_bar_ || !tab_bar_->IsDrawn()) return;
  ScrollTabsTo(core::OffsetForThumb(tab_clip_->GetBounds().height, tab_list_->GetBounds().height,
                                    at.y - tab_bar_->GetBoundsInScreen().y - drag_.grip));
}

}  // namespace argo
