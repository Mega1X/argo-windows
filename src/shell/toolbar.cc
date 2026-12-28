// The toolbar: Back, Forward, Reload, the address field and Argo's menu. They are in the sidebar's top rows until View ▸
// Show Toolbar's setting (the Mac's showToolbar) puts them in a bar above the page. That bar can also float over the page,
// out of sight until the pointer is at the top (autoHideToolbar). The same views move between the three places, so what
// uses them doesn't ask where they are.
#include <algorithm>
#include <chrono>
#include <string>
#include <utility>

#include "include/base/cef_callback.h"
#include "include/cef_task.h"
#include "include/views/cef_box_layout.h"
#include "include/wrapper/cef_closure_task.h"
#include "shell/browser_window.h"
#include "shell/overlay_paint.h"
#include "shell/pointer_press.h"

#define CHECK_TRACE(msg)                             \
  do {                                               \
    if (checking_) LOG(WARNING) << "check: " << msg; \
  } while (false)

namespace argo {
namespace {

constexpr int kFieldAt = 4;     // the field's place among the row's views, after the pop-ups button
constexpr int kBarEdge = 1;     // the line around the command bar's rows over a page
constexpr int kBarInside = 6;   // from that line to the rows
constexpr int kBarBelow = 4;    // from the field to the line

bool Holds(const CefRect& rect, const CefPoint& at) {
  return at.x >= rect.x && at.x < rect.x + rect.width && at.y >= rect.y && at.y < rect.y + rect.height;
}

CefRefPtr<CefPanel> Framed(int inside) {
  CefRefPtr<CefPanel> panel = CefPanel::CreatePanel(nullptr);
  CefBoxLayoutSettings column;
  column.horizontal = false;
  column.inside_border_insets = {inside, inside, inside, inside};
  panel->SetToBoxLayout(column);
  return panel;
}

}  // namespace

// static
bool BrowserWindow::toolbar_on_ = false;
// static
bool BrowserWindow::toolbar_hides_ = false;

// static
void BrowserWindow::ToolbarSettingChanged() {
  toolbar_on_ = core::SettingOn("showToolbar");
  toolbar_hides_ = core::SettingOn("autoHideToolbar");
  for (BrowserWindow* window : Windows()) window->PlaceToolbarSoon();
}

void BrowserWindow::ToggleToolbarSetting(const std::string& key) {
  const bool on = !core::SettingOn(key);
  const bool saved = core::ChangeSetting(key, on ? "1" : "0");
  CHECK_TRACE("setting " << key << "=" << on << (saved ? " saved" : " not saved"));
  if (!saved) return;
  ToolbarSettingChanged();
  RefreshSettingsPages();
}

core::ToolbarPlace BrowserWindow::WantedToolbarPlace() {
  const Tab* shown = ShownTab();
  return core::ToolbarPlaceFor(toolbar_on_, toolbar_hides_, shown && shown->split != 0);
}

void BrowserWindow::PlaceToolbarSoon() {
  // Once this press or keystroke is done: it can be on a view that moves.
  CefPostTask(TID_UI, base::BindOnce(&BrowserWindow::PlaceToolbar, CefRefPtr<BrowserWindow>(this)));
}

void BrowserWindow::PlaceToolbar() {
  if (!window_ || window_closing_ || !sidebar_ || !toolbar_) return;
  const core::ToolbarPlace place = WantedToolbarPlace();
  if (place == toolbar_place_) return;
  const bool typing = address_->HasFocus();
  if (bar_->IsVisible()) HideBar();
  MoveToolbar(place);
  PaintToolbar();
  ShowToolbarPlace();
  Relayout();
  // The field had the keys: moving took them.
  if (typing) {
    BringOutAddress();
    address_->RequestFocus();
  } else {
    SettleSidebar();
  }
  CHECK_TRACE("toolbar " << (place == core::ToolbarPlace::kSidebar ? "in the sidebar"
                             : place == core::ToolbarPlace::kAbove ? "above the page"
                                                                   : "over the page"));
  if (place == core::ToolbarPlace::kFloats) WatchToolbar(++toolbar_watch_);
}

void BrowserWindow::MoveToolbar(core::ToolbarPlace place) {
  const core::ToolbarPlace was = std::exchange(toolbar_place_, place);
  toolbar_reveal_ = core::BarReveal();
  CefRefPtr<CefBoxLayout> row = nav_->GetLayout()->AsBoxLayout();
  if (was == core::ToolbarPlace::kSidebar) {
    // One row of it all: the field takes the gap's room.
    sidebar_->RemoveChildView(nav_);
    sidebar_->RemoveChildView(address_);
    sidebar_->RemoveChildView(bar_);
    nav_gap_->SetVisible(false);
    nav_->AddChildViewAt(address_, kFieldAt);
    row->SetFlexForView(address_, 1);
    FloatBarRows();
  } else {
    const CefRefPtr<CefPanel> home = was == core::ToolbarPlace::kAbove ? toolbar_ : toolbar_float_;
    // The share goes with the view: left on it, the row would take half of the sidebar's height.
    home->GetLayout()->AsBoxLayout()->ClearFlexForView(nav_);
    home->RemoveChildView(nav_);
  }
  if (place == core::ToolbarPlace::kSidebar) {
    row->ClearFlexForView(address_);
    nav_->RemoveChildView(address_);
    nav_gap_->SetVisible(true);
    bar_ground_->RemoveChildView(bar_);
    sidebar_->AddChildViewAt(nav_, 0);
    sidebar_->AddChildViewAt(address_, 1);
    sidebar_->AddChildViewAt(bar_, 2);
    return;
  }
  if (place == core::ToolbarPlace::kFloats && !toolbar_overlay_) {
    toolbar_float_ = CefPanel::CreatePanel(this);
    ToolbarRow(toolbar_float_);
    toolbar_overlay_ = window_->AddOverlayView(toolbar_float_, CEF_DOCKING_MODE_CUSTOM, true);
    if (toolbar_overlay_) toolbar_overlay_->SetVisible(false);
  }
  const CefRefPtr<CefPanel> home = place == core::ToolbarPlace::kAbove ? toolbar_ : toolbar_float_;
  home->AddChildView(nav_);
  home->GetLayout()->AsBoxLayout()->SetFlexForView(nav_, 1);
}

// static
void BrowserWindow::ToolbarRow(CefRefPtr<CefPanel> panel) {
  CefBoxLayoutSettings row;
  row.horizontal = true;
  row.inside_border_insets = {0, 8, 0, 8};
  row.cross_axis_alignment = CEF_AXIS_ALIGNMENT_CENTER;
  panel->SetToBoxLayout(row);
}

void BrowserWindow::FloatBarRows() {
  // The command bar's rows hang from the field, over the page. A new overlay each time they leave the sidebar or a Peek is
  // open: the newest is in front.
  if (CefRefPtr<CefView> holds = bar_->GetParentView(); holds && bar_ground_ && holds->IsSame(bar_ground_)) {
    bar_ground_->RemoveChildView(bar_);
  }
  if (bar_overlay_) bar_overlay_->Destroy();
  bar_edge_ = Framed(kBarEdge);
  bar_ground_ = Framed(kBarInside);
  bar_edge_->AddChildView(bar_ground_);
  bar_ground_->AddChildView(bar_);
  bar_overlay_ = window_->AddOverlayView(bar_edge_, CEF_DOCKING_MODE_CUSTOM, false);
  if (bar_overlay_) bar_overlay_->SetVisible(false);
}

void BrowserWindow::PaintToolbar() {
  if (toolbar_) toolbar_->SetBackgroundColor(SidebarColor());
  if (toolbar_float_) toolbar_float_->SetBackgroundColor(SidebarColor());
  // Never moved out of the sidebar, the row shows the sidebar's colour by itself.
  if (!bar_edge_) return;
  PaintOverlay(nav_, SidebarColor());
  bar_edge_->SetBackgroundColor(DividerColor());
  bar_ground_->SetBackgroundColor(SidebarColor());
  bar_->SetBackgroundColor(SidebarColor());
}

void BrowserWindow::ShowToolbarPlace() {
  if (toolbar_) toolbar_->SetVisible(toolbar_place_ == core::ToolbarPlace::kAbove && !full_screen_browser_);
  if (!toolbar_overlay_) return;
  const bool out = toolbar_place_ == core::ToolbarPlace::kFloats && toolbar_reveal_.shown() && !full_screen_browser_;
  if (out) {
    CefPoint at(0, 0);
    content_->ConvertPointToWindow(at);
    toolbar_overlay_->SetBounds(CefRect(at.x, at.y, content_->GetBounds().width, core::kToolbarHeight));
  }
  if (out == toolbar_overlay_->IsVisible()) return;
  if (out) PaintToolbar();
  toolbar_overlay_->SetVisible(out);
  if (out) WatchOverlayPaint("toolbar", toolbar_float_, SidebarColor());
  CHECK_TRACE("toolbar " << (out ? "shown" : "hidden"));
}

int BrowserWindow::ToolbarOverPage() const {
  if (full_screen_browser_) return 0;
  const bool there = toolbar_place_ == core::ToolbarPlace::kAbove ||
                     (toolbar_place_ == core::ToolbarPlace::kFloats && toolbar_reveal_.shown());
  return there ? core::kToolbarHeight : 0;
}

void BrowserWindow::PlaceBarRows() {
  if (!bar_overlay_ || !window_) return;
  const bool out = toolbar_place_ != core::ToolbarPlace::kSidebar && bar_->IsVisible();
  if (out && !bar_overlay_->IsVisible() && !peeks_.empty()) {
    FloatBarRows();
    PaintToolbar();
    if (!bar_rows_.empty()) SelectBarRow(bar_selected_);
  }
  if (out) {
    const CefRect field = address_->GetBoundsInScreen();
    const CefRect window = window_->GetClientAreaBoundsInScreen();
    const int height = bar_->GetPreferredSize().height + 2 * (kBarEdge + kBarInside);
    bar_overlay_->SetBounds(CefRect(field.x - window.x, field.y - window.y + field.height + kBarBelow, field.width, height));
  }
  if (out == bar_overlay_->IsVisible()) return;
  bar_overlay_->SetVisible(out);
  if (out) WatchOverlayPaint("command bar", bar_ground_, SidebarColor());
}

void BrowserWindow::BringOutAddress() {
  if (toolbar_place_ == core::ToolbarPlace::kSidebar) {
    PeekSidebar();
    return;
  }
  LeavePageFullScreen(true);
  BringOutToolbar();
}

void BrowserWindow::BringOutToolbar() {
  if (toolbar_place_ != core::ToolbarPlace::kFloats) return;
  toolbar_reveal_.BringOut();
  ShowToolbarPlace();
  PlaceFindBar();
}

void BrowserWindow::WatchToolbar(int serial) {
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, int watch) {
    if (watch != self->toolbar_watch_ || !self->window_ || self->window_closing_ || !self->toolbar_overlay_ ||
        self->toolbar_place_ != core::ToolbarPlace::kFloats) {
      return;
    }
    self->WatchToolbar(watch);
    if (self->full_screen_browser_) return;
    // The title bar above counts as the top, for a pointer thrown there.
    const CefRect inside = self->window_->GetClientAreaBoundsInScreen();
    const CefRect whole = self->window_->GetBoundsInScreen();
    CefPoint page(0, 0);
    self->content_->ConvertPointToWindow(page);
    const std::optional<CefPoint> at = PointerAt();
    const bool was = self->toolbar_reveal_.shown();
    // Typing in it, its list and its menus keep it out.
    const bool held = self->address_->HasFocus() || self->bar_->IsVisible() || self->app_menu_.view ||
                      (was && self->native_menu_open_);
    const int64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    const bool shown = self->toolbar_reveal_.Look(
        at && PointerIn(self->window_->GetWindowHandle()), at ? at->x - inside.x - page.x : 0, at ? at->y - inside.y - page.y : 0,
        self->content_->GetBounds().width, (std::max)(0, inside.y - whole.y) + page.y, core::kToolbarHeight, held, now);
    self->ShowToolbarPlace();
    if (shown != was) self->PlaceFindBar();
  }, CefRefPtr<BrowserWindow>(this), serial), core::BarReveal::kEvery);
}

bool BrowserWindow::OverToolbar(const CefPoint& at) {
  if (!window_ || window_closing_ || !nav_ || !address_ || !PointerIn(window_->GetWindowHandle()) || UnderOverlay(at)) return false;
  CefRefPtr<CefView> bar;
  if (toolbar_place_ == core::ToolbarPlace::kSidebar) {
    if (sidebar_->IsVisible()) bar = OverAddress(at) ? CefRefPtr<CefView>(address_) : CefRefPtr<CefView>(nav_);
  } else if (ToolbarOverPage()) {
    bar = toolbar_place_ == core::ToolbarPlace::kAbove ? toolbar_ : toolbar_float_;
  }
  if (!bar || !Holds(bar->GetBoundsInScreen(), at) || UnderOverlay(at)) return false;
  // While an address is typed the field keeps the engine's menu, and Back and Forward have their pages.
  if (bar_->IsVisible() && OverAddress(at)) return false;
  for (const CefRefPtr<CefView>& own : {CefRefPtr<CefView>(back_), CefRefPtr<CefView>(forward_)}) {
    if (Holds(own->GetBoundsInScreen(), at)) return false;
  }
  return true;
}

bool BrowserWindow::OverAddress(const CefPoint& at) {
  return address_ && address_->IsDrawn() && Holds(address_->GetBoundsInScreen(), at);
}

void BrowserWindow::EditAddress(cef_text_field_commands_t command) {
  // Not in use, the field shows a short address: with the keys it has the whole one, selected.
  if (!address_->HasFocus()) address_->RequestFocus();
  address_->ExecuteCommand(command);
  CHECK_TRACE("address field edited from its menu");
}

}  // namespace argo
