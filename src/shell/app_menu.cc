// Argo's menu, under the Menu button at the sidebar's top and on Alt+F: a card over the window, since Windows' own menus
// can't hold zoom's buttons or icons. What it holds is src/core/app_menu.cc's; every row runs the bar's command of its name.
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <string>
#include <utility>

#include "core/app_menu.h"
#include "core/argocore.h"
#include "core/start_page.h"
#include "include/base/cef_callback.h"
#include "include/base/cef_logging.h"
#include "include/cef_parser.h"
#include "include/cef_task.h"
#include "include/views/cef_display.h"
#include "include/wrapper/cef_closure_task.h"
#include "shell/browser_window.h"
#include "shell/changing_card.h"
#include "shell/pointer_press.h"
#include "shell/shortcuts.h"
#include "shell/site_icons.h"
#include "shell/tab_icon.h"
#include "shell/updates.h"

#define CHECK_TRACE(msg)                             \
  do {                                               \
    if (checking_) LOG(WARNING) << "check: " << msg; \
  } while (false)

namespace argo {
namespace {

constexpr int kBelowButton = 4, kInsideWindow = 8;
constexpr int kLowest = 160;         // the menu's least height, in a window that has no more
constexpr int64_t kLook = 100;       // how often the open menu looks whether its window is still in front
constexpr int64_t kKeysLook = 150;   // when it is asked whether it has the keys
constexpr int kKeysTries = 3;
constexpr size_t kMostIcons = 100;   // of saved tabs: the page's address has a limit
constexpr std::chrono::milliseconds kSamePress{1000};
const std::string kShow = "show:";

bool Holds(const CefRect& rect, const CefPoint& at) {
  return at.x >= rect.x && at.x < rect.x + rect.width && at.y >= rect.y && at.y < rect.y + rect.height;
}

}  // namespace

std::string BrowserWindow::AppMenuPageState() {
  const Tab* tab = ShownTab();
  core::AppMenuState state;
  state.page = tab && !tab->url.empty() && !core::IsBuiltInPage(tab->url);
  state.incognito = incognito_;
  state.own_space = own_space_;
  state.spaces = spaces_.size();
  state.full_screen = window_->IsFullscreen();
  state.toolbar = toolbar_on_;
  state.toolbar_hides = toolbar_hides_;
  state.update = CurrentUpdate().ready;
  if (tab) state.section = tab->section;
  if (!own_space_) {
    for (const Tab& saved : tabs_) {
      if (saved.section == "today") continue;
      state.saved.push_back({saved.id, core::TabLabel(saved.name.empty() ? saved.title : saved.name, saved.url),
                             saved.section == "favorite"});
    }
  }
  app_menu_.rows = core::AppMenu(state);

  CefRefPtr<CefListValue> rows = CefListValue::Create();
  size_t icons = 0;
  for (const core::AppMenuRow& row : app_menu_.rows) {
    CefRefPtr<CefDictionaryValue> shown = CefDictionaryValue::Create();
    shown->SetString("id", row.id);
    shown->SetString("title", row.title);
    shown->SetBool("enabled", row.enabled);
    shown->SetString("glyph", row.glyph);
    // Its keys as they are now, changed ones too; the first when it has several.
    std::string keys;
    for (const std::string& cap : ShortcutCaps(row.keys.empty() ? row.id : row.keys)) keys += (keys.empty() ? "" : "+") + cap;
    shown->SetString("keys", keys);
    if (row.id.rfind(kShow, 0) == 0 && icons < kMostIcons) {
      if (const Tab* saved = FindTab(std::atoi(row.id.c_str() + kShow.size()))) {
        CefRefPtr<CefImage> icon = KeptTabIcon(saved->own_icon);
        if (!icon) icon = saved->icon ? saved->icon : KeptSiteIcon(core::SiteIconFile(saved->url));
        shown->SetString("icon", IconData(icon));
        ++icons;
      }
    }
    rows->SetDictionary(rows->GetSize(), shown);
  }
  CefRefPtr<CefBrowser> browser = ShownBrowser();
  CefRefPtr<CefDictionaryValue> all = CefDictionaryValue::Create();
  all->SetBool("dark", dark_look_);
  all->SetBool("fullScreen", state.full_screen);
  all->SetString("zoom", core::ZoomPercent(browser ? browser->GetHost()->GetZoomLevel() : 0));
  all->SetList("rows", rows);
  CefRefPtr<CefValue> value = CefValue::Create();
  value->SetDictionary(all);
  return CefWriteJSON(value, JSON_WRITER_DEFAULT).ToString();
}

void BrowserWindow::ShowAppMenu() {
  if (!window_ || window_closing_) return;
  if (app_menu_.view) {
    CloseAppMenu(true);
    return;
  }
  // The press that closed it was on its own button: it stays closed.
  if (std::chrono::steady_clock::now() - std::exchange(app_menu_.button_pressed, {}) < kSamePress) return;
  CloseFolderPreview(false);
  const std::string state = AppMenuPageState();
  const std::string token = NewSettingsToken();
  const int serial = ++app_menu_.serial;
  CefRefPtr<ChangingCard> client(new ChangingCard(
      token,
      [self = CefRefPtr<BrowserWindow>(this), serial](const std::string& key, const std::string& value) {
        if (self->app_menu_.serial == serial && self->app_menu_.view) self->AppMenuChanged(key, value);
      },
      [self = CefRefPtr<BrowserWindow>(this), serial] { self->GiveAppMenuKeys(serial, 0); }));
  CefBrowserSettings settings;
  settings.background_color = dark_look_ ? CefColorSetARGB(255, 0x1C, 0x25, 0x41) : CefColorSetARGB(255, 255, 255, 255);
  app_menu_.view =
      CefBrowserView::CreateBrowserView(client, core::AppMenuPageUrl(state, token), settings, nullptr, nullptr, client);
  app_menu_.overlay = window_->AddOverlayView(app_menu_.view, CEF_DOCKING_MODE_CUSTOM, true);
  if (!app_menu_.overlay) {
    app_menu_.view = nullptr;
    return;
  }
  // Under its button, inside the window and the screen. With the sidebar hidden a button in it is too: the window's corner on
  // the sidebar's side.
  const CefRect window = window_->GetClientAreaBoundsInScreen();
  const bool right = core::SidebarOnRight();
  CefRect at(right ? window.x + window.width - kInsideWindow : window.x + kInsideWindow, window.y, 0, kInsideWindow - kBelowButton);
  BringOutToolbar();
  if (menu_ && (ToolbarOverPage() || (toolbar_place_ == core::ToolbarPlace::kSidebar && sidebar_ && sidebar_->IsVisible()))) {
    at = menu_->GetBoundsInScreen();
  }
  int bottom = window.y + window.height;
  if (CefRefPtr<CefDisplay> display = window_->GetDisplay()) {
    const CefRect screen = display->GetWorkArea();
    bottom = (std::min)(bottom, screen.y + screen.height);
  }
  const int y = at.y - window.y + at.height + kBelowButton;
  app_menu_.room = (std::max)(kLowest, bottom - window.y - y - kInsideWindow);
  const int height = (std::min)(core::AppMenuHeight(app_menu_.rows), app_menu_.room);
  int x = right ? at.x + at.width - core::kAppMenuWidth - window.x : at.x - window.x;
  x = (std::max)(kInsideWindow, (std::min)(x, window.width - core::kAppMenuWidth - kInsideWindow));
  app_menu_.overlay->SetBounds(CefRect(x, y, core::kAppMenuWidth, height));
  app_menu_.overlay->SetVisible(true);
  app_menu_.view->RequestFocus();
  app_menu_.window = window;
  CHECK_TRACE("argo menu, " << app_menu_.rows.size() << " rows, " << height << " of " << core::AppMenuHeight(app_menu_.rows)
                            << " high");
  WatchAppMenu(serial);
}

void BrowserWindow::GiveAppMenuKeys(int serial, int tries) {
  if (serial != app_menu_.serial || !app_menu_.view || !window_ || window_closing_) return;
  // As for a folder's preview: the view can hold the focus from before its page was laid out, with the keys going nowhere.
  if (tries > 0) {
    app_menu_.overlay->SetVisible(false);
    app_menu_.overlay->SetVisible(true);
  }
  if (const Tab* tab = ShownTab(); tab && tab->view) tab->view->RequestFocus();
  app_menu_.view->RequestFocus();
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, int menu_serial, int tried) {
    if (menu_serial != self->app_menu_.serial || !self->app_menu_.view) return;
    self->app_menu_.tries = tried;
    if (CefRefPtr<CefBrowser> page = self->app_menu_.view->GetBrowser()) {
      page->GetMainFrame()->ExecuteJavaScript("send('keys',document.hasFocus()?1:0)", std::string(), 0);
    }
  }, CefRefPtr<BrowserWindow>(this), serial, tries), kKeysLook);
}

void BrowserWindow::WatchAppMenu(int serial) {
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, int menu_serial) {
    if (menu_serial != self->app_menu_.serial || !self->app_menu_.view || !self->window_ || self->window_closing_) return;
    // Another window in front, or this one another size: it goes, as Windows' menus do.
    const CefRect now = self->window_->GetClientAreaBoundsInScreen();
    if (!InFront(self->window_->GetWindowHandle()) || now.width != self->app_menu_.window.width ||
        now.height != self->app_menu_.window.height) {
      self->CloseAppMenu(false);
      return;
    }
    self->WatchAppMenu(menu_serial);
  }, CefRefPtr<BrowserWindow>(this), serial), kLook);
}

void BrowserWindow::CloseAppMenu(bool refocus) {
  if (!app_menu_.view) return;
  const CefRefPtr<CefBrowserView> view = std::exchange(app_menu_.view, nullptr);
  if (app_menu_.overlay) app_menu_.overlay->Destroy();
  app_menu_.overlay = nullptr;
  app_menu_.rows.clear();
  ++app_menu_.serial;
  if (CefRefPtr<CefBrowser> browser = view->GetBrowser()) browser->GetHost()->CloseBrowser(true);
  CHECK_TRACE("argo menu closed");
  if (!refocus) return;
  if (const Tab* tab = ShownTab(); tab && tab->view) tab->view->RequestFocus();
}

void BrowserWindow::PressBesideAppMenu(const CefPoint& at) {
  if (!app_menu_.overlay || !window_ || !PointerIn(window_->GetWindowHandle())) return;
  CefRect card = app_menu_.overlay->GetBounds();
  const CefRect window = window_->GetClientAreaBoundsInScreen();
  card.x += window.x;
  card.y += window.y;
  if (Holds(card, at)) return;
  if (menu_ && menu_->IsDrawn() && Holds(menu_->GetBoundsInScreen(), at)) app_menu_.button_pressed = std::chrono::steady_clock::now();
  // The page has the keys again before the press gives them to what is under it; the menu goes once it has.
  if (const Tab* tab = ShownTab(); tab && tab->view) tab->view->RequestFocus();
  CefPostTask(TID_UI, base::BindOnce(&BrowserWindow::CloseAppMenu, CefRefPtr<BrowserWindow>(this), false));
}

void BrowserWindow::AppMenuChanged(const std::string& key, const std::string& value) {
  if (key == "keys") {
    CHECK_TRACE("argo menu " << (value == "1" ? "has" : "lacks") << " the keys, try " << app_menu_.tries);
    if (value != "1" && app_menu_.tries + 1 < kKeysTries) GiveAppMenuKeys(app_menu_.serial, app_menu_.tries + 1);
  } else if (key == "close") {
    CloseAppMenu(true);
  } else if (key == "open") {
    // A submenu opens in the menu's place: the card is as high as what it now holds.
    const int wanted = core::AppMenuHeight(app_menu_.rows, std::atoi(value.c_str()));
    CefRect card = app_menu_.overlay->GetBounds();
    card.height = (std::min)(wanted, app_menu_.room);
    app_menu_.overlay->SetBounds(card);
    CHECK_TRACE("argo menu card " << app_menu_.overlay->GetBounds().height << " of " << wanted << " high");
  } else if (key == "zoom" && value != "full") {
    // The menu stays, for the next step.
    Zoom(value == "in" ? core::ZoomStep::kIn : value == "out" ? core::ZoomStep::kOut : core::ZoomStep::kReset);
  } else if (key == "zoom" || key == "run") {
    const size_t at = static_cast<size_t>(std::atoi(value.c_str()));
    if (key == "run" && at >= app_menu_.rows.size()) return;
    const std::string id = key == "zoom" ? "toggleFullScreen" : app_menu_.rows[at].id;
    CloseAppMenu(true);
    if (id.rfind(kShow, 0) == 0) {
      CHECK_TRACE("argo menu shows a saved tab");
      ShowTab(std::atoi(id.c_str() + kShow.size()));
      return;
    }
    // Once the menu has gone: a row may close the window it opened over.
    CefPostTask(TID_UI, base::BindOnce(&BrowserWindow::RunCommand, CefRefPtr<BrowserWindow>(this), id));
  }
}

void BrowserWindow::ShowAppMenuZoom(const std::string& percent) {
  if (!app_menu_.view) return;
  if (CefRefPtr<CefBrowser> page = app_menu_.view->GetBrowser()) {
    page->GetMainFrame()->ExecuteJavaScript("argoZoom('" + percent + "')", std::string(), 0);
  }
}

}  // namespace argo
