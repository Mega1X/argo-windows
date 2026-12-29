#include "shell/little_window.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <optional>
#include <utility>

#include "core/argocore.h"
#include "core/little.h"
#include "include/cef_task.h"
#include "include/base/cef_callback.h"
#include "include/views/cef_box_layout.h"
#include "include/views/cef_display.h"
#include "include/wrapper/cef_closure_task.h"
#include "include/wrapper/cef_helpers.h"
#include "shell/app.h"
#include "shell/app_icon.h"
#include "shell/browser_window.h"
#include "shell/devtools.h"
#include "shell/overlay_paint.h"
#include "shell/page_menu.h"
#include "shell/pointer_press.h"
#include "shell/row_paint.h"
#include "shell/sheet_color.h"
#include "shell/window_fit.h"

namespace argo {
namespace {

constexpr int kKeyReturn = 0x0D;
constexpr int kKeyEscape = 0x1B;
constexpr cef_color_t kBar = 0xFFF3F4F6;     // a light strip over the page
constexpr cef_color_t kInk = 0xFF111827;     // Ink
constexpr cef_color_t kAegean = 0xFF1F4E79;  // Aegean, the button's words

std::vector<LittleWindow*>& OpenLittle() {
  static std::vector<LittleWindow*> windows;
  return windows;
}

// The space's name, for "Open in <space>".
std::string SpaceName(const std::string& id) {
  for (const core::SpaceInfo& space : core::LoadSpaces()) {
    if (space.id == id) return space.title;
  }
  return std::string();
}

// The space's profile, so the page keeps that space's sign-ins.
std::string ProfileOf(const std::string& id) {
  for (const core::SpaceInfo& space : core::LoadSpaces()) {
    if (space.id == id) return space.profile;
  }
  return std::string();
}

constexpr int kFirstProfile = 1000;  // the menus' command ids: spaces from 1, profiles from here

}  // namespace

#define LITTLE_TRACE(msg) \
  do {                    \
    if (checking_) LOG(WARNING) << "check: little window " << msg; \
  } while (false)

// static
void LittleWindow::Open(const std::string& url, const std::string& space, bool checking) {
  CEF_REQUIRE_UI_THREAD();
  CefWindow::CreateTopLevelWindow(new LittleWindow(url, space, checking));
}

// static
void LittleWindow::OpenLink(const std::string& url, const std::string& last_used, bool checking) {
  Open(url, core::LittleSpaceFor(url, last_used), checking);
}

// static
void LittleWindow::CloseAll() {
  const std::vector<LittleWindow*> windows = OpenLittle();
  for (LittleWindow* window : windows) {
    if (window->window_) window->window_->Close();
  }
}

void LittleWindow::OnWindowActivationChanged(CefRefPtr<CefWindow> window, bool active) {
  in_front_ = active;
  last_used_ = std::chrono::steady_clock::now();
}

void LittleWindow::WatchIdle() {
  // A check says how long it has been unused, in seconds.
  const char* pretend = checking_ ? std::getenv("ARGO_TEST_LITTLE_IDLE") : nullptr;
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<LittleWindow> self, double more) {
    if (!self->window_ || self->closing_) return;
    const double idle = std::chrono::duration<double>(std::chrono::steady_clock::now() - self->last_used_).count() + more;
    if ((more > 0 || !self->in_front_) && core::LittleWindowExpired(idle)) {
      if (self->checking_) LOG(WARNING) << "check: little window closes, unused";
      self->window_->Close();
      return;
    }
    self->WatchIdle();
  }, CefRefPtr<LittleWindow>(this), pretend ? std::atof(pretend) : 0.0), pretend ? 3000 : 60000);
}

// static
size_t LittleWindow::Count() { return OpenLittle().size(); }

LittleWindow::LittleWindow(const std::string& url, const std::string& space, bool checking)
    : url_(url), space_(space), checking_(checking), profile_(ProfileOf(space)), opened_url_(url),
      request_filter_(new RequestFilter(checking)) {}

void LittleWindow::OnWindowCreated(CefRefPtr<CefWindow> window) {
  SetArgoIcon(window);
  window_ = window;
  OpenLittle().push_back(this);
  WatchIdle();
  PageAsks::Host host;
  host.window = [this] { return window_; };
  host.known = [this](CefRefPtr<CefBrowser> browser) { return Browser() && Browser()->IsSame(browser); };
  host.shown = host.known;
  host.pages = [this] { return std::vector<CefRefPtr<CefBrowser>>{Browser()}; };
  host.before = [this] {
    if (CefRefPtr<CefBrowser> browser = Browser(); browser && browser->GetHost()->IsFullscreen()) {
      browser->GetHost()->ExitFullscreen(true);
    }
  };
  host.notice = [](const std::string& text) { BrowserWindow::NoticeInFront(text); };
  asks_ = new PageAsks(std::move(host), checking_);
  request_filter_->set_asks(asks_);
  asks_->WatchPages();
  request_filter_->set_link_clicked([this](CefRefPtr<CefBrowser> browser, const std::string& url, int disposition, bool gesture) {
    // No tabs here: a link for one goes to the space, a window's to a Little Window of its own.
    const std::string where = core::LinkClick(disposition, gesture, false);
    if (where == "page") return false;
    if (where == "save") {
      browser->GetHost()->StartDownload(url);
    } else if (where == "little" || where == "behind") {
      Open(url, space_, checking_);
    } else if (where == "front") {
      BrowserWindow::OpenInSpace(url, space_, checking_);
    }
    return true;
  });
  window->SetTitle("Little Window");

  CefBoxLayoutSettings column;
  column.horizontal = false;
  layout_ = window->SetToBoxLayout(column);

  // The bar: its page's address, and "Open in <space>".
  bar_ = CefPanel::CreatePanel(this);
  CefBoxLayoutSettings row;
  row.horizontal = true;
  row.inside_border_insets = {8, 12, 8, 8};
  row.between_child_spacing = 10;
  row.cross_axis_alignment = CEF_AXIS_ALIGNMENT_CENTER;
  CefRefPtr<CefBoxLayout> bar_layout = bar_->SetToBoxLayout(row);
  address_ = CefTextfield::CreateTextfield(this);
  address_->SetAccessibleName("Address");
  address_->SetPlaceholderText("Search or enter address");
  bar_->AddChildView(address_);
  bar_layout->SetFlexForView(address_, 1);
  if (const std::vector<core::ProfileInfo> profiles = core::LoadProfiles(); profiles.size() > 1) {
    std::string name = profiles.front().name;
    for (const core::ProfileInfo& profile : profiles) {
      if (profile.folder == profile_) name = profile.name;
    }
    profile_button_ = CefMenuButton::CreateMenuButton(this, name);
    profile_button_->SetAccessibleName("Profile: " + name);
    profile_button_->SetTooltipText("Open this page in another profile");
    TurnHighlightOn(profile_button_);
    profile_button_->SetEnabledTextColors(kInk);
    bar_->AddChildView(profile_button_);
    LITTLE_TRACE("opens in profile " << name << " for '" << SpaceName(space_) << "'");
  }
  open_in_ = CefLabelButton::CreateLabelButton(this, core::OpenInLabel(SpaceName(space_)));
  open_in_->SetAccessibleName(open_in_->GetText());
  open_in_->SetTooltipText(open_in_->GetText().ToString() + " (Ctrl+O)");
  TurnHighlightOn(open_in_);
  open_in_->SetEnabledTextColors(kAegean);
  bar_->AddChildView(open_in_);
  open_in_menu_ = CefMenuButton::CreateMenuButton(this, "\xE2\x8C\x84");  // ⌄
  open_in_menu_->SetAccessibleName("Open in another space");
  open_in_menu_->SetTooltipText("Open in another space (Ctrl+Shift+O)");
  TurnHighlightOn(open_in_menu_);
  open_in_menu_->SetEnabledTextColors(kAegean);
  bar_->AddChildView(open_in_menu_);
  window->AddChildView(bar_);
  PaintBar();

  const std::string first = url_.empty() ? std::string("about:blank") : url_;
  CefBrowserSettings settings;
  page_ = CefBrowserView::CreateBrowserView(this, first, settings, nullptr, ProfileContext(profile_), this);
  window->AddChildView(page_);
  layout_->SetFlexForView(page_, 1);

  // The size it was left at (1400 by 900 the first time) where it fits, centred on the screen Argo is on.
  const CefRect area = ScreenInFront();
  const std::optional<std::pair<int, int>> kept = core::LoadLittleSize();
  const core::LittleFrame frame =
      kept ? core::LittleFrameIn(area.x, area.y, area.width, area.height, kept->first, kept->second)
           : core::LittleFrameIn(area.x, area.y, area.width, area.height);
  window->SetBounds(CefRect(frame.x, frame.y, frame.width, frame.height));
  opened_width_ = frame.width;
  opened_height_ = frame.height;
  window->Show();
  if (url_.empty()) {
    address_->RequestFocus();
  } else {
    page_->RequestFocus();
    ShowAddress();
  }
  if (!url_.empty()) FloatBar();
  LITTLE_TRACE("opened " << frame.width << "x" << frame.height << " for " << (url_.empty() ? "a blank page" : url_)
                         << ", open in '" << SpaceName(space_) << "'");
}

bool LittleWindow::DarkField() {
  const cef_color_t field = window_->GetThemeColor(CEF_ColorTextfieldBackground);
  return CefColorGetR(field) + CefColorGetG(field) + CefColorGetB(field) < 3 * 128;
}

cef_color_t LittleWindow::BarColor() {
  // Every window's text fields share the colours of the browser window's space: under a dark one the bar goes along, or a
  // black field would lie in a light strip.
  return window_ && DarkField() ? window_->GetThemeColor(CEF_ColorPrimaryBackground) : kBar;
}

void LittleWindow::PaintBar() {
  if (!window_ || !bar_) return;
  const bool dark = DarkField();
  const cef_color_t ink = dark ? window_->GetThemeColor(CEF_ColorTextfieldForeground) : kInk;
  if (open_in_) open_in_->SetEnabledTextColors(dark ? ink : kAegean);
  if (open_in_menu_) open_in_menu_->SetEnabledTextColors(dark ? ink : kAegean);
  if (profile_button_) profile_button_->SetEnabledTextColors(ink);
  PaintOverlay(bar_, BarColor());
  PaintTitleBar(window_, BarColor(), ink, dark);
  LITTLE_TRACE("bar is " << (dark ? "dark" : "light"));
}

void LittleWindow::OnThemeChanged(CefRefPtr<CefView> view) {
  // The window itself is its page's.
  if (view->AsButton() || (bar_ && view->IsSame(bar_))) KeepSheetColor(view, BarColor());
  // The space went dark or light, and the field with it.
  if (address_ && view->IsSame(address_)) CefPostTask(TID_UI, base::BindOnce(&LittleWindow::PaintBar, CefRefPtr<LittleWindow>(this)));
}

void LittleWindow::OnWindowDestroyed(CefRefPtr<CefWindow> window) {
  std::erase(OpenLittle(), this);
  LOG(WARNING) << "blocker: " << request_filter_->Summary();
  asks_->Close();
  request_filter_->set_link_clicked(nullptr);
  full_screen_hint_.Forget();
  if (bar_overlay_) bar_overlay_->Destroy();
  bar_overlay_ = nullptr;
  retiring_.clear();
  layout_ = nullptr;
  profile_button_ = nullptr;
  open_in_menu_ = nullptr;
  window_ = nullptr;
  bar_ = nullptr;
  address_ = nullptr;
  open_in_ = nullptr;
  page_ = nullptr;
  // Argo ends with its last window, a Little Window too.
  if (OpenLittle().empty() && !BrowserWindow::AnyOpen()) CefQuitMessageLoop();
}

bool LittleWindow::CanClose(CefRefPtr<CefWindow> window) {
  // The page gets its chance to ask "leave this page?" (not once it moved); the
  // window closes once it has gone.
  if (!closing_ && !window->IsMaximized() && !window->IsMinimized() && !window->IsFullscreen()) {
    // The size it was left at, for the next one (the Mac keeps it the same way).
    const CefRect bounds = window->GetBounds();
    if (bounds.width != opened_width_ || bounds.height != opened_height_) {
      const bool saved = core::SaveLittleSize(bounds.width, bounds.height);
      LITTLE_TRACE("size " << bounds.width << "x" << bounds.height << (saved ? " kept" : " not kept"));
    }
  }
  closing_ = true;
  CefRefPtr<CefBrowser> browser = Browser();
  if (!browser) return true;
  // Once it has moved it goes unasked, and brings its own call here: that one must be let through, or the window
  // stays, out of sight, and Argo never ends.
  if (moved_ && !std::exchange(sent_off_, true)) browser->GetHost()->CloseBrowser(true);
  return browser->GetHost()->TryCloseBrowser();
}

CefSize LittleWindow::GetMinimumSize(CefRefPtr<CefView> view) {
  if (window_ && view->IsSame(window_)) return CefSize(core::kLittleMinWidth, core::kLittleMinHeight);
  return CefSize();
}

CefSize LittleWindow::GetPreferredSize(CefRefPtr<CefView> view) {
  if (bar_ && view->IsSame(bar_)) return CefSize(core::kLittleMinWidth, core::kLittleBarHeight);
  if (view->AsBrowserView()) return CefSize(1, 1);
  return CefSize();
}

void LittleWindow::OnButtonStateChanged(CefRefPtr<CefButton> button) { LetHighlightGo(button, "", 0); }

void LittleWindow::OnButtonPressed(CefRefPtr<CefButton> button) {
  if (open_in_ && button->IsSame(open_in_)) OpenInSpace();
}

void LittleWindow::OnMenuButtonPressed(CefRefPtr<CefMenuButton> menu_button, const CefPoint& screen_point,
                                       CefRefPtr<CefMenuButtonPressedLock> button_pressed_lock) {
  if (moved_) return;
  menu_open_ = true;
  if (profile_button_ && menu_button->IsSame(profile_button_)) {
    CefRefPtr<CefMenuModel> profiles = CefMenuModel::CreateMenuModel(this);
    menu_profiles_ = core::LoadProfiles();
    for (size_t i = 0; i < menu_profiles_.size(); ++i) {
      const int command = kFirstProfile + static_cast<int>(i);
      profiles->AddCheckItem(command, menu_profiles_[i].name);
      profiles->SetChecked(command, menu_profiles_[i].folder == profile_);
    }
    menu_button->ShowMenu(profiles, screen_point, CEF_MENU_ANCHOR_TOPRIGHT);
    return;
  }
  std::vector<core::OpenInSpaceName> names;
  for (const core::SpaceInfo& space : core::LoadSpaces()) names.push_back({space.id, space.emoji, space.title});
  const std::vector<core::OpenInRow> rows = core::OpenInMenu(names, space_);
  CefRefPtr<CefMenuModel> model = CefMenuModel::CreateMenuModel(this);
  menu_spaces_.clear();
  std::string listed;
  for (const core::OpenInRow& row : rows) {
    const int command = static_cast<int>(menu_spaces_.size()) + 1;
    menu_spaces_.push_back(row.space);
    model->AddCheckItem(command, row.label);
    model->SetChecked(command, row.ticked);
    listed += (listed.empty() ? "" : ", ") + row.label + (row.ticked ? " (ticked)" : "");
  }
  LITTLE_TRACE("open in menu: " << listed);
  menu_button->ShowMenu(model, screen_point, CEF_MENU_ANCHOR_TOPRIGHT);
}

void LittleWindow::MenuClosed(CefRefPtr<CefMenuModel> menu_model) {
  menu_open_ = false;
  LITTLE_TRACE("open in menu closed");
}

void LittleWindow::ExecuteCommand(CefRefPtr<CefMenuModel> menu_model, int command_id, cef_event_flags_t event_flags) {
  if (command_id >= kFirstProfile) {
    const size_t at = static_cast<size_t>(command_id - kFirstProfile);
    if (at >= menu_profiles_.size() || menu_profiles_[at].folder == profile_) return;
    // Once the menu is done with.
    CefPostTask(TID_UI, base::BindOnce(&LittleWindow::ChangeProfile, CefRefPtr<LittleWindow>(this), menu_profiles_[at]));
    return;
  }
  LITTLE_TRACE("open in menu picked " << command_id);
  if (command_id < 1 || command_id > static_cast<int>(menu_spaces_.size())) return;
  // The page opens in the space picked, as the Mac's menu promotes it there.
  space_ = menu_spaces_[command_id - 1];
  OpenInSpace();
}

bool LittleWindow::OnKeyEvent(CefRefPtr<CefTextfield> textfield, const CefKeyEvent& event) {
  if (event.type != KEYEVENT_RAWKEYDOWN) return false;
  if (event.windows_key_code == kKeyReturn) {
    const std::string url = core::NavigationForTyped(textfield->GetText().ToString());
    CefRefPtr<CefBrowser> browser = Browser();
    if (url.empty() || !browser) return true;
    LITTLE_TRACE("goes to " << url);
    opened_url_ = url;
    browser->GetMainFrame()->LoadURL(url);
    page_->RequestFocus();
    FloatBar();
    return true;
  }
  if (event.windows_key_code == kKeyEscape) {
    ShowAddress();
    if (page_) page_->RequestFocus();
    return true;
  }
  return TakeKey(event);
}

bool LittleWindow::OnPreKeyEvent(CefRefPtr<CefBrowser> browser, const CefKeyEvent& event, CefEventHandle os_event,
                                 bool* is_keyboard_shortcut) {
  if (event.type != KEYEVENT_RAWKEYDOWN) return false;
  return TakeKey(event);
}

bool LittleWindow::TakeKey(const CefKeyEvent& event) {
  const bool ctrl = event.modifiers & EVENTFLAG_CONTROL_DOWN;
  const bool shift = event.modifiers & EVENTFLAG_SHIFT_DOWN;
  const bool alt = event.modifiers & EVENTFLAG_ALT_DOWN;
  if (event.windows_key_code == kKeyEscape && !ctrl && !shift && !alt) {
    // Esc leaves full screen before the page sees it.
    CefRefPtr<CefBrowser> browser = Browser();
    if (!browser || !browser->GetHost()->IsFullscreen()) return false;
    browser->GetHost()->ExitFullscreen(true);
    return true;
  }
  if (ctrl && shift && !alt && event.windows_key_code == 'O') {
    // The Mac's Show Little Window "Open In" Menu, ⇧⌘O.
    // After the key is done with: a menu opened while the key is still being handled closes again at once.
    if (open_in_menu_ && !moved_) {
      if (bar_overlay_) {
        reveal_.BringOut();
        ShowBar(true);
      }
      CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<LittleWindow> self) {
        if (self->open_in_menu_ && !self->moved_) self->open_in_menu_->TriggerMenu();
      }, CefRefPtr<LittleWindow>(this)), 150);
    }
    return true;
  }
  if (!ctrl || shift || alt) return false;
  switch (event.windows_key_code) {
    case 'O':  // Open in <space>, the Mac's ⌘O
      OpenInSpace();
      return true;
    case 'W':  // Close, the Mac's ⌘W
      if (window_) window_->Close();
      return true;
    case 'L':  // the address, the Mac's ⌘L
      if (address_) {
        if (bar_overlay_) {
          reveal_.BringOut();
          ShowBar(true);
        }
        address_->RequestFocus();
        address_->SelectAll(false);
      }
      return true;
    case 'R':
      if (CefRefPtr<CefBrowser> browser = Browser()) browser->Reload();
      return true;
  }
  return false;
}

void LittleWindow::OpenInSpace() {
  if (moved_ || !window_) return;
  const std::string url = url_.empty() || url_ == "about:blank" ? std::string() : url_;
  LITTLE_TRACE("opens in '" << SpaceName(space_) << "': " << (url.empty() ? "a new tab" : url));
  moved_ = true;
  // The page opens again there, at its address, as a Today tab in front.
  BrowserWindow::OpenInSpace(url, space_, checking_);
  window_->Close();
}

void LittleWindow::ShowAddress() {
  if (!address_) return;
  // The host alone, as the Mac's pill shows it; the address as it is for a page without one.
  const std::string host = core::LittleHost(url_);
  address_->SetText(!host.empty() ? host : url_ == "about:blank" ? std::string() : url_);
}

void LittleWindow::ChangeProfile(const core::ProfileInfo& profile) {
  CefRefPtr<CefBrowser> old = Browser();
  if (!window_ || closing_ || moved_ || !old || !layout_) return;
  // A page can't move between profiles: its address loads anew in the other one.
  const std::string url = core::LittleReload(opened_url_, url_, old->CanGoBack());
  const bool kept = core::RememberLittleProfile(url, profile.id);
  profile_ = profile.folder;
  // "Open in" names a space on it, if there is one, so the page stays signed in there.
  const std::vector<core::SpaceInfo> spaces = core::LoadSpaces();
  if (ProfileOf(space_) != profile_) {
    const auto on = std::find_if(spaces.begin(), spaces.end(), [this](const core::SpaceInfo& space) { return space.profile == profile_; });
    if (on != spaces.end()) space_ = on->id;
  }
  open_in_->SetText(core::OpenInLabel(SpaceName(space_)));
  open_in_->SetAccessibleName(open_in_->GetText());
  open_in_->SetTooltipText(open_in_->GetText().ToString() + " (Ctrl+O)");
  profile_button_->SetText(profile.name);
  profile_button_->SetAccessibleName("Profile: " + profile.name);
  bar_->Layout();
  CefRefPtr<CefBrowserView> left = page_;
  retiring_.push_back(left);
  left->SetVisible(false);
  CefBrowserSettings settings;
  page_ = CefBrowserView::CreateBrowserView(this, url, settings, nullptr, ProfileContext(profile_), this);
  window_->AddChildView(page_);
  layout_->SetFlexForView(page_, 1);
  window_->Layout();
  page_->RequestFocus();
  old->GetHost()->CloseBrowser(true);
  LITTLE_TRACE("profile " << profile.name << (kept ? ", kept" : "") << ": " << url.substr(0, 80));
}

void LittleWindow::FloatBar() {
  if (bar_overlay_ || !window_ || !bar_ || !core::SettingOn("autoHideLittleWindowToolbar")) return;
  window_->RemoveChildView(bar_);
  bar_overlay_ = window_->AddOverlayView(bar_, CEF_DOCKING_MODE_CUSTOM, true);
  if (!bar_overlay_) return;
  PaintOverlay(bar_, BarColor());
  window_->Layout();
  ShowBar(false);
  WatchBar();
}

void LittleWindow::ShowBar(bool shown) {
  if (!bar_overlay_ || !window_) return;
  if (shown) bar_overlay_->SetBounds(CefRect(0, 0, window_->GetClientAreaBoundsInScreen().width, core::kLittleBarHeight));
  if (shown) PaintOverlay(bar_, BarColor());
  bar_overlay_->SetVisible(shown);
  if (shown) WatchOverlayPaint("little window toolbar", bar_, BarColor());
  LITTLE_TRACE("toolbar " << (shown ? "shown" : "hidden"));
}

void LittleWindow::WatchBar() {
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<LittleWindow> self) {
    if (!self->window_ || !self->bar_overlay_ || self->closing_) return;
    self->WatchBar();
    CefRefPtr<CefBrowser> browser = self->Browser();
    if (!browser || browser->GetHost()->IsFullscreen()) return;
    // The title bar above counts as the top, for a pointer thrown there.
    const CefRect page = self->window_->GetClientAreaBoundsInScreen();
    const CefRect whole = self->window_->GetBoundsInScreen();
    const std::optional<CefPoint> at = PointerAt();
    // A pointer over a window in front of this one isn't here, unless the toolbar's own menu is open.
    const bool here = at && (PointerIn(self->window_->GetWindowHandle()) || self->menu_open_);
    const bool was = self->reveal_.shown();
    const bool held = self->menu_open_ || (was && self->address_ && self->address_->HasFocus());
    const int64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    const bool shown = self->reveal_.Look(here, at ? at->x - page.x : 0, at ? at->y - page.y : 0, page.width,
                                          (std::max)(0, page.y - whole.y), core::kLittleBarHeight, held, now);
    if (shown != was || (shown && self->bar_overlay_->GetBounds().width != page.width)) self->ShowBar(shown);
  }, CefRefPtr<LittleWindow>(this)), core::BarReveal::kEvery);
}

CefRefPtr<CefBrowser> LittleWindow::Browser() const { return page_ ? page_->GetBrowser() : nullptr; }

void LittleWindow::OnAddressChange(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, const CefString& url) {
  // One of a profile left, closing, says nothing here.
  if (!frame->IsMain() || (Browser() && !Browser()->IsSame(browser))) return;
  url_ = url.ToString();
  if (!address_ || !address_->HasFocus()) ShowAddress();
}

void LittleWindow::OnTitleChange(CefRefPtr<CefBrowser> browser, const CefString& title) {
  if (window_) window_->SetTitle(title.empty() || title == "about:blank" ? CefString("Little Window") : title);
}

void LittleWindow::OnBeforeContextMenu(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                                       CefRefPtr<CefContextMenuParams> params, CefRefPtr<CefMenuModel> model) {
  FillPageMenu(browser, params, model, true, checking_);
}

bool LittleWindow::OnContextMenuCommand(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                                        CefRefPtr<CefContextMenuParams> params, int command_id, EventFlags event_flags) {
  const std::string item = PageMenuItem(command_id);
  if (item.empty()) return false;
  if (RunPageMenuItem(item, browser, frame, params, checking_)) return true;
  if (item == "linkTab") {
    BrowserWindow::OpenInSpace(params->GetLinkUrl().ToString(), space_, checking_);
  } else if (item == "sourceTab") {
    BrowserWindow::OpenInSpace(params->GetSourceUrl().ToString(), space_, checking_);
  } else if (item == "search") {
    BrowserWindow::OpenInSpace(core::SearchFor(params->GetSelectionText().ToString()), space_, checking_);
  } else if (item == "viewSource") {
    BrowserWindow::OpenInSpace("view-source:" + params->GetPageUrl().ToString(), space_, checking_);
  } else if (item == "inspect") {
    RunDevTools(browser, DevToolsCommand::kToggle, checking_);
  } else if (item == "imageCopy") {
    CopyPageImage(browser, params->GetSourceUrl().ToString(), nullptr);
  } else if (item == "savePageAs") {
    BrowserWindow::NoticeInFront("Open the page in a space to save it");
  }
  return true;
}

void LittleWindow::OnFullscreenModeChange(CefRefPtr<CefBrowser> browser, bool fullscreen) {
  if (!window_ || !bar_ || !Browser() || !Browser()->IsSame(browser)) return;
  LITTLE_TRACE("full screen " << (fullscreen ? "on" : "off"));
  if (bar_overlay_) {
    reveal_ = core::BarReveal();
    ShowBar(false);
  } else {
    bar_->SetVisible(!fullscreen);
  }
  window_->SetFullscreen(fullscreen);
  window_->Layout();
  if (fullscreen) {
    full_screen_hint_.Show(window_, core::FullScreenNotice(browser->GetMainFrame()->GetURL().ToString()));
  } else {
    full_screen_hint_.Hide();
  }
}

void LittleWindow::OnLoadStart(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, TransitionType transition_type) {
  if (frame->IsMain()) asks_->PageLeft(browser->GetIdentifier());
}

bool LittleWindow::OnBeforePopup(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int popup_id,
                                 const CefString& target_url, const CefString& target_frame_name,
                                 CefLifeSpanHandler::WindowOpenDisposition target_disposition, bool user_gesture,
                                 const CefPopupFeatures& popupFeatures, CefWindowInfo& windowInfo,
                                 CefRefPtr<CefClient>& client, CefBrowserSettings& settings,
                                 CefRefPtr<CefDictionaryValue>& extra_info, bool* no_javascript_access) {
  // A Little Window has no tabs: a link asking for a new tab or window loads here
  // (the Mac's LittleWindowLinks); a sign-in window opens as a window of its own.
  const std::string url = target_url.ToString();
  // A link to another app opens no window for itself.
  if (asks_->TakesAppLink(browser, url, user_gesture)) return true;
  const bool shift_click = target_disposition == CEF_WOD_NEW_WINDOW;
  const bool new_tab = target_disposition == CEF_WOD_NEW_FOREGROUND_TAB;
  if (core::LoadsInLittleWindow(url, shift_click, new_tab)) {
    LITTLE_TRACE("loads a new-tab link in place");
    frame->GetBrowser()->GetMainFrame()->LoadURL(url);
    return true;
  }
  if (target_disposition == CEF_WOD_NEW_BACKGROUND_TAB) {
    // A Ctrl-click: another Little Window behind this one, as the Mac does.
    Open(url, space_, checking_);
    return true;
  }
  return false;
}

bool LittleWindow::DoClose(CefRefPtr<CefBrowser> browser) {
  if (!closing_) {
    for (const CefRefPtr<CefBrowserView>& view : retiring_) {
      if (!view->GetBrowser() || !view->GetBrowser()->IsSame(browser)) continue;
      // A page of the profile left goes alone: its view leaves the window outside the engine's call.
      CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<LittleWindow> self, CefRefPtr<CefBrowserView> gone) {
        if (self->window_ && !self->closing_) self->window_->RemoveChildView(gone);
        std::erase_if(self->retiring_, [&gone](const CefRefPtr<CefBrowserView>& each) { return each->IsSame(gone); });
      }, CefRefPtr<LittleWindow>(this), view));
      return true;
    }
  }
  // The page closing on its own (window.close()) takes the window with it.
  return false;
}

void LittleWindow::OnBeforeClose(CefRefPtr<CefBrowser> browser) {
  asks_->PageLeft(browser->GetIdentifier(), true);
  if (page_ && page_->GetBrowser() && !page_->GetBrowser()->IsSame(browser)) return;
  if (closing_ && window_) {
    page_ = nullptr;
    window_->Close();
  }
}

void LittleWindow::OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int http_status_code) {
  if (!frame->IsMain()) return;
  LITTLE_TRACE("loaded " << http_status_code << " " << frame->GetURL().ToString().substr(0, 80)
                         << (core::LittleInsecure(frame->GetURL().ToString()) ? ", not secure" : "")
                         << ", pill '" << core::LittleHost(frame->GetURL().ToString()) << "'");
}

}  // namespace argo
