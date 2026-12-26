// A folder's preview (the Mac's FolderPreview): the pointer resting on a closed folder opens a card beside the sidebar with
// every tab in it, the last used first, under a field to search them. Leaving the card and its folder closes it, unless the
// person has typed, used the arrows or opened a tab's menu in it: then Escape, a pick or a press elsewhere does. What it
// lists is ArgoCore's (FolderPreviews.swift); Settings > Previews turns it off. A favorite or pinned tab on Linear, Notion,
// Figma or Confluence has a card too, of the pages visited there (RecentPages.swift), and one on Gmail, Outlook
// or a calendar, in Today too, the unread mail or the rest of the day (SiteCards.swift), read with the space's sign-in while
// the pointer rests there. A Google Calendar tab's row counts down to the next meeting, read every five minutes.
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "core/argocore.h"
#include "core/start_page.h"
#include "include/base/cef_callback.h"
#include "include/cef_display_handler.h"
#include "include/cef_load_handler.h"
#include "include/cef_parser.h"
#include "include/cef_task.h"
#include "include/wrapper/cef_closure_task.h"
#include "shell/browser_window.h"
#include "shell/clipboard.h"
#include "shell/link_preview.h"
#include "shell/live_folders.h"
#include "shell/pointer_press.h"
#include "shell/search_page.h"
#include "shell/site_icons.h"
#include "shell/tab_icon.h"

#define CHECK_TRACE(msg)                             \
  do {                                               \
    if (checking_) LOG(WARNING) << "check: " << msg; \
  } while (false)
// The same from a callback that holds the window as `self`.
#define CHECK_TRACE_OF(self, msg)                          \
  do {                                                     \
    if ((self)->checking_) LOG(WARNING) << "check: " << msg; \
  } while (false)

namespace argo {
namespace {

constexpr int64_t kRest = 450;   // how long the pointer rests on the folder first, in ms
constexpr int64_t kWatch = 100;  // how often the open card looks where the pointer is
constexpr int64_t kKeysLook = 150;  // when the card is asked whether it has the keys
constexpr int kKeysTries = 3;
constexpr int kAwayLooks = 2;    // looks in a row without it before the card goes
constexpr int kCardWidth = 240, kCardTallest = 320;
constexpr int kCardFixed = 54, kCardRow = 45;  // the page's field and edges, and each of its tabs
constexpr int kPagesFixed = 46, kPagesEmpty = 124;  // a tab's card: no field, but a row for a new page
constexpr int kBeside = 4, kInside = 18;       // from the sidebar, and from the window's top and bottom

constexpr std::chrono::seconds kCardFresh{60}, kCardAnswer{30};  // how long a site's answer serves, and may take
constexpr int kCalendarAnswer = 25000;
constexpr std::chrono::seconds kCountdownFresh{300};
constexpr int64_t kCountdownFirst = 2000, kCountdownEvery = 30000;

const std::string kTabMark = "tab:";  // before a tab's id, where a folder's own id would be

bool Holds(const CefRect& rect, const CefPoint& at) {
  return at.x >= rect.x && at.x < rect.x + rect.width && at.y >= rect.y && at.y < rect.y + rect.height;
}

// The card's page: its changes come as its own fragment.
class FolderCard : public CardPage, public CefDisplayHandler, public CefLoadHandler {
 public:
  using Changed = std::function<void(const std::string& key, const std::string& value)>;
  // `loaded` runs once the page is there: only then can it keep the keys.
  FolderCard(std::string token, Changed changed, std::function<void()> loaded)
      : token_(std::move(token)), changed_(std::move(changed)), loaded_(std::move(loaded)) {}

  CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
  CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }
  void OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int http_status_code) override {
    if (frame->IsMain()) CefPostTask(TID_UI, base::BindOnce([](std::function<void()> loaded) { loaded(); }, loaded_));
  }
  void OnAddressChange(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, const CefString& url) override {
    if (!frame->IsMain()) return;
    const auto change = core::BoostEditorChange(url.ToString(), token_);
    // Outside the engine's call: a change may close the card.
    if (change) CefPostTask(TID_UI, base::BindOnce([](Changed changed, std::string key, std::string value) { changed(key, value); },
                                                   changed_, change->first, change->second));
  }

 private:
  std::string token_;
  Changed changed_;
  std::function<void()> loaded_;
  IMPLEMENT_REFCOUNTING(FolderCard);
};

// A sidebar icon as a picture for the page, empty where there is none.
std::string IconData(CefRefPtr<CefImage> icon) {
  if (!icon || icon->IsEmpty()) return std::string();
  int width = 0, height = 0;
  CefRefPtr<CefBinaryValue> png = icon->GetAsPNG(2.0f, true, width, height);
  if (!png || !png->GetSize()) return std::string();
  std::vector<unsigned char> bytes(png->GetSize());
  png->GetData(bytes.data(), bytes.size(), 0);
  return "data:image/png;base64," + CefBase64Encode(bytes.data(), bytes.size()).ToString();
}

}  // namespace

std::string BrowserWindow::PreviewedAt(const CefPoint& at) {
  if (!OverSidebar(at) || !Holds(tab_scroll_->GetBoundsInScreen(), at)) return std::string();
  for (const Folder& folder : folders_) {
    if (!folder.open && folder.row && folder.row->IsDrawn() && Holds(folder.row->GetBoundsInScreen(), at)) return folder.id;
  }
  for (const Tab& tab : tabs_) {
    if (tab.row && tab.row->IsDrawn() && Holds(tab.row->GetBoundsInScreen(), at)) {
      return kTabMark + std::to_string(tab.id);
    }
  }
  return std::string();
}

CefRefPtr<CefPanel> BrowserWindow::PreviewedRow(const std::string& previewed) {
  if (previewed.rfind(kTabMark, 0) == 0) {
    const Tab* tab = FindTab(std::atoi(previewed.c_str() + kTabMark.size()));
    return tab ? tab->row : nullptr;
  }
  const Folder* folder = FindFolder(previewed);
  return folder ? folder->row : nullptr;
}

std::string BrowserWindow::RecentPagesOf(const std::string& previewed, int* count, std::vector<std::string>* urls) {
  const Tab* tab = FindTab(std::atoi(previewed.c_str() + kTabMark.size()));
  if (!tab) return std::string();
  const std::optional<core::SiteCardSource> source = incognito_ ? std::nullopt : core::SiteCardSourceFor(tab->url);
  // Mail and a calendar have their card on any tab; the pages visited on a site, only where it is kept.
  if (!source && tab->section == "today") return std::string();
  CefRefPtr<CefImage> icon = KeptTabIcon(tab->own_icon);
  if (!icon) icon = tab->icon ? tab->icon : KeptSiteIcon(core::SiteIconFile(tab->url));
  CefRefPtr<CefDictionaryValue> asked = CefDictionaryValue::Create();
  asked->SetString("url", tab->url);
  asked->SetString("title", core::TabLabel(tab->name.empty() ? tab->title : tab->name, tab->url));
  asked->SetBool("dark", dark_look_);
  asked->SetDouble("now", static_cast<double>(std::time(nullptr)));
  asked->SetString("icon", IconData(icon));
  CefRefPtr<CefValue> value = CefValue::Create();
  value->SetDictionary(asked);
  if (source) {
    if (!SiteCardReady(previewed, *tab, *source)) return std::string();
    const SiteCard& card = site_cards_[space_ + "\n" + source->url];
    asked->SetInt("status", card.status);
    asked->SetString("body", card.body);
  }
  const std::string question = CefWriteJSON(value, JSON_WRITER_DEFAULT).ToString();
  const std::string state = source ? core::SiteCardState(question) : core::RecentPagesState(question);
  if (state.empty()) return state;
  CefRefPtr<CefValue> read = CefParseJSON(state, JSON_PARSER_RFC);
  CefRefPtr<CefDictionaryValue> card = read && read->GetType() == VTYPE_DICTIONARY ? read->GetDictionary() : nullptr;
  CefRefPtr<CefListValue> pages = card ? card->GetList("tabs") : nullptr;
  if (!pages) return std::string();
  urls->assign(1, card->GetString("newURL").ToString());
  for (size_t i = 0; i < pages->GetSize(); ++i) urls->push_back(pages->GetDictionary(i)->GetString("url").ToString());
  *count = static_cast<int>(pages->GetSize());
  return state;
}

bool BrowserWindow::SiteCardReady(const std::string& previewed, const Tab& tab, const core::SiteCardSource& source) {
  if (ReadSiteCard(source, kCardFresh)) return true;
  site_cards_[space_ + "\n" + source.url].rested = previewed + "\n" + tab.url;
  return false;
}

bool BrowserWindow::ReadSiteCard(const core::SiteCardSource& source, std::chrono::seconds fresh) {
  const std::string key = space_ + "\n" + source.url;
  const auto now = std::chrono::steady_clock::now();
  SiteCard& card = site_cards_[key];
  if (card.status >= 0 && now - card.came < fresh) return true;
  if (card.reading && now - card.asked < kCardAnswer) return false;
  card.reading = true;
  card.asked = now;
  auto got = [self = CefRefPtr<BrowserWindow>(this), key, asked = now](int status, const std::string& body) {
    const auto found = self->site_cards_.find(key);
    if (found == self->site_cards_.end() || found->second.asked != asked) return;
    found->second.reading = false;
    found->second.status = status;
    found->second.body = body;
    found->second.came = std::chrono::steady_clock::now();
    const std::string rested = std::exchange(found->second.rested, std::string());
    if (!self->window_ || self->window_closing_) return;
    CHECK_TRACE_OF(self, "site card read: " << status << ", " << body.size() << " bytes");
    CefPostTask(TID_UI, base::BindOnce(&BrowserWindow::RefreshCountdowns, self));
    // The pointer is still on the tab whose card waited, and the tab where it was.
    if (rested.empty()) return;
    const std::string previewed = rested.substr(0, rested.find('\n')), url = rested.substr(rested.find('\n') + 1);
    const std::optional<CefPoint> at = PointerAt();
    if (!at || !InFront(self->window_->GetWindowHandle()) || self->PreviewedAt(*at) != previewed) return;
    const Tab* tab = self->FindTab(std::atoi(previewed.c_str() + kTabMark.size()));
    if (tab && tab->url == url && self->folder_preview_.folder != previewed) self->OpenFolderPreview(previewed);
  };
  // The website check's own server stands in for the sites.
  const char* test = checking_ ? std::getenv(source.outlook           ? "ARGO_TEST_OUTLOOK"
                                             : source.script.empty() ? "ARGO_TEST_MAIL_FEED"
                                                                     : "ARGO_TEST_CALENDAR")
                               : nullptr;
  const std::string address = test && *test ? test : source.url;
  const auto answered = [got](const std::string& answer) { got(answer.empty() ? 0 : 200, answer); };
  if (source.outlook) {
    SearchPage::Watching watching;
    watching.stop = &core::OutlookSignedOut;
    watching.stopped = R"({"status":401})";
    watching.watch = [stand_in = test && *test ? address.substr(0, address.find('/', 8)) : std::string()](const std::string& params) {
      if (params.find("/owa/") == std::string::npos) return std::string();
      if (stand_in.empty()) return core::OutlookScript(params);
      // The check's server under Outlook's name, and back.
      const auto swap = [](std::string text, const std::string& from, const std::string& to) {
        for (size_t at = 0; (at = text.find(from, at)) != std::string::npos; at += to.size()) text.replace(at, from.size(), to);
        return text;
      };
      return swap(core::OutlookScript(swap(params, stand_in, "https://outlook.live.com")), R"(https:\/\/outlook.live.com)", stand_in);
    };
    SearchPage::Watch(content_, address, std::move(watching), SpaceContext(), kCalendarAnswer, answered);
  } else if (source.script.empty()) {
    FetchSignedIn(address, SpaceContext(), std::move(got));
  } else {
    SearchPage::Read(content_, address, source.script, SpaceContext(), kCalendarAnswer, answered);
  }
  return false;
}

void BrowserWindow::WatchCountdowns() {
  if (incognito_ || blank_) return;
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self) { self->TickCountdowns(); },
                                            CefRefPtr<BrowserWindow>(this)), kCountdownFirst);
}

void BrowserWindow::TickCountdowns() {
  if (!window_ || window_closing_) return;
  RefreshCountdowns();
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self) { self->TickCountdowns(); },
                                            CefRefPtr<BrowserWindow>(this)), kCountdownEvery);
}

void BrowserWindow::RefreshCountdowns() {
  if (!window_ || window_closing_ || incognito_ || blank_) return;
  for (Tab& tab : tabs_) {
    std::string left;
    if (tab.section != "today") {
      if (const std::optional<core::SiteCardSource> source = core::WatchedCalendar(tab.url)) {
        ReadSiteCard(*source, kCountdownFresh);
        const SiteCard& card = site_cards_[space_ + "\n" + source->url];
        if (card.status == 200) left = core::CalendarCountdown(card.body);
      }
    }
    if (left == tab.countdown) continue;
    tab.countdown = left;
    CHECK_TRACE("next meeting: " << (left.empty() ? "none near" : left));
    RefreshTabRow(tab);
  }
}

void BrowserWindow::FolderHover(const CefPoint& at) {
  const std::string folder = PreviewedAt(at);
  if (folder == hover_folder_) return;
  hover_folder_ = folder;
  ++hover_serial_;
  if (folder.empty() || folder == folder_preview_.folder) return;
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, int rest, std::string resting) {
    if (rest != self->hover_serial_ || !self->window_ || self->window_closing_) return;
    const std::optional<CefPoint> now = PointerAt();
    if (now && InFront(self->window_->GetWindowHandle()) && self->PreviewedAt(*now) == resting) self->OpenFolderPreview(resting);
    else self->hover_folder_.clear();
  }, CefRefPtr<BrowserWindow>(this), hover_serial_, folder), kRest);
}

std::string BrowserWindow::FolderPreviewState(const std::string& id, int* count) {
  const Folder* folder = FindFolder(id);
  if (!folder) return std::string();
  CefRefPtr<CefListValue> tabs = CefListValue::Create();
  for (const std::string& key : order_) {
    if (key[0] != 't' || !Within(key, id)) continue;
    const Tab* tab = FindTab(std::atoi(key.c_str() + 1));
    if (!tab) continue;
    CefRefPtr<CefImage> icon = KeptTabIcon(tab->own_icon);
    if (!icon) icon = tab->icon ? tab->icon : KeptSiteIcon(core::SiteIconFile(tab->url));
    CefRefPtr<CefDictionaryValue> row = CefDictionaryValue::Create();
    row->SetInt("id", tab->id);
    row->SetString("title", core::TabLabel(tab->name.empty() ? tab->title : tab->name, tab->url));
    row->SetString("url", tab->url);
    row->SetDouble("used", static_cast<double>(tab->last_active));
    row->SetString("icon", IconData(icon));
    tabs->SetDictionary(tabs->GetSize(), row);
  }
  *count = static_cast<int>(tabs->GetSize());
  CefRefPtr<CefDictionaryValue> asked = CefDictionaryValue::Create();
  asked->SetString("title", folder->name);
  asked->SetBool("dark", dark_look_);
  asked->SetDouble("now", static_cast<double>(std::time(nullptr)));
  asked->SetList("tabs", tabs);
  CefRefPtr<CefValue> value = CefValue::Create();
  value->SetDictionary(asked);
  return core::FolderPreviewState(CefWriteJSON(value, JSON_WRITER_DEFAULT).ToString());
}

void BrowserWindow::OpenFolderPreview(const std::string& id) {
  // A tab's card has nothing to type in, so the page keeps the keys.
  const bool pages = id.rfind(kTabMark, 0) == 0;
  if (!pages && !core::SettingOn("folderPreviews")) return;
  int count = 0;
  std::vector<std::string> urls;
  const std::string state = pages ? RecentPagesOf(id, &count, &urls) : FolderPreviewState(id, &count);
  if (state.empty()) return;
  CloseFolderPreview(false);
  folder_preview_.urls = std::move(urls);
  const std::string token = NewSettingsToken();
  const int serial = ++folder_preview_.serial;
  CefRefPtr<FolderCard> client(new FolderCard(token, [self = CefRefPtr<BrowserWindow>(this), serial](const std::string& key,
                                                                                                    const std::string& value) {
    if (self->folder_preview_.serial == serial && self->folder_preview_.view) self->FolderPreviewChanged(key, value);
  }, [self = CefRefPtr<BrowserWindow>(this), serial, pages] {
    if (!pages) self->GiveFolderPreviewKeys(serial, 0);
  }));
  CefBrowserSettings settings;
  settings.background_color = dark_look_ ? CefColorSetARGB(255, 0x1C, 0x25, 0x41) : CefColorSetARGB(255, 255, 255, 255);
  folder_preview_.folder = id;
  folder_preview_.view =
      CefBrowserView::CreateBrowserView(client, core::FolderPreviewPageUrl(state, token), settings, nullptr, nullptr, client);
  folder_preview_.overlay = window_->AddOverlayView(folder_preview_.view, CEF_DOCKING_MODE_CUSTOM, !pages);
  if (!folder_preview_.overlay) {
    folder_preview_.view = nullptr;
    folder_preview_.folder.clear();
    return;
  }
  // Beside the sidebar, its middle at the folder's, inside the window.
  const CefRect window = window_->GetClientAreaBoundsInScreen();
  const CefRect side = sidebar_->GetBoundsInScreen();
  const CefRect row = PreviewedRow(id)->GetBoundsInScreen();
  const int fixed = pages ? (count ? kPagesFixed : kPagesEmpty) : kCardFixed;
  const int height = (std::min)(fixed + kCardRow * count, kCardTallest);
  const int x = core::SidebarOnRight() ? side.x - window.x - kBeside - kCardWidth : side.x - window.x + side.width + kBeside;
  const int y = (std::max)(kInside, (std::min)(row.y - window.y + row.height / 2 - height / 2, window.height - kInside - height));
  folder_preview_.overlay->SetBounds(CefRect(x, y, kCardWidth, height));
  folder_preview_.overlay->SetVisible(true);
  if (!pages) folder_preview_.view->RequestFocus();
  CHECK_TRACE((pages ? "recent pages: " : "folder preview: ") << count << (pages ? " pages" : " tabs"));
  WatchFolderPreview(serial, 0);
}

void BrowserWindow::GiveFolderPreviewKeys(int serial, int tries) {
  if (serial != folder_preview_.serial || !folder_preview_.view || !window_ || window_closing_) return;
  // The view may hold the focus from before its page was laid out, with the keys going nowhere, and asking again would
  // change nothing: the focus goes to the tab's page first. A card that still has none is shown afresh.
  if (tries > 0) {
    folder_preview_.overlay->SetVisible(false);
    folder_preview_.overlay->SetVisible(true);
  }
  if (const Tab* tab = ShownTab(); tab && tab->view) tab->view->RequestFocus();
  folder_preview_.view->RequestFocus();
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, int card_serial, int tried) {
    if (card_serial != self->folder_preview_.serial || !self->folder_preview_.view) return;
    // The page says whether it has them ("keys").
    self->folder_preview_.tries = tried;
    if (CefRefPtr<CefBrowser> page = self->folder_preview_.view->GetBrowser()) {
      page->GetMainFrame()->ExecuteJavaScript("$('q').focus();send('keys',document.hasFocus()?1:0)", std::string(), 0);
    }
  }, CefRefPtr<BrowserWindow>(this), serial, tries), kKeysLook);
}

CefRect BrowserWindow::FolderPreviewPlace() {
  CefRect card = folder_preview_.overlay->GetBounds();
  const CefRect window = window_->GetClientAreaBoundsInScreen();
  card.x += window.x;
  card.y += window.y;
  return card;
}

void BrowserWindow::WatchFolderPreview(int serial, int away) {
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, int card_serial, int looks) {
    if (card_serial != self->folder_preview_.serial || !self->folder_preview_.overlay || !self->window_ || self->window_closing_) return;
    const std::optional<CefPoint> at = PointerAt();
    const CefRefPtr<CefPanel> previewed = self->PreviewedRow(self->folder_preview_.folder);
    if (!previewed || !InFront(self->window_->GetWindowHandle())) {
      self->CloseFolderPreview(false);
      return;
    }
    bool near_card = self->folder_preview_.held || !at;
    if (at) {
      // The folder's row reaches over the gap to the card.
      const CefRect card = self->FolderPreviewPlace();
      CefRect row = previewed->GetBoundsInScreen();
      const int left = (std::min)(row.x, card.x), right = (std::max)(row.x + row.width, card.x + card.width);
      row.x = left;
      row.width = right - left;
      near_card = near_card || Holds(card, *at) || Holds(row, *at);
      if (!Holds(row, *at)) self->hover_folder_.clear();
    }
    if (!near_card && looks + 1 >= kAwayLooks) self->CloseFolderPreview(true);
    else self->WatchFolderPreview(card_serial, near_card ? 0 : looks + 1);
  }, CefRefPtr<BrowserWindow>(this), serial, away), kWatch);
}

void BrowserWindow::CloseFolderPreview(bool refocus) {
  if (!folder_preview_.view) return;
  const CefRefPtr<CefBrowserView> view = std::exchange(folder_preview_.view, nullptr);
  if (folder_preview_.overlay) folder_preview_.overlay->Destroy();
  folder_preview_.overlay = nullptr;
  folder_preview_.folder.clear();
  folder_preview_.urls.clear();
  folder_preview_.held = false;
  ++folder_preview_.serial;
  if (CefRefPtr<CefBrowser> browser = view->GetBrowser()) browser->GetHost()->CloseBrowser(true);
  CHECK_TRACE("folder preview closed");
  if (!refocus) return;
  if (const Tab* tab = ShownTab(); tab && tab->view) tab->view->RequestFocus();
}

void BrowserWindow::PressBesideFolderPreview(const CefPoint& at) {
  // A press on a menu over the window isn't one in it.
  if (!folder_preview_.overlay || !window_ || !PointerIn(window_->GetWindowHandle()) || Holds(FolderPreviewPlace(), at)) return;
  // The page has the keys again before the press gives them to what is under it; the card goes once it has.
  if (const Tab* tab = ShownTab(); tab && tab->view) tab->view->RequestFocus();
  CefPostTask(TID_UI, base::BindOnce(&BrowserWindow::CloseFolderPreview, CefRefPtr<BrowserWindow>(this), false));
}

void BrowserWindow::FolderPreviewChanged(const std::string& key, const std::string& value) {
  if (key == "held") {
    folder_preview_.held = true;
  } else if (key == "keys") {
    CHECK_TRACE("folder preview " << (value == "1" ? "has" : "lacks") << " the keys, try " << folder_preview_.tries << ", view focus "
                << folder_preview_.view->HasFocus() << ", window active " << window_->IsActive());
    if (value != "1" && folder_preview_.tries + 1 < kKeysTries) GiveFolderPreviewKeys(folder_preview_.serial, folder_preview_.tries + 1);
  } else if (key == "close") {
    CloseFolderPreview(true);
  } else if (key == "pick") {
    const int id = std::atoi(value.c_str());
    if (folder_preview_.folder.rfind(kTabMark, 0) == 0) {
      // A page goes in the tab itself, as on the Mac.
      const int previewed = std::atoi(folder_preview_.folder.c_str() + kTabMark.size());
      if (id < 0 || static_cast<size_t>(id) >= folder_preview_.urls.size()) return;
      const std::string url = folder_preview_.urls[static_cast<size_t>(id)];
      CHECK_TRACE("recent page picked " << url.substr(0, 80));
      CloseFolderPreview(false);
      ShowTab(previewed);
      OpenInShownTab(url);
      return;
    }
    if (!FindTab(id)) return;
    CHECK_TRACE("folder preview picked " << FindTab(id)->url.substr(0, 80));
    CloseFolderPreview(false);
    ShowTab(id);
  } else if (key == "menu") {
    // "<tab>x<x>x<y>", inside the card.
    const size_t first = value.find('x'), second = value.find('x', first + 1);
    if (first == std::string::npos || second == std::string::npos) return;
    folder_preview_.held = true;
    const CefRect card = FolderPreviewPlace();
    ShowSidebarMenu("p" + value.substr(0, first), CefPoint(card.x + std::atoi(value.c_str() + first + 1),
                                                           card.y + std::atoi(value.c_str() + second + 1)));
  }
}

void BrowserWindow::RefreshFolderPreview() {
  if (!folder_preview_.view || folder_preview_.folder.rfind(kTabMark, 0) == 0) return;
  int count = 0;
  const std::string state = FolderPreviewState(folder_preview_.folder, &count);
  if (state.empty()) {
    CloseFolderPreview(true);
    return;
  }
  if (CefRefPtr<CefBrowser> browser = folder_preview_.view->GetBrowser()) {
    browser->GetMainFrame()->ExecuteJavaScript("argoFolder(" + state + ")", std::string(), 0);
  }
}

void BrowserWindow::RunPreviewedItem(const std::string& item, int id) {
  if (!FindTab(id)) return;
  if (item == "duplicate") {
    DuplicateTab(id);
    RefreshFolderPreview();
  } else if (item == "archive") {
    // The card stays, without the tab, unless the page behind it has to change.
    if (id == shown_) CloseFolderPreview(false);
    ArchiveTabs({id});
    RefreshFolderPreview();
  } else if (item == "splitWithOpen") {
    CloseFolderPreview(false);
    SplitWithShown(id);
  }
}

void BrowserWindow::SplitWithShown(int id) {
  const Tab* shown = ShownTab();
  const Tab* tab = FindTab(id);
  if (!shown || !tab || id == shown_) return;
  if (!shown->split) {
    SplitTabs({shown_, id});
    return;
  }
  const int split = shown->split;
  const std::vector<int> panes = PanesOf(split);
  if (own_space_ || tab->split || static_cast<int>(panes.size()) >= core::SplitPaneLimit()) {
    AlertSound();
    return;
  }
  const int pane = PaneOf(id);
  FindTab(pane)->split = split;
  PlaceTabAfter(pane, panes.back());
  RebuildTabRows();
  ShowTab(pane);
  Relayout();
  SaveTabs();
  CHECK_TRACE("split view: " << PanesOf(split).size() << " panes");
}

}  // namespace argo
