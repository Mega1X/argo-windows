// Peek in the window (the Mac's Settings ▸ Links): a link's page on a card over the tab it was clicked in. When one
// opens, and where its card goes, is ArgoCore's (Peek.swift, with the Mac's PeekTrigger and PeekLayout).
#include <algorithm>
#include <chrono>
#include <optional>
#include <utility>

#include "include/base/cef_callback.h"
#include "include/cef_task.h"
#include "include/views/cef_box_layout.h"
#include "include/wrapper/cef_closure_task.h"
#include "include/wrapper/cef_helpers.h"
#include "shell/agents.h"
#include "shell/browser_window.h"
#include "shell/row_paint.h"
#include "shell/clipboard.h"
#include "shell/overlay_paint.h"
#include "shell/pointer_press.h"
#include "shell/shortcuts.h"

#define CHECK_TRACE(msg)                               \
  do {                                                 \
    if (checking_) LOG(WARNING) << "check: " << msg;   \
  } while (false)

namespace argo {

namespace {

constexpr int kKeyEscape = 0x1B;
constexpr int kKeyControl = 0x11;
constexpr int kBarHeight = 36;  // a toolbar that floats

// The page behind shows at 28 % (PeekLayout.pageAlpha) through the window's colour.
cef_color_t VeilOf(cef_color_t color) {
  return CefColorSetARGB(184, CefColorGetR(color), CefColorGetG(color), CefColorGetB(color));
}

bool SameLink(std::string a, std::string b) {
  if (!a.empty() && a.back() == '/') a.pop_back();
  if (!b.empty() && b.back() == '/') b.pop_back();
  return !a.empty() && a == b;
}

}  // namespace

BrowserWindow::Peek* BrowserWindow::PeekOf(CefRefPtr<CefBrowser> browser) {
  if (!browser) return nullptr;
  for (Peek& peek : peeks_) {
    CefRefPtr<CefBrowser> page = peek.view ? peek.view->GetBrowser() : nullptr;
    if (page && page->IsSame(browser)) return &peek;
  }
  return nullptr;
}

BrowserWindow::Peek* BrowserWindow::PeekOver(int tab) {
  auto it = std::find_if(peeks_.begin(), peeks_.end(), [tab](const Peek& peek) { return peek.tab == tab; });
  return it == peeks_.end() ? nullptr : &*it;
}

BrowserWindow::Peek* BrowserWindow::ShownPeek() { return shown_ ? PeekOver(shown_) : nullptr; }

bool BrowserWindow::PeekTakesLink(CefRefPtr<CefBrowser> browser, const std::string& url, bool shift, bool new_tab) {
  if (!window_ || window_closing_) return false;
  const int click = (shift ? core::kPeekShift : 0) | (new_tab ? core::kPeekNewTab : 0);
  CefRefPtr<BrowserWindow> self(this);
  if (const Peek* peek = PeekOf(browser)) {
    if (core::PeekOpens(url, peek->url, click | core::kPeekInside)) {
      // It leaves the Peek for a tab; the Peek waits over its own.
      CefPostTask(TID_UI, base::BindOnce(&BrowserWindow::OpenTab, self, url));
      return true;
    }
    if (!shift) return false;
    // A Shift-click still loads in the Peek.
    CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<CefBrowser> page, std::string link) {
      page->GetMainFrame()->LoadURL(link);
    }, browser, url));
    return true;
  }
  const Tab* tab = FindTab(browser);
  if (!tab || full_screen_browser_) return false;
  // Only a link that was pressed: a sign-in button that goes to another site by script keeps the tab, so what it
  // comes back to is there.
  if (!shift && !SameLink(hovered_link_, url)) {
    if (tab->section != "today") CHECK_TRACE("peek: the link under the pointer is '" << hovered_link_.substr(0, 80) << "'");
    return false;
  }
  if (!core::PeekOpens(url, tab->url, click | (tab->section != "today" ? core::kPeekPinned : 0))) return false;
  // Outside the engine's call: the card's page starts under it.
  CefPostTask(TID_UI, base::BindOnce(&BrowserWindow::OpenPeek, self, tab->id, url));
  return true;
}

void BrowserWindow::OpenPeek(int tab_id, std::string url) {
  if (!window_ || window_closing_ || !content_ || !FindTab(tab_id)) return;
  ClosePreview();
  if (lens_) ClosePageLens(false);
  // One a tab: the last one, waiting, goes.
  ClosePeek(tab_id);
  Peek peek;
  peek.tab = tab_id;
  peek.url = url;
  peek.veil = MakeButton(std::string(), "Close Peek", false);
  TurnHighlightOff(peek.veil);
  peek.veil->SetFocusable(false);

  peek.card = CefPanel::CreatePanel(nullptr);
  CefBoxLayoutSettings column;
  column.horizontal = false;
  column.cross_axis_alignment = CEF_AXIS_ALIGNMENT_STRETCH;
  CefRefPtr<CefBoxLayout> layout = peek.card->SetToBoxLayout(column);
  CefRefPtr<CefPanel> bar = CefPanel::CreatePanel(nullptr);
  peek.bar = bar;
  CefBoxLayoutSettings row;
  row.horizontal = true;
  row.cross_axis_alignment = CEF_AXIS_ALIGNMENT_CENTER;
  row.between_child_spacing = 4;
  row.inside_border_insets = {2, 8, 2, 4};
  CefRefPtr<CefBoxLayout> bar_layout = bar->SetToBoxLayout(row);
  peek.heading = MakeButton(core::HostOf(url), "Peek", false);
  peek.heading->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_LEFT);
  TurnHighlightOff(peek.heading);
  peek.heading->SetFocusable(false);
  peek.expand = MakeButton("Open as Tab", "Open as Tab" + ShortcutHint("expandPeek"), false);
  peek.split = MakeButton("Split", "Add to Split View", false);
  peek.split->SetVisible(!own_space_);
  peek.close = MakeButton("\xC3\x97", "Close Peek (Esc)", true);
  bar->AddChildView(peek.heading);
  bar->AddChildView(peek.expand);
  bar->AddChildView(peek.split);
  bar->AddChildView(peek.close);
  bar_layout->SetFlexForView(peek.heading, 1);
  // Settings > Links: the bar floats over the page instead, out of sight until the pointer is at the top.
  const bool floats = core::SettingOn("autoHidePeekToolbar");
  if (!floats) peek.card->AddChildView(bar);

  CefBrowserSettings settings;
  peek.view = CefBrowserView::CreateBrowserView(this, FirstLoad(url), settings, nullptr, SpaceContext(), this);
  peeks_.push_back(peek);  // before its browser is made, which asks whose it is
  peek.veil_overlay = window_->AddOverlayView(peek.veil, CEF_DOCKING_MODE_CUSTOM, false);
  peek.overlay = window_->AddOverlayView(peek.card, CEF_DOCKING_MODE_CUSTOM, true);
  if (floats) {
    peek.bar_overlay = window_->AddOverlayView(bar, CEF_DOCKING_MODE_CUSTOM, false);
    if (peek.bar_overlay) peek.bar_overlay->SetVisible(false);
  }
  PaintPeek(peek);
  if (Peek* kept = PeekOver(tab_id)) {
    kept->bar_overlay = peek.bar_overlay;
    kept->veil_overlay = peek.veil_overlay;
    kept->overlay = peek.overlay;
  }
  peek.card->AddChildView(peek.view);
  layout->SetFlexForView(peek.view, 1);
  CHECK_TRACE("peek opens: " << url.substr(0, 80));
  PlacePeeks();
  if (floats) WatchPeekBar(tab_id);
  if (!floats) WatchOverlayPaint("peek toolbar", bar, SidebarColor());
  // The website check's page behind is white.
  const auto over_white = [veil = VeilOf(SidebarColor())](cef_color_t part) {
    return (part * CefColorGetA(veil) + 255 * (255 - CefColorGetA(veil))) / 255;
  };
  WatchOverlayPaint("peek veil", peek.veil, CefColorSetARGB(255, over_white(CefColorGetR(SidebarColor())),
                                                            over_white(CefColorGetG(SidebarColor())),
                                                            over_white(CefColorGetB(SidebarColor()))));
  if (!checking_) return;
  // Where its button is, for the website check, once the card is laid out.
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, int id) {
    const Peek* open = self->PeekOver(id);
    if (!open || !open->expand || !self->window_) return;
    const CefRect button = open->expand->GetBoundsInScreen();
    LOG(WARNING) << "check: peek expand is at " << button.x + button.width / 2 << " " << button.y + button.height / 2;
  }, CefRefPtr<BrowserWindow>(this), tab_id), 500);
}

void BrowserWindow::PlacePeeks() {
  if (!window_ || !content_) return;
  for (const Peek& peek : peeks_) {
    if (!peek.overlay || !peek.veil_overlay) continue;
    const bool shown = peek.tab == shown_;
    if (shown) {
      CefPoint origin(0, 0);
      content_->ConvertPointToWindow(origin);
      const CefRect area = content_->GetBounds();
      const core::PeekCard card = core::PeekCardIn(area.width, area.height);
      peek.veil_overlay->SetBounds(CefRect(origin.x, origin.y, area.width, area.height));
      peek.overlay->SetBounds(CefRect(origin.x + card.x, origin.y + card.y, card.width, card.height));
      peek.card->Layout();
      if (peek.bar_overlay) peek.bar_overlay->SetBounds(CefRect(origin.x + card.x, origin.y + card.y, card.width, kBarHeight));
    }
    if (peek.bar_overlay) peek.bar_overlay->SetVisible(shown && peek.reveal.shown());
    const bool was = peek.overlay->IsVisible();
    peek.veil_overlay->SetVisible(shown);
    peek.overlay->SetVisible(shown);
    if (shown && !was && peek.view) peek.view->RequestFocus();
  }
}

void BrowserWindow::PaintPeek(const Peek& peek) {
  PaintOverlay(peek.veil, VeilOf(SidebarColor()));
  PaintOverlay(peek.card, SidebarColor());
  PaintOverlay(peek.bar, SidebarColor());
  for (const CefRefPtr<CefLabelButton>& button : {peek.heading, peek.expand, peek.split, peek.close}) {
    if (button) button->SetEnabledTextColors(Ink());
  }
}

void BrowserWindow::WatchPeekBar(int tab_id) {
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, int id) {
    Peek* peek = self->PeekOver(id);
    if (!self->window_ || self->window_closing_ || !peek || !peek->bar_overlay || !peek->overlay) return;
    self->WatchPeekBar(id);
    if (id != self->shown_) return;
    const CefRect card = peek->overlay->GetBounds();
    const CefRect window = self->window_->GetClientAreaBoundsInScreen();
    const std::optional<CefPoint> at = PointerAt();
    const bool was = peek->reveal.shown();
    const int64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    // The gap above the card counts as its top.
    const bool shown = peek->reveal.Look(at && PointerIn(self->window_->GetWindowHandle()), at ? at->x - window.x - card.x : 0,
                                         at ? at->y - window.y - card.y : 0, card.width, card.y, kBarHeight, false, now);
    if (shown == was) return;
    peek->bar_overlay->SetVisible(shown);
    if (shown) WatchOverlayPaint("peek toolbar", peek->bar, self->SidebarColor());
    if (self->checking_) LOG(WARNING) << "check: peek toolbar " << (shown ? "shown" : "hidden");
  }, CefRefPtr<BrowserWindow>(this), tab_id), core::BarReveal::kEvery);
}

void BrowserWindow::RefreshPeek(const Peek& peek) {
  const std::string host = core::HostOf(peek.url);
  if (peek.heading) peek.heading->SetText(peek.title.empty() ? host : peek.title + "  \xC2\xB7  " + host);
}

bool BrowserWindow::PeekPressed(CefRefPtr<CefButton> button) {
  for (const Peek& peek : peeks_) {
    void (BrowserWindow::*run)(int) = nullptr;
    if (button->IsSame(peek.veil) || button->IsSame(peek.close)) run = &BrowserWindow::ClosePeek;
    if (button->IsSame(peek.expand)) {
      // Ctrl held, with Settings > Links' switch on: the page goes in the tab it was opened from.
      run = KeyHeld(kKeyControl) && core::SettingOn("peekExpandInSourceTab") ? &BrowserWindow::LoadPeekInTab : &BrowserWindow::ExpandPeek;
    }
    if (button->IsSame(peek.split)) run = &BrowserWindow::SplitPeek;
    if (button->IsSame(peek.heading)) return true;
    if (!run) continue;
    // Once this press is done: the button goes with its card.
    CefPostTask(TID_UI, base::BindOnce(run, CefRefPtr<BrowserWindow>(this), peek.tab));
    return true;
  }
  return false;
}

void BrowserWindow::ClosePeek(int tab_id) {
  Peek* found = PeekOver(tab_id);
  if (!found) return;
  const Peek peek = *found;
  peeks_.erase(peeks_.begin() + (found - peeks_.data()));
  CefRefPtr<CefBrowser> page = peek.view ? peek.view->GetBrowser() : nullptr;
  if (peek.view) peek.card->RemoveChildView(peek.view);
  if (peek.veil_overlay) peek.veil_overlay->Destroy();
  if (peek.bar_overlay) peek.bar_overlay->Destroy();
  if (peek.overlay) peek.overlay->Destroy();
  if (page) {
    // As a page of a space left: held until it has closed (LetClosedPageGo).
    retiring_.emplace_back(page->GetIdentifier(), peek.view);
    page->GetHost()->CloseBrowser(true);
  }
  CHECK_TRACE("peek closed: " << peek.url.substr(0, 80));
  if (const Tab* tab = ShownTab(); tab && tab->id == tab_id && tab->view) tab->view->RequestFocus();
}

void BrowserWindow::ExpandPeek(int tab_id) {
  Peek* found = PeekOver(tab_id);
  if (!found || !found->view) return;
  const Peek peek = *found;
  peeks_.erase(peeks_.begin() + (found - peeks_.data()));
  // The page itself moves from the card to the window, with what was typed and how far it was read.
  peek.card->RemoveChildView(peek.view);
  if (peek.veil_overlay) peek.veil_overlay->Destroy();
  if (peek.bar_overlay) peek.bar_overlay->Destroy();
  if (peek.overlay) peek.overlay->Destroy();
  const int id = AddTab(peek.view);
  Tab* tab = FindTab(id);
  tab->url = peek.url;
  tab->title = peek.title;
  if (CefRefPtr<CefBrowser> page = peek.view->GetBrowser()) {
    tab->browser_id = page->GetIdentifier();
    tab->loading = page->IsLoading();
    tab->can_go_back = page->CanGoBack();
    tab->can_go_forward = page->CanGoForward();
  }
  ShowTab(id);
  SaveTabs();
  CHECK_TRACE("peek is a tab now: " << peek.url.substr(0, 80));
}

void BrowserWindow::LoadPeekInTab(int tab_id) {
  const Peek* peek = PeekOver(tab_id);
  if (!peek) return;
  const std::string url = peek->url;
  ClosePeek(tab_id);
  if (shown_ != tab_id) return;
  OpenInShownTab(url);
  CHECK_TRACE("peek went in its tab: " << url.substr(0, 80));
}

void BrowserWindow::SplitPeek(int tab_id) {
  const Peek* peek = PeekOver(tab_id);
  if (!peek) return;
  const std::string url = peek->url;
  ClosePeek(tab_id);
  if (shown_ == tab_id) AddSplitView(url);
}

bool BrowserWindow::OnKeyEvent(CefRefPtr<CefBrowser> browser, const CefKeyEvent& event, CefEventHandle os_event) {
  // What a page left of an agent's key goes no further: Ctrl+W would close the tab.
  if (IsAgentKey(os_event)) return true;
  // The page saw it first and left it alone, so an Esc that closes the page's own menu keeps the Peek.
  if (event.type != KEYEVENT_RAWKEYDOWN) return false;
  if (event.windows_key_code != kKeyEscape) return window_ && PageShortcut(browser, event, true);
  const Peek* peek = PeekOf(browser);
  if (!peek) return false;
  CefPostTask(TID_UI, base::BindOnce(&BrowserWindow::ClosePeek, CefRefPtr<BrowserWindow>(this), peek->tab));
  return true;
}

}  // namespace argo
