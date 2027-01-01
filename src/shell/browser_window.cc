#include "shell/browser_window.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <random>
#include <set>
#include <sstream>
#include <utility>

#include "core/about.h"
#include "core/address.h"
#include "core/capture.h"
#include "core/downloads.h"
#include "core/argocore.h"
#include "core/find.h"
#include "core/profile.h"
#include "core/scroll_thumb.h"
#include "core/space_icon.h"
#include "core/start_page.h"
#include "core/tabs.h"
#include "core/video_ad.h"
#include "core/zoom.h"
#include "shell/app.h"
#include "include/cef_preference.h"
#include "include/cef_app.h"
#include "include/cef_image.h"
#include "include/cef_parser.h"
#include "include/cef_values.h"
#include "include/views/cef_box_layout.h"
#include "include/views/cef_fill_layout.h"
#include "include/base/cef_callback.h"
#include "include/base/cef_logging.h"
#include "include/cef_cookie.h"
#include "include/cef_task.h"
#include "include/cef_task_manager.h"
#include "include/wrapper/cef_closure_task.h"
#include "include/wrapper/cef_helpers.h"
#include "shell/agent_pill.h"
#include "shell/agents.h"
#include "shell/app_icon.h"
#include "shell/link_preview.h"
#include "shell/search_page.h"
#include "shell/ask_window.h"
#include "shell/model_bridge.h"
#include "shell/boost_window.h"
#include "shell/ask_sheet.h"
#include "shell/block_lists.h"
#include "shell/clipboard.h"
#include "shell/pc_state.h"
#include "shell/files.h"
#include "shell/little_window.h"
#include "shell/overlay_paint.h"
#include "shell/page_menu.h"
#include "shell/site_icons.h"
#include "shell/privacy_snapshot.h"
#include "shell/shortcuts.h"
#include "shell/site_controls.h"
#include "shell/about_window.h"
#include "shell/essentials_window.h"
#include "shell/sign_in_warning.h"
#include "shell/default_browser.h"
#include "shell/devtools.h"
#include "shell/library.h"
#include "shell/live_folders.h"
#include "shell/share.h"
#include "shell/spaces_window.h"
#include "shell/sync.h"
#include "shell/updates.h"
#include "shell/window_fit.h"
#include "shell/pointer_press.h"
#include "shell/row_paint.h"
#include "shell/tab_icon.h"
#include "shell/tab_key.h"
#include "shell/proof_engine.h"
#include "shell/proof_instruction.h"
#include "shell/site_shield.h"

namespace argo {
namespace {

constexpr int kPadding = 12;
constexpr char kMenuWords[] = "\xE2\x98\xB0  Menu", kMenuShort[] = "\xE2\x98\xB0";  // ☰ U+2630
constexpr int kWindowWidth = 1440, kWindowHeight = 900;  // a new window's; a smaller screen's work area limits it
// The sidebar's words, for reading at arm's length: the engine's own 12 pixels are a caption's size.
constexpr char kTextFont[] = "Segoe UI, 14px";
constexpr char kHeadingFont[] = "Segoe UI, Segoe UI Emoji, Bold 14px";
constexpr char kSmallFont[] = "Segoe UI, 12px";
constexpr size_t kNoticeLines = 4;

// Argo's palette (CLAUDE.md, "Design"). GUESS: the Mac's glass sidebar becomes a
// plain light surface here until the window gets Mica or acrylic.
constexpr cef_color_t kSidebar = CefColorSetARGB(255, 0xF2, 0xF0, 0xEB);
constexpr cef_color_t kShownRow = CefColorSetARGB(255, 0xFF, 0xFF, 0xFF);
constexpr cef_color_t kInk = CefColorSetARGB(255, 0x11, 0x18, 0x27);
constexpr cef_color_t kSecondary = CefColorSetARGB(255, 0x4B, 0x55, 0x63);
constexpr cef_color_t kAegean = CefColorSetARGB(255, 0x1F, 0x4E, 0x79);
constexpr cef_color_t kDivider = CefColorSetARGB(255, 0xDD, 0xDA, 0xD3);
// The tab switcher: its plate, its cards, the card picked (Aegean) and their words.
constexpr cef_color_t kSwitcherPlate = CefColorSetARGB(255, 0xF2, 0xF0, 0xEB);
constexpr cef_color_t kSwitcherCard = CefColorSetARGB(255, 0xFF, 0xFF, 0xFF);
constexpr cef_color_t kSwitcherPicked = CefColorSetARGB(255, 0x1F, 0x4E, 0x79);
constexpr cef_color_t kSwitcherInk = CefColorSetARGB(255, 0x11, 0x18, 0x27);
constexpr cef_color_t kSwitcherPickedInk = CefColorSetARGB(255, 0xFF, 0xFF, 0xFF);

// `text` cut to at most `limit` characters (UTF-8 code points), with an ellipsis when cut.
std::string ShortTitle(const std::string& text, size_t limit) {
  size_t points = 0;
  for (size_t i = 0; i < text.size(); ++i) {
    if ((static_cast<unsigned char>(text[i]) & 0xC0) == 0x80) continue;
    if (points == limit) return text.substr(0, i) + "\xE2\x80\xA6";
    ++points;
  }
  return text;
}

// "#RRGGBB" as a colour, 0 for anything else.
cef_color_t ColorOf(const std::string& hex) {
  if (hex.size() != 7 || hex[0] != '#') return 0;
  const unsigned long rgb = std::strtoul(hex.c_str() + 1, nullptr, 16);
  return CefColorSetARGB(255, (rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
}
// A space's symbol is an emoji (ArgoCore's SpaceIcons): Windows' icon fonts draw as boxes in Argo's controls.
constexpr cef_color_t kRecording = CefColorSetARGB(255, 0xD0, 0x3B, 0x2F);
constexpr char kSymbolFonts[] = "Segoe UI Emoji, Segoe UI Symbol, 16px";
// The space editor's icons in a row: six fit the narrowest sidebar, and the 24 of them fill four rows.
constexpr size_t kSymbolsAcross = 6;

// `part` percent of `over` on `under`.
cef_color_t Blend(cef_color_t under, cef_color_t over, uint32_t part) {
  const auto mix = [part](uint32_t a, uint32_t b) { return (a * (100 - part) + b * part) / 100; };
  return CefColorSetARGB(255, mix(CefColorGetR(under), CefColorGetR(over)), mix(CefColorGetG(under), CefColorGetG(over)),
                         mix(CefColorGetB(under), CefColorGetB(over)));
}

// CEF's SetText passes over empty text, so a field is emptied as a person would.
void EmptyField(CefRefPtr<CefTextfield> field) {
  if (!field || field->GetText().empty()) return;
  field->SelectAll(false);
  field->ExecuteCommand(CEF_TFC_DELETE);
}

// A command bar row: its title, then its address or what it does.
// Loads a page once the engine has answered the DevTools call that added the
// banner script (Page.addScriptToEvaluateOnNewDocument).
class ScriptAdded : public CefDevToolsMessageObserver {
 public:
  explicit ScriptAdded(std::string url) : url_(std::move(url)) {}
  void Await(int message_id) { message_id_ = message_id; }
  void OnDevToolsMethodResult(CefRefPtr<CefBrowser> browser, int message_id, bool success,
                              const void* result, size_t result_size) override {
    if (message_id != message_id_ || url_.empty()) return;
    if (!success) {
      LOG(WARNING) << "argocore: the engine refused the banner script: "
                   << std::string(static_cast<const char*>(result), result_size).substr(0, 200);
    }
    const std::string url = std::move(url_);
    url_.clear();
    browser->GetMainFrame()->LoadURL(url);
  }

 private:
  std::string url_;
  int message_id_ = 0;
  IMPLEMENT_REFCOUNTING(ScriptAdded);
};

// Clear Cache and Refresh, Clear Cookies and Refresh: the page loads again once
// the engine has cleared, as the Mac's clearSiteDataAndReload does, then lets
// `done` drop its registration.
class SiteDataCleared : public CefDevToolsMessageObserver {
 public:
  SiteDataCleared(std::string what, std::function<void()> done) : what_(std::move(what)), done_(std::move(done)) {}
  void Await(int message_id) { message_id_ = message_id; }
  void OnDevToolsMethodResult(CefRefPtr<CefBrowser> browser, int message_id, bool success,
                              const void* result, size_t result_size) override {
    if (message_id != message_id_ || message_id_ == 0) return;
    message_id_ = 0;
    if (success) {
      LOG(WARNING) << "site data: cleared " << what_ << ", reloading";
    } else {
      LOG(WARNING) << "clearing site data failed: "
                   << std::string(static_cast<const char*>(result), result_size).substr(0, 200);
    }
    browser->Reload();
    if (done_) CefPostTask(TID_UI, base::BindOnce([](std::function<void()> f) { f(); }, std::move(done_)));
  }

 private:
  std::string what_;
  std::function<void()> done_;
  int message_id_ = 0;
  IMPLEMENT_REFCOUNTING(SiteDataCleared);
};

// The answer to one DevTools method, handed to `answered` on the UI thread after
// the engine's call returns, so it may drop this observer's registration.
class DevToolsReply : public CefDevToolsMessageObserver {
 public:
  explicit DevToolsReply(std::function<void(bool, std::string)> answered) : answered_(std::move(answered)) {}
  // A command the browser process answers itself (Page.getNavigationHistory) has its answer before the call that sends
  // it returns, so before its id is known here: kept until then.
  void Await(int message_id) {
    message_id_ = message_id;
    const auto early = early_.find(message_id);
    if (early != early_.end()) Answer(early->second.first, early->second.second);
    early_.clear();
  }
  void OnDevToolsMethodResult(CefRefPtr<CefBrowser> browser, int message_id, bool success,
                              const void* result, size_t result_size) override {
    if (!answered_) return;
    std::string text(static_cast<const char*>(result), result_size);
    if (message_id_ == 0) {
      early_[message_id] = {success, std::move(text)};
    } else if (message_id == message_id_) {
      Answer(success, std::move(text));
    }
  }

 private:
  void Answer(bool success, std::string text) {
    CefPostTask(TID_UI, base::BindOnce([](std::function<void(bool, std::string)> f, bool ok,
                                          std::string text) { f(ok, std::move(text)); },
                                       std::exchange(answered_, nullptr), success, std::move(text)));
  }

  std::function<void(bool, std::string)> answered_;
  std::map<int, std::pair<bool, std::string>> early_;  // by message, until Await
  int message_id_ = 0;
  IMPLEMENT_REFCOUNTING(DevToolsReply);
};

// Whether the page's focused element takes typing (a text input, a text area,
// editable content, or a frame, whose inside the page can't see), for Paste and
// Go, which pastes there as the Mac's does in a page's field.
constexpr char kPageTyping[] =
    "(()=>{let e=document.activeElement;"
    "while(e&&e.shadowRoot&&e.shadowRoot.activeElement)e=e.shadowRoot.activeElement;"
    "if(!e||e===document.body&&!e.isContentEditable)return false;"
    "if(e.isContentEditable||e.tagName==='TEXTAREA'||e.tagName==='IFRAME'||e.tagName==='FRAME')return true;"
    "if(e.tagName!=='INPUT')return false;"
    "return !['button','checkbox','color','file','hidden','image','radio','range','reset','submit']"
    ".includes(String(e.type).toLowerCase())})()";

// Keeps the identifiers of the lists' scripts the engine added for a page
// (Page.addScriptToEvaluateOnNewDocument), so the next page's can replace them.
// In the website check named "hidden", it then has the page itself report whether
// an element EasyList hides is hidden, in its title.
class PageFilterAdded : public CefDevToolsMessageObserver {
 public:
  explicit PageFilterAdded(bool probe) : probe_(probe) {}
  void Await(int message_id) { awaiting_.push_back(message_id); }
  std::vector<std::string> TakeIdentifiers() { return std::exchange(identifiers_, {}); }
  void OnDevToolsMethodResult(CefRefPtr<CefBrowser> browser, int message_id, bool success,
                              const void* result, size_t result_size) override {
    const auto awaited = std::find(awaiting_.begin(), awaiting_.end(), message_id);
    if (awaited == awaiting_.end()) return;
    awaiting_.erase(awaited);
    if (!success) {
      LOG(WARNING) << "argocore: the engine refused the page filter: "
                   << std::string(static_cast<const char*>(result), result_size).substr(0, 200);
      return;
    }
    CefRefPtr<CefValue> value = CefParseJSON(result, result_size, JSON_PARSER_RFC);
    if (value && value->GetType() == VTYPE_DICTIONARY) {
      const std::string identifier = value->GetDictionary()->GetString("identifier").ToString();
      if (!identifier.empty()) identifiers_.push_back(identifier);
    }
    if (!probe_) return;
    LOG(WARNING) << "check: page filter added";
    // The page's own world sees the stylesheet Argo's world adopted.
    browser->GetMainFrame()->ExecuteJavaScript(
        "(()=>{const d=document.createElement('div');d.className='ad_banner';d.textContent='ad';"
        "document.body.appendChild(d);let n=0;const t=setInterval(()=>{const v=getComputedStyle(d).display;"
        "if(v==='none'||++n>15){clearInterval(t);document.title='hidden '+v;}},100);})()",
        "", 0);
  }

 private:
  bool probe_;
  std::vector<int> awaiting_;
  std::vector<std::string> identifiers_;
  IMPLEMENT_REFCOUNTING(PageFilterAdded);
};

// Fetches the search engine's suggestions for what was typed, without cookies
// (no UR_FLAG_ALLOW_STORED_CREDENTIALS): the request says nothing about who is
// typing beyond the text itself.
class SuggestFetch : public CefURLRequestClient {
 public:
  SuggestFetch(CefRefPtr<BrowserWindow> window, std::string query)
      : window_(std::move(window)), query_(std::move(query)) {}

  void OnRequestComplete(CefRefPtr<CefURLRequest> request) override {
    if (request->GetRequestStatus() == UR_CANCELED) return;  // a newer one asks
    CefRefPtr<CefResponse> response = request->GetResponse();
    const bool answered = request->GetRequestStatus() == UR_SUCCESS && response &&
                          response->GetStatus() == 200 && !too_big_;
    window_->SearchSuggestionsAnswered(query_, answered ? &body_ : nullptr);
  }

  void OnDownloadData(CefRefPtr<CefURLRequest> request, const void* data, size_t length) override {
    if (too_big_) return;
    if (body_.size() + length > (256 << 10)) {
      too_big_ = true;
      body_.clear();
      return;
    }
    body_.append(static_cast<const char*>(data), length);
  }

  void OnUploadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
  void OnDownloadProgress(CefRefPtr<CefURLRequest>, int64_t, int64_t) override {}
  bool GetAuthCredentials(bool, const CefString&, int, const CefString&, const CefString&,
                          CefRefPtr<CefAuthCallback>) override {
    return false;
  }

 private:
  CefRefPtr<BrowserWindow> window_;
  std::string query_;
  std::string body_;
  bool too_big_ = false;
  IMPLEMENT_REFCOUNTING(SuggestFetch);
};

// The open windows, for BlockerReloaded.
std::vector<BrowserWindow*>& OpenWindows() {
  static std::vector<BrowserWindow*> windows;
  return windows;
}

std::string BarRowText(const core::BarRow& row) {
  return row.subtitle.empty() || row.subtitle == row.title ? row.title : row.title + "  \xC2\xB7  " + row.subtitle;
}

// UTF-16 length, which CefTextfield's ranges count in.
uint32_t FieldLength(const std::string& utf8) {
  return static_cast<uint32_t>(CefString(utf8).ToString16().size());
}

bool StartsWithIgnoringCase(const std::string& text, const std::string& prefix) {
  if (prefix.size() > text.size()) return false;
  for (size_t i = 0; i < prefix.size(); ++i) {
    if (std::tolower(static_cast<unsigned char>(text[i])) != std::tolower(static_cast<unsigned char>(prefix[i])))
      return false;
  }
  return true;
}

// Windows virtual-key codes, which CEF uses on every platform.
constexpr int kKeyReturn = 0x0D;
constexpr int kKeyEscape = 0x1B;
constexpr int kKeyBackspace = 0x08;
constexpr int kKeyDelete = 0x2E;
constexpr int kKeyLeft = 0x25;
constexpr int kKeyUp = 0x26;
constexpr int kKeyRight = 0x27;
constexpr int kKeyDown = 0x28;
constexpr int kKeyF3 = 0x72;
constexpr int kKeyBacktick = 0xC0;  // VK_OEM_3, the ` and ~ key on US keyboards
constexpr int kKeyShift = 0x10;
constexpr int kKeyControl = 0x11;
// The tab switcher's cards, by button id.
constexpr int kSwitcherCardId = 5000;

// The ids the window's own accelerators go by: this and the place in Shortcuts(), above every Command.
constexpr int kShortcutIds = 10000;
// The rows of Back's and Forward's menu, above the pop-ups menu's.
constexpr int kHistoryCommand = 2000;

// Button symbols are ordinary Unicode that Windows' own fonts cover (Segoe UI
// and Segoe UI Symbol), so they never show as missing-glyph boxes.
std::string BackIcon() { return "\xE2\x86\x90"; }    // ← U+2190
std::string ForwardIcon() { return "\xE2\x86\x92"; } // → U+2192
std::string ReloadIcon() { return "\xE2\x86\xBB"; }  // ↻ U+21BB
std::string StopIcon() { return "\xC3\x97"; }         // × U+00D7
std::string CloseIcon() { return "\xC3\x97"; }        // × U+00D7
// A muted tab's mark, the Mac's speaker.slash: the muted speaker emoji (U+1F507), as
// Windows' icon fonts draw as boxes in Argo's controls.
std::string MutedGlyph() { return "\xF0\x9F\x94\x87"; }
// The find bar's, as ordinary Unicode like the buttons above: Windows' icon fonts
// aren't on every Windows (the build's Windows Server draws them as boxes).
std::string ChevronUpGlyph() { return "\xE2\x86\x91"; }    // ↑ U+2191
std::string ChevronDownGlyph() { return "\xE2\x86\x93"; }  // ↓ U+2193

// A new folder's id, a random UUID as sidebar.json's ids are.
// ARGO_TIDY_FAKE_MODEL=1 in the website check, honoured only there.
bool FakeModel() {
  const char* value = std::getenv("ARGO_TIDY_FAKE_MODEL");
  return value && std::string(value) == "1";
}

// Instant Links' row while it works, as Arc words it.
std::string InstantLinksSearching() { return "Searching the web for you\xE2\x80\xA6"; }

std::string NewItemId() {
  static std::mt19937_64 random{std::random_device{}()};
  const uint64_t high = (random() & ~0xF000ULL) | 0x4000ULL;
  const uint64_t low = (random() & ~(0xC000ULL << 48)) | (0x8000ULL << 48);
  char text[37];
  std::snprintf(text, sizeof(text), "%08X-%04X-%04X-%04X-%012llX", static_cast<unsigned>(high >> 32),
                static_cast<unsigned>((high >> 16) & 0xFFFF), static_cast<unsigned>(high & 0xFFFF),
                static_cast<unsigned>(low >> 48), static_cast<unsigned long long>(low & 0xFFFFFFFFFFFFULL));
  return text;
}

std::string NewStartPage() {
  static std::mt19937 random{std::random_device{}()};
  const std::time_t now = std::time(nullptr);
  std::tm local{};
#if defined(_WIN32)
  localtime_s(&local, &now);
#else
  localtime_r(&now, &local);
#endif
  return core::StartPageUrl(core::Greeting(local.tm_hour, random()));
}

std::string ShownAddress(const std::string& url) {
  return core::IsBuiltInPage(url) || url == "about:blank" ? std::string() : url;
}

}  // namespace

// In the build's website check, notes each step in argo.log.
#define CHECK_TRACE(msg) \
  do {                     \
    if (checking_) LOG(WARNING) << "check: " << msg; \
  } while (false)
#define CHECK_TRACE_OF(window, msg) \
  do {                     \
    if ((window)->checking_) LOG(WARNING) << "check: " << msg; \
  } while (false)

// static
std::string BrowserWindow::NewSettingsToken() {
  // Random for each window, so no address made elsewhere can change a setting.
  static std::mt19937_64 random{std::random_device{}()};
  char text[33];
  std::snprintf(text, sizeof(text), "%016llx%016llx", static_cast<unsigned long long>(random()),
                static_cast<unsigned long long>(random()));
  return text;
}

// static
void BrowserWindow::Open(const std::string& first, const std::string& check_file, const std::string& space,
                         const core::WindowPlace* restored) {
  CEF_REQUIRE_UI_THREAD();
  CefRefPtr<BrowserWindow> window = new BrowserWindow(first, check_file);
  window->wanted_space_ = restored ? restored->space : space;
  window->window_id_ = restored && !restored->id.empty() ? restored->id : NewItemId();
  if (restored) window->restored_ = *restored;
  CefWindow::CreateTopLevelWindow(window);
}

namespace {
int PrimaryHeight() {
  CefRefPtr<CefDisplay> primary = CefDisplay::GetPrimaryDisplay();
  return primary ? primary->GetBounds().height : 0;
}
bool g_quitting = false;
bool g_front_at_launch = false;  // while launch opens the window that comes up in front
unsigned long long g_activations = 0;
}  // namespace

// static
void BrowserWindow::OpenAtLaunch(const std::string& first, const std::string& check_file) {
  CEF_REQUIRE_UI_THREAD();
  // Lookout's press: the window whose page has a link under the pointer starts it.
  WatchPointerPresses([] {
    for (BrowserWindow* window : OpenWindows()) window->LookoutPress();
  });
  WatchSidebar();
  WatchRightPresses([](const CefPoint& at) {
    for (BrowserWindow* window : OpenWindows()) {
      for (const bool forward : {false, true}) {
        const CefRefPtr<CefLabelButton> button = forward ? window->forward_ : window->back_;
        if (!button || button->GetState() != CEF_BUTTON_STATE_HOVERED) continue;
        // Outside the hook, which a menu would hold up.
        CefPostTask(TID_UI, base::BindOnce(&BrowserWindow::ShowHistoryMenu, CefRefPtr<BrowserWindow>(window), forward));
        return true;
      }
      if (window->SidebarRightPress(at)) return true;
    }
    return false;
  });
  // The command bar's scopes: Tab in the address field of the window in front.
  WatchTabKey([] {
    for (BrowserWindow* window : OpenWindows()) {
      if (window->window_ && window->window_->IsActive()) return window->BarTakesTab();
    }
    return false;
  });
  SleepTabsLater(!check_file.empty());
  // Windows' own light or dark, or the website check's.
  const char* test_dark = check_file.empty() ? nullptr : std::getenv("ARGO_TEST_DARK");
  core::SetSystemDark(test_dark ? std::string_view(test_dark) == "1" : WindowsAppsDark());
  core::EnsureSidebar();  // the first space keeps its id from here
  std::vector<std::string> spaces;
  for (const core::SpaceInfo& space : core::LoadSpaces()) spaces.push_back(space.id);
  const std::vector<core::WindowPlace> windows = core::WindowsToRestore(spaces, PrimaryHeight());
  if (!check_file.empty()) LOG(WARNING) << "check: restoring " << windows.size() << " windows";
  // The ones behind first; the first one last, so it comes up in front.
  for (size_t i = windows.size(); i-- > 1;) Open(std::string(), std::string(), std::string(), &windows[i]);
  g_front_at_launch = true;
  Open(first, check_file, std::string(), &windows.front());
  g_front_at_launch = false;
  // A fresh install's welcome, once the window behind it is up. A website check asks for it, so many seconds in.
  const char* test_welcome = check_file.empty() ? "" : std::getenv("ARGO_TEST_WELCOME");
  if (test_welcome && core::WelcomeDue()) {
    const int64_t delay = check_file.empty() ? 600 : 1000 * std::atoi(test_welcome);
    CefPostDelayedTask(TID_UI, base::BindOnce([] {
      if (!OpenWindows().empty()) OpenWindows().back()->OpenWelcome();
    }), delay);
  }
}

// static
void BrowserWindow::OpenIncognito(bool checking, const std::string& url) {
  CEF_REQUIRE_UI_THREAD();
  CefRefPtr<BrowserWindow> window = new BrowserWindow(url, std::string());
  window->incognito_ = true;
  window->own_space_ = true;
  window->checking_ = checking;
  window->request_filter_->set_trace(checking);
  // A space of its own that sidebar.json never has, so no other window takes it.
  window->window_id_ = NewItemId();
  window->space_ = "incognito:" + window->window_id_;
  CefWindow::CreateTopLevelWindow(window);
}

// static
void BrowserWindow::OpenStronghold(bool checking) {
  CEF_REQUIRE_UI_THREAD();
  CefRefPtr<BrowserWindow> window = new BrowserWindow(std::string(), std::string());
  window->incognito_ = true;
  window->stronghold_ = true;
  window->own_space_ = true;
  window->checking_ = checking;
  window->request_filter_->set_trace(checking);
  window->window_id_ = NewItemId();
  window->space_ = "stronghold:" + window->window_id_;
  CefWindow::CreateTopLevelWindow(window);
}

core::IncognitoLook BrowserWindow::WindowLook() const {
  return stronghold_ ? core::StrongholdWindowLook() : core::IncognitoWindowLook();
}

// static
void BrowserWindow::OpenBlank(bool checking) {
  CEF_REQUIRE_UI_THREAD();
  CefRefPtr<BrowserWindow> window = new BrowserWindow(std::string(), std::string());
  window->blank_ = true;
  window->own_space_ = true;
  window->checking_ = checking;
  window->request_filter_->set_trace(checking);
  // A space of its own that sidebar.json never has, as an incognito window's; the profile is the person's own.
  window->window_id_ = NewItemId();
  window->space_ = "blank:" + window->window_id_;
  CefWindow::CreateTopLevelWindow(window);
}

// static
const std::vector<BrowserWindow*>& BrowserWindow::Windows() { return OpenWindows(); }

// static
bool BrowserWindow::AnyOpen() { return !OpenWindows().empty(); }

// static
std::string BrowserWindow::LastUsedSpace() {
  const BrowserWindow* last = nullptr;
  for (const BrowserWindow* window : OpenWindows()) {
    if (window->own_space_ || window->window_closing_ || window->space_.empty()) continue;
    if (!last || window->activated_ > last->activated_) last = window;
  }
  if (last) return last->space_;
  const std::vector<core::SpaceInfo> spaces = core::LoadSpaces();
  return spaces.empty() ? std::string() : spaces.front().id;
}

// static
BrowserWindow* BrowserWindow::LastInFront() {
  BrowserWindow* last = nullptr;
  for (BrowserWindow* window : OpenWindows()) {
    // One that is only opening hasn't been in front.
    if (window->window_closing_ || !window->window_ || !window->activated_) continue;
    if (!last || window->activated_ > last->activated_) last = window;
  }
  return last;
}

// static
CefRect BrowserWindow::ScreenOfLast() {
  BrowserWindow* last = LastInFront();
  // The website check's: a build machine has one screen, so part of it stands in for Argo's.
  if (const char* test = last && last->checking_ ? std::getenv("ARGO_TEST_SCREEN") : nullptr) {
    CefRect area;
    std::stringstream numbers(test);
    if (numbers >> area.x >> area.y >> area.width >> area.height) return area;
  }
  CefRefPtr<CefDisplay> display = last ? last->window_->GetDisplay() : nullptr;
  if (!display) display = CefDisplay::GetPrimaryDisplay();
  return display ? display->GetWorkArea() : CefRect(0, 0, 1920, 1080);
}

CefRect ScreenInFront() { return BrowserWindow::ScreenOfLast(); }

// static
void BrowserWindow::NoticeInFront(const std::string& text) {
  BrowserWindow* last = nullptr;
  for (BrowserWindow* window : OpenWindows()) {
    if (window->window_closing_ || !window->window_) continue;
    if (!last || window->activated_ > last->activated_) last = window;
  }
  if (last) last->ShowNotice(text);
}

// static
bool BrowserWindow::ActivateLastUsed() {
  BrowserWindow* last = nullptr;
  for (BrowserWindow* window : OpenWindows()) {
    if (window->window_closing_ || !window->window_) continue;
    if (!last || window->activated_ > last->activated_) last = window;
  }
  if (!last) return false;
  last->Activate();
  return true;
}

// static
void BrowserWindow::OpenInSpace(const std::string& url, const std::string& space, bool checking) {
  CEF_REQUIRE_UI_THREAD();
  BrowserWindow* target = nullptr;
  for (BrowserWindow* window : OpenWindows()) {
    if (window->own_space_ || window->window_closing_ || !window->window_) continue;
    if (window->space_ == space) target = window;
  }
  if (!target) {
    for (BrowserWindow* window : OpenWindows()) {
      if (!window->own_space_ && !window->window_closing_ && window->window_ && window->parked_.count(space)) {
        target = window;
        target->SwitchSpace(space);
      }
    }
  }
  if (!target) {
    // No window has the space: a new one on it, with the page.
    if (checking) LOG(WARNING) << "check: open in a new window on its space";
    Open(url.empty() ? std::string() : url, std::string(), space);
    return;
  }
  target->NewTab(url);
  target->Activate();
  CHECK_TRACE_OF(target, "opened from a little window: " << (url.empty() ? "the start page" : url.substr(0, 80)));
}

// static
void BrowserWindow::Quit() {
  CEF_REQUIRE_UI_THREAD();
  if (!g_quitting) SaveWindows();
  g_quitting = true;
  LittleWindow::CloseAll();
  const std::vector<BrowserWindow*> windows = OpenWindows();
  for (BrowserWindow* window : windows) {
    if (window->window_) window->window_->Close();
  }
}

void BrowserWindow::AskToQuit(std::function<void()> go) {
  bool downloading = false;
  for (const BrowserWindow* window : OpenWindows()) {
    for (const LiveDownload& d : window->live_downloads_) downloading |= d.state == core::DownloadState::kRunning;
  }
  const std::optional<core::PageQuestion> question = core::QuitQuestion(downloading);
  if (!question || !window_) {
    go();
    return;
  }
  if (quit_asked_) return;
  quit_asked_ = true;
  CHECK_TRACE("quit asks: " << question->title);
  AskSheet::Open(window_, *question, false, checking_,
                 [self = CefRefPtr<BrowserWindow>(this), go = std::move(go)](AskAnswer answer, const std::string&, const std::string&) {
                   self->quit_asked_ = false;
                   CHECK_TRACE_OF(self, "quit " << (answer == AskAnswer::kYes ? "agreed" : "called off"));
                   // Outside the sheet's own call: its window goes first.
                   if (answer == AskAnswer::kYes) {
                     CefPostTask(TID_UI, base::BindOnce([](std::function<void()> then) { then(); }, go));
                   }
                 });
}

// static
void BrowserWindow::SaveWindows(const BrowserWindow* leaving) {
  if (g_quitting) return;  // kept as they were when Quit began
  std::vector<BrowserWindow*> open;
  for (BrowserWindow* window : OpenWindows()) {
    if (window->window_ && !window->window_closing_ && window != leaving && !window->window_id_.empty() &&
        !window->own_space_) {
      open.push_back(window);
    }
  }
  // The last window closing on its own is kept, so Argo opens with it again; an
  // incognito window never is (the Mac's WindowPrefs.withoutIncognito).
  if (open.empty() && leaving && leaving->window_ && !leaving->own_space_) open.push_back(const_cast<BrowserWindow*>(leaving));
  if (open.empty()) return;
  std::stable_sort(open.begin(), open.end(), [](const BrowserWindow* a, const BrowserWindow* b) { return a->activated_ > b->activated_; });
  std::vector<core::WindowPlace> places;
  for (BrowserWindow* window : open) {
    core::WindowPlace place;
    place.id = window->window_id_;
    place.space = window->space_;
    CefRect bounds = window->last_bounds_;
    if (bounds.width <= 0 || bounds.height <= 0) bounds = window->window_->GetBounds();
    if (bounds.width > 0 && bounds.height > 0) place.frame = std::array<int, 4>{bounds.x, bounds.y, bounds.width, bounds.height};
    place.sidebar = window->sidebar_shown_;
    place.maximized = window->window_->IsMaximized();
    places.push_back(std::move(place));
  }
  const bool saved = core::SaveOpenWindows(places, PrimaryHeight());
  if (std::any_of(open.begin(), open.end(), [](const BrowserWindow* w) { return w->checking_; })) {
    LOG(WARNING) << "check: " << (saved ? "kept " : "couldn't keep ") << places.size() << " windows";
  }
}

void BrowserWindow::OnWindowBoundsChanged(CefRefPtr<CefWindow> window, const CefRect& new_bounds) {
  // Where it goes back to, and opens at next time: never the maximized or minimized frame.
  if (!window->IsMaximized() && !window->IsMinimized() && !window->IsFullscreen() && new_bounds.width > 0) {
    CHECK_TRACE("window is " << new_bounds.width << " by " << new_bounds.height);
    last_bounds_ = new_bounds;
  }
  AgentPill::Place(window);
  // Once the window has laid itself out at its new size: the command bar's list hangs from the field.
  CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self) {
    if (!self->window_ || self->window_closing_ || !self->sidebar_) return;
    self->PlaceBarRows();
    if (self->checking_) self->TraceSidebar();
    if (self->checking_ && self->bar_overlay_ && self->bar_overlay_->IsVisible()) {
      LOG(WARNING) << "check: command bar's list " << self->bar_overlay_->GetBounds().width << " wide under a field "
                   << self->address_->GetBounds().width << " wide";
    }
  }, CefRefPtr<BrowserWindow>(this)));
}

BrowserWindow* BrowserWindow::HolderOf(const std::string& space, bool shown_only) {
  for (BrowserWindow* window : OpenWindows()) {
    if (window == this || !window->window_ || window->window_closing_) continue;
    if (window->space_ == space || (!shown_only && window->parked_.count(space))) return window;
  }
  return nullptr;
}

void BrowserWindow::ReleaseParked(const std::string& space) {
  auto it = parked_.find(space);
  if (it == parked_.end()) return;
  // Its tabs are in sidebar.json as the window left the space; another window
  // shows them now, so the pages kept here close.
  for (const Tab& tab : it->second.tabs) {
    if (!tab.view) continue;
    if (CefRefPtr<CefBrowser> browser = tab.view->GetBrowser()) browser->GetHost()->CloseBrowser(true);
  }
  std::erase_if(it->second.tabs, [](const Tab& tab) { return !tab.view; });
  if (it->second.tabs.empty()) parked_.erase(it);
  // Pages still closing stay parked under a name no space has, until they've gone.
  if (auto left = parked_.find(space); left != parked_.end()) {
    Parked& closing = parked_["released:" + space];
    for (Tab& tab : left->second.tabs) closing.tabs.push_back(tab);
    parked_.erase(left);
  }
  CHECK_TRACE("space " << space << " goes to another window");
}

void BrowserWindow::OpenNewWindow() {
  // The first space no window shows, else a new one: a space shows in one window at a time.
  SaveTabs();
  std::vector<std::string> ids, shown;
  for (const core::SpaceInfo& space : core::LoadSpaces()) ids.push_back(space.id);
  for (BrowserWindow* window : OpenWindows()) {
    if (window->window_ && !window->window_closing_) shown.push_back(window->space_);
  }
  std::string space = core::FreeSpace(ids, shown).value_or(std::string());
  const bool made = space.empty();
  if (made) {
    space = core::AddSpace();
    if (space.empty()) {
      AlertSound();
      return;
    }
    SpacesChanged();
  } else if (BrowserWindow* holder = HolderOf(space, false)) {
    holder->ReleaseParked(space);
  }
  CHECK_TRACE("new window on space " << space << (made ? " (a new space)" : ""));
  Open(std::string(), std::string(), space);
}

void BrowserWindow::SpacesChanged() {
  // Every window's list and name; this window's last, so the bar searches with its space's engine.
  for (BrowserWindow* window : OpenWindows()) {
    if (window == this || !window->window_ || window->incognito_) continue;
    window->spaces_ = core::LoadSpaces();
    window->RefreshSpaceLabel();
  }
  if (incognito_) return;
  spaces_ = core::LoadSpaces();
  RefreshSpaceLabel();
}

void BrowserWindow::FavoritesReshaped() {
  for (BrowserWindow* window : OpenWindows()) {
    if (window != this && window->window_ && !window->window_closing_ && !window->own_space_) window->ReloadFavorites(false);
  }
  if (!own_space_) ReloadFavorites();
}

void BrowserWindow::Activate() {
  if (!window_) return;
  window_->Show();
  window_->Activate();
}

// ---- Window ----------------------------------------------------------------

void BrowserWindow::OnWindowCreated(CefRefPtr<CefWindow> window) {
  SetArgoIcon(window);
  window_ = window;
  OpenWindows().push_back(this);
  // With Max on, what Windows' on-device model can do now, once a run.
  static bool model_asked = false;
  if (!model_asked) {
    model_asked = true;
    const std::vector<core::SettingRow> rows = core::SettingsRows();
    if (std::any_of(rows.begin(), rows.end(),
                    [](const core::SettingRow& row) {
                      return (row.key == "askOnPage" || row.key == "tidyTabTitles" || row.key == "tidyDownloads" ||
                              row.key == "tidyTabs" || row.key == "instantLinks" ||
                              row.key == "fiveSecondPreviews") &&
                             row.value == "1";
                    })) {
      ModelBridge::Refresh([self = CefRefPtr<BrowserWindow>(this)]() {
        if (self->checking_) LOG(WARNING) << "check: model: state " << ModelBridge::State().state;
        RefreshSettingsPages();
      });
    }
  }
  window->SetTitle("Argo");
  MakeAsks();
  TakeIncognitoLook();
  ThemeFields(window, true);

  CefBoxLayoutSettings row;
  row.horizontal = true;
  CefRefPtr<CefBoxLayout> layout = window->SetToBoxLayout(row);

  BuildSidebar();
  window->AddChildView(sidebar_);
  PaintSidebar();

  // The page's side: the toolbar, while it is above the page, and the page.
  page_side_ = CefPanel::CreatePanel(this);
  CefBoxLayoutSettings page_column;
  page_column.horizontal = false;
  CefRefPtr<CefBoxLayout> page_layout = page_side_->SetToBoxLayout(page_column);
  toolbar_ = CefPanel::CreatePanel(this);
  ToolbarRow(toolbar_);
  toolbar_->SetVisible(false);
  page_side_->AddChildView(toolbar_);
  content_ = CefPanel::CreatePanel(this);  // its size changes come to OnLayoutChanged
  LayoutContent();
  page_side_->AddChildView(content_);
  page_layout->SetFlexForView(content_, 1);
  window->AddChildView(page_side_);
  layout->SetFlexForView(page_side_, 1);
  BuildFindBar();
  // Before there are tabs, folders or bar rows, which colour themselves.
  CollectControls(tidy_row_);
  CollectControls(instant_row_);
  CollectControls(sidebar_);
  CollectControls(find_panel_);
  PlaceSidebar();
  toolbar_on_ = core::SettingOn("showToolbar");
  toolbar_hides_ = core::SettingOn("autoHideToolbar");
  PlaceToolbar();

  SetShortcuts();
  WatchCountdowns();

  if (blank_) {
    // Its own sidebar ("This Window"), kept nowhere, with the person's own profile: the start page. The other
    // spaces are only for the bar, which moves the window's tabs to one.
    core::EnsureSidebar();
    spaces_ = core::LoadSpaces();
    RefreshSpaceLabel();
    window->SetTitle("Argo");
    sidebar_->SetVisible(true);
    NewTab(std::string());
    CenterInFront(window, CefSize(kWindowWidth, kWindowHeight));
    window->Show();
    activated_ = ++g_activations;
    BringOutToolbar();
    address_->RequestFocus();
    CHECK_TRACE("blank window opened, " << core::BlankWindowLook().title << ", look " << core::BlankWindowLook().sidebar);
    return;
  }
  if (incognito_) {
    // Its own space only, kept nowhere: the start page, in the Mac's incognito look.
    const core::IncognitoLook look = WindowLook();
    RefreshSpaceLabel();
    window->SetTitle(look.title);
    sidebar_->SetVisible(true);
    NewTab(first_);
    CenterInFront(window, CefSize(kWindowWidth, kWindowHeight));
    window->Show();
    activated_ = ++g_activations;
    BringOutToolbar();
    address_->RequestFocus();
    CHECK_TRACE((stronghold_ ? "stronghold" : "incognito") << " window opened, look " << look.sidebar << ", text "
                                                           << look.ink);
    return;
  }
  // The tabs from last time (the first space's), then the page Argo was asked to
  // open; the start page only when there is neither.
  core::EnsureSidebar();  // the first space keeps its id from here
  core::ShapeFavorites();  // shared or per space, as settings.json says (the Mac does this at load)
  expanded_ = core::LoadExpandedFolders();
  spaces_ = core::LoadSpaces();
  if (!spaces_.empty()) space_ = spaces_.front().id;
  for (const core::SpaceInfo& space : spaces_) {
    if (space.id == wanted_space_) space_ = space.id;  // New Window's space
  }
  const bool first_window = OpenWindows().size() == 1;
  RefreshSpaceLabel();
  // Hidden last time (Ctrl+S): it stays hidden, and shows only while it's in use.
  // A window reopened at launch has the sidebar as that window had it.
  sidebar_shown_ = restored_ ? restored_->sidebar : core::SidebarShown();
  sidebar_->SetVisible(sidebar_shown_);
  CHECK_TRACE("sidebar " << (sidebar_shown_ ? "shown" : "hidden") << " at launch, " << SidebarWide() << " wide");
  ArchiveUnusedTabs(first_window);
  const std::optional<int> restored = RestoreTabs();
  CHECK_TRACE("window created, " << tabs_.size() << " tabs restored, first tab for '" << first_ << "'");
  // The website check's Today tabs ("|" between them), opened before its own page.
  if (const char* more = checking_ ? std::getenv("ARGO_TEST_TABS") : nullptr) {
    std::stringstream urls(more);
    for (std::string url; std::getline(urls, url, '|');) {
      if (!url.empty()) OpenTab(url);
    }
  }
  // Settings > "Start on a new tab": the front window, when Argo wasn't opened for a page.
  const bool start_new = g_front_at_launch && first_.empty() && core::SettingOn("startOnNewTab");
  if (start_new) CHECK_TRACE("starts on a new tab");
  if (restored && first_.empty() && !start_new) {
    ShowTab(*restored);
  } else {
    NewTab(first_);
  }
  CenterInFront(window, CefSize(kWindowWidth, kWindowHeight));
  // A window reopened at launch goes where it was, while enough of it is on a screen.
  bool placed = false;
  if (restored_ && restored_->frame) {
    const auto [x, y, width, height] = *restored_->frame;
    const CefRect frame(x, y, width, height);
    CefRefPtr<CefDisplay> display = CefDisplay::GetDisplayMatchingBounds(frame, false);
    if (display) {
      const CefRect area = display->GetWorkArea();
      if (core::FrameShows({x, y}, width, height, {area.x, area.y}, area.width, area.height)) {
        window->SetBounds(frame);
        last_bounds_ = frame;
        placed = true;
      }
    }
    CHECK_TRACE("window placed " << (placed ? "where it was" : "in the middle, its place is off screen"));
  }
  // A window after the first goes down and right of the one in front.
  for (BrowserWindow* other : OpenWindows()) {
    if (placed || restored_) break;
    // Not IsActive: Argo's menu, closing, can have the focus still.
    if (other == this || other != LastInFront()) continue;
    if (other->window_->IsMaximized() || other->window_->IsMinimized() || other->window_->IsFullscreen()) break;
    const CefRect from = other->window_->GetBounds();
    CefRefPtr<CefDisplay> display = other->window_->GetDisplay();
    if (!display) break;
    const CefRect area = display->GetWorkArea();
    const core::WindowSpot spot = core::CascadedSpot({from.x, from.y}, from.width, from.height, {area.x, area.y},
                                                     area.width, area.height);
    window->SetBounds(CefRect(spot.x, spot.y, from.width, from.height));
  }
  window->Show();
  if (restored_ && restored_->maximized) window->Maximize();
  activated_ = ++g_activations;
  SaveWindows();
  ArchiveUnusedTabsLater();
  LiveFoldersLater();
  if (const Tab* tab = ShownTab(); tab && core::IsStartPage(tab->url)) {
    BringOutToolbar();
    address_->RequestFocus();
  }
}

void BrowserWindow::OnWindowDestroyed(CefRefPtr<CefWindow> window) {
  std::erase(OpenWindows(), this);
  // Argo ends with its last window, and a panel open beside it isn't what was closed.
  if (OpenWindows().empty()) {
    BoostWindow::CloseOpen();
    AboutWindow::CloseOpen();
  }
  // The last incognito window takes its profile with it: the next starts empty.
  if (incognito_ && !stronghold_ && std::none_of(OpenWindows().begin(), OpenWindows().end(), [](const BrowserWindow* w) {
        return w->incognito_ && !w->stronghold_;
      })) {
    ReleaseIncognitoContext();
  }
  // And the last Stronghold window takes Stronghold's.
  if (stronghold_ && std::none_of(OpenWindows().begin(), OpenWindows().end(),
                                  [](const BrowserWindow* w) { return w->stronghold_; })) {
    ReleaseStrongholdContext();
  }
  // Counts by type only: what was stopped, never where it was going.
  LOG(WARNING) << "blocker: " << request_filter_->Summary();
  RequestFilter::KeepSavings();
  if (asks_) asks_->Close();
  request_filter_->set_link_clicked(nullptr);
  full_screen_hint_.Forget();
  drop_line_ = nullptr;
  tab_toast_.Forget();
  AgentPill::Forget(window);
  if (lens_) {
    if (lens_->page) lens_->page->Detach();
    lens_.reset();
  }
  if (proof_) {
    proof_->Close();
    proof_ = nullptr;
  }
  proof_worlds_.clear();
  if (window_ && ProofInstruction::OpenOver(window_)) ProofInstruction::CloseOpen();
  if (speak_) {
    if (speak_->page) speak_->page->Detach();
    if (speak_->process) speak_->process->Kill();
    speak_.reset();
  }
  peeks_.clear();
  window_ = nullptr;
  sidebar_ = nullptr;
  tab_scroll_ = nullptr;
  tab_side_ = tab_clip_ = tab_bar_ = nullptr;
  tab_thumb_ = nullptr;
  thumb_painted_ = {};
  tab_list_ = nullptr;
  tab_divider_ = nullptr;
  tidy_row_ = nullptr;
  tidy_ = nullptr;
  playing_panel_ = nullptr;
  playing_cards_.clear();
  playing_.clear();
  instant_row_ = nullptr;
  space_row_ = new_tab_row_ = nullptr;
  instant_label_ = nullptr;
  content_ = page_side_ = toolbar_ = toolbar_float_ = nav_ = nav_gap_ = bar_edge_ = bar_ground_ = nullptr;
  toolbar_overlay_ = bar_overlay_ = nullptr;
  address_ = nullptr;
  back_ = forward_ = reload_ = popups_ = menu_ = new_tab_ = nullptr;
  space_label_ = space_heading_ = space_note_ = space_note_more_ = space_confirm_ = space_cancel_ = nullptr;
  space_panel_ = nullptr;
  notice_ = nullptr;
  notice_lines_.clear();
  find_panel_ = nullptr;
  find_overlay_ = nullptr;
  preview_overlay_ = nullptr;
  folder_preview_ = FolderPreview();
  app_menu_ = AppMenuCard();
  switcher_.reset();
  preview_view_ = nullptr;
  find_field_ = nullptr;
  find_count_ = find_previous_ = find_next_ = find_close_ = nullptr;
  find_browser_ = nullptr;
  downloads_panel_ = download_list_ = nullptr;
  downloads_close_ = nullptr;
  download_rows_.clear();
  live_downloads_.clear();
  space_name_ = space_icon_ = space_profile_name_ = nullptr;
  space_swatches_ = nullptr;
  space_profile_ = nullptr;
  space_symbols_ = nullptr;
  space_picture_ = nullptr;
  symbol_buttons_.clear();
  retiring_.clear();
  asking_.clear();
  swatch_buttons_.clear();
  tabs_.clear();
  splits_.clear();
  groups_.clear();
  parked_.clear();
  // Argo ends with its last window, unless a Little Window is still open.
  if (OpenWindows().empty() && LittleWindow::Count() == 0) CefQuitMessageLoop();
}

bool BrowserWindow::CanClose(CefRefPtr<CefWindow> window) {
  // Its last window closing ends Argo, so it asks what Quit asks.
  if (!window_closing_ && !g_quitting && !quit_agreed_ && OpenWindows().size() == 1 && LittleWindow::Count() == 0) {
    bool now = false;
    auto asked = std::make_shared<bool>(false);
    AskToQuit([self = CefRefPtr<BrowserWindow>(this), &now, asked] {
      if (!*asked) {
        now = true;
        return;
      }
      self->quit_agreed_ = true;
      if (self->window_) self->window_->Close();
    });
    *asked = true;
    if (!now) return false;
  }
  // Each page gets its chance to ask "leave this page?". The window closes once
  // every browser has gone: OnBeforeClose closes it again then.
  CHECK_TRACE("window closes, " << tabs_.size() << " tabs");
  if (!window_closing_) {
    SaveTabs();  // when each tab was last shown
    // Closed on its own, it isn't reopened, unless it's the last; Quit keeps them all.
    SaveWindows(this);
  }
  window_closing_ = true;
  core::SaveHistory();  // titles that came after their visits
  bool all_closed = true;
  auto try_close = [&](const Tab& tab) {
    if (!tab.view) return;
    if (CefRefPtr<CefBrowser> browser = tab.view->GetBrowser()) {
      if (!browser->GetHost()->TryCloseBrowser()) all_closed = false;
    }
  };
  for (const Tab& tab : tabs_) try_close(tab);
  for (const auto& [space, parked] : parked_) {
    for (const Tab& tab : parked.tabs) try_close(tab);
  }
  // A page may close at once and bring its own call here, inside this one: that call's yes stands.
  if (all_closed) window_going_ = true;
  return all_closed;
}

bool BrowserWindow::OnPreKeyEvent(CefRefPtr<CefBrowser> browser, const CefKeyEvent& event,
                                  CefEventHandle os_event, bool* is_keyboard_shortcut) {
  if (event.type != KEYEVENT_RAWKEYDOWN || !window_ || IsAgentKey(os_event)) return false;
  CHECK_TRACE("page key " << event.windows_key_code << " modifiers " << event.modifiers);
  if (SpeakTakesKey(event, browser)) return true;
  if (LensTakesKey(event)) return true;
  if (event.windows_key_code == kKeyEscape && !picks_.empty()) {
    ClearPicks();
    return true;
  }
  if (event.windows_key_code == kKeyEscape && full_screen_browser_ && browser->GetIdentifier() == full_screen_browser_) {
    // Esc leaves full screen before the page sees it, so no page can keep it.
    LeavePageFullScreen(true);
    return true;
  }
  // The open switcher takes every key but its own (Tab and `, or the person's, which come back as its shortcuts, and the modifiers):
  // it reads Escape, Enter and the arrows itself.
  if (switcher_ && event.windows_key_code != kKeyControl && event.windows_key_code != kKeyShift) {
    const auto steps = [&](const Shortcut& s) {
      return s.key == event.windows_key_code && s.command >= kCommandNextRecentTab &&
             s.command <= kCommandPreviousRecentTabAllSpaces;
    };
    if (std::none_of(Shortcuts().begin(), Shortcuts().end(), steps)) return true;
  }
  return PageShortcut(browser, event, false);
}

bool BrowserWindow::PageShortcut(CefRefPtr<CefBrowser> browser, const CefKeyEvent& event, bool after_page) {
  const bool shift = event.modifiers & EVENTFLAG_SHIFT_DOWN;
  const bool ctrl = event.modifiers & EVENTFLAG_CONTROL_DOWN;
  const bool alt = event.modifiers & EVENTFLAG_ALT_DOWN;
  for (size_t i = 0; i < Shortcuts().size(); ++i) {
    const Shortcut shortcut = Shortcuts()[i];
    if (shortcut.key != event.windows_key_code || shortcut.shift != shift || shortcut.ctrl != ctrl ||
        shortcut.alt != alt) {
      continue;
    }
    if (shortcut.websites != after_page) return false;
    CHECK_TRACE("page key for " << shortcut.id << (after_page ? ", left by the page" : ""));
    // AltGr+N types a character on some keyboards (ń), which Windows sends as Ctrl+Alt+N; so do AltGr+V and the digits
    // (AltGr+7 is { on a German keyboard), which Move Tab to Space shares.
    if (AltGrShared(shortcut) && ((event.modifiers & EVENTFLAG_ALTGR_DOWN) || AltGrDown())) return false;
    if (shortcut.command == kCommandPasteAndGo) {
      PasteAndGoFromPage(browser);
      return true;
    }
    return OnAccelerator(window_, kShortcutIds + static_cast<int>(i));
  }
  return false;
}

void BrowserWindow::SetShortcuts() {
  if (!window_) return;
  window_->RemoveAllAccelerators();
  // high_priority: before the focused view, a page too, so keys that websites have first can't have it: the page gets
  // those, and OnKeyEvent what it leaves. The others with a low priority come through OnPreKeyEvent in a page.
  // Paste and Go waits for the field with the keys, which pastes with it, and Ctrl+Y for the field's own Redo.
  // Each shortcut has an id of its own: CEF keeps only the last keys given for one, and some commands have several.
  const std::vector<Shortcut>& shortcuts = Shortcuts();
  for (size_t i = 0; i < shortcuts.size(); ++i) {
    const Shortcut& s = shortcuts[i];
    const bool redo = s.key == 'Y' && s.ctrl && !s.shift && !s.alt;
    window_->SetAccelerator(kShortcutIds + static_cast<int>(i), s.key, s.shift, s.ctrl, s.alt,
                            !s.websites && s.command != kCommandPasteAndGo && !AltGrShared(s) && !redo);
  }
}

bool BrowserWindow::OnAccelerator(CefRefPtr<CefWindow> window, int command_id) {
  if (command_id >= kShortcutIds) {
    const size_t at = static_cast<size_t>(command_id - kShortcutIds);
    if (at >= Shortcuts().size()) return false;
    const Shortcut shortcut = Shortcuts()[at];
    if (!shortcut.command) {
      RunCommand(shortcut.id);  // one of the bar's, given keys in Settings
      return true;
    }
    command_id = shortcut.command;
  }
  CefRefPtr<CefBrowser> browser = ShownBrowser();
  // A Peek in front takes the commands for the page in front of the person.
  if (Peek* peek = ShownPeek(); peek && peek->view->GetBrowser()) {
    CefRefPtr<CefBrowser> page = peek->view->GetBrowser();
    switch (command_id) {
      case kCommandCloseTab: ClosePeek(peek->tab); return true;
      case kCommandExpandPeek: ExpandPeek(peek->tab); return true;
      case kCommandReload: page->Reload(); return true;
      case kCommandStopLoading: page->StopLoad(); return true;
      case kCommandBack: page->GoBack(); return true;
      case kCommandForward: page->GoForward(); return true;
      default: break;
    }
  }
  switch (command_id) {
    case kCommandExpandPeek:
      return false;  // no Peek in front: the page has its Ctrl+O
    case kCommandNewTab:
      NewTab(std::string());
      return true;
    case kCommandCloseTab:
      if (!ClosePicked() && shown_) CloseTab(shown_);
      return true;
    case kCommandFocusAddress:
      BringOutAddress();
      address_->RequestFocus();
      address_->SelectAll(false);
      return true;
    case kCommandReload:
      if (browser) browser->Reload();
      return true;
    case kCommandStopLoading:
      // Ctrl+. takes over from an agent at work, as on the Mac.
      if (!TakeOverFromAgent()) StopLoading();
      return true;
    case kCommandDevTools:
      if (browser) RunDevTools(browser, DevToolsCommand::kToggle, checking_);
      return true;
    case kCommandJsConsole:
      if (browser) RunDevTools(browser, DevToolsCommand::kConsole, checking_);
      return true;
    case kCommandInspectElement:
      if (browser) RunDevTools(browser, DevToolsCommand::kInspect, checking_);
      return true;
    case kCommandBack:
      if (browser) GoBack(browser);
      return true;
    case kCommandForward:
      if (browser) browser->GoForward();
      return true;
    case kCommandNextTab:
      ShowNeighbourTab(1);
      return true;
    case kCommandPreviousTab:
      ShowNeighbourTab(-1);
      return true;
    case kCommandNextRecentTab:
      ShowRecentTab(1);
      return true;
    case kCommandPreviousRecentTab:
      ShowRecentTab(-1);
      return true;
    case kCommandNextRecentTabAllSpaces:
      ShowRecentTabAllSpaces(1);
      return true;
    case kCommandPreviousRecentTabAllSpaces:
      ShowRecentTabAllSpaces(-1);
      return true;
    case kCommandReopenClosedTab:
      RunCommand("reopenClosedTab");
      return true;
    case kCommandFind:
      ShowFindBar();
      return true;
    case kCommandFindNext:
      FindNext(true);
      return true;
    case kCommandFindPrevious:
      FindNext(false);
      return true;
    case kCommandZoomIn:
      Zoom(core::ZoomStep::kIn);
      return true;
    case kCommandZoomOut:
      Zoom(core::ZoomStep::kOut);
      return true;
    case kCommandResetZoom:
      Zoom(core::ZoomStep::kReset);
      return true;
    case kCommandViewDownloads:
      ShowDownloads(!downloads_open_);
      return true;
    case kCommandNextSpace:
      StepSpace(1);
      return true;
    case kCommandPreviousSpace:
      StepSpace(-1);
      return true;
    case kCommandCopyURL:
      RunCommand("copyURL");
      return true;
    case kCommandSettings:
      RunCommand("settings");
      return true;
    case kCommandNewWindow:
      RunCommand("newWindow");
      return true;
    case kCommandNewIncognitoWindow:
      RunCommand("newIncognitoWindow");
      return true;
    case kCommandNewLittleWindow:
      RunCommand("newLittleWindow");
      return true;
    case kCommandCloseWindow:
      RunCommand("closeWindow");
      return true;
    case kCommandAddSplitView:
      RunCommand("addSplitView");
      return true;
    case kCommandCloseSplitPane:
      RunCommand("closeSplitPane");
      return true;
    case kCommandCopyURLMarkdown:
      RunCommand("copyURLMarkdown");
      return true;
    case kCommandToggleSidebar:
      ToggleSidebar();
      return true;
    case kCommandSavePageAs:
      SavePageAs();
      return true;
    case kCommandViewHistory:
      RunCommand("viewArchive");
      return true;
    case kCommandOpenLibrary:
      RunCommand("openLibrary");
      return true;
    case kCommandToggleDeveloperMode:
      RunCommand("toggleDeveloperMode");
      return true;
    case kCommandCapturePage:
      RunCommand("capturePage");
      return true;
    case kCommandSiteControls:
      RunCommand("siteControls");
      return true;
    case kCommandProofCheck:
      RunCommand("proofCheck");
      return true;
    case kCommandMenu:
      ShowAppMenu();
      return true;
    case kCommandPrint:
      RunCommand("print");
      return true;
    case kCommandFullScreen:
      ToggleFullScreen();
      return true;
    case kCommandProofRewrite:
      RunCommand("proofRewrite");
      return true;
    case kCommandClearHistory:
      AskClearHistory(true);
      return true;
    case kCommandPasteAndGo: {
      if (AltGrDown()) return false;  // a character on keyboards with AltGr
      // A field of Argo's own with the keys pastes; anywhere else the clipboard opens.
      CefRefPtr<CefTextfield> field = FocusedField();
      PasteAndGo(field ? std::function<void()>([field]() { field->ExecuteCommand(CEF_TFC_PASTE); })
                       : std::function<void()>());
      return true;
    }
    default:
      if (command_id >= kCommandTab1 && command_id < kCommandTab1 + 9) {
        GoToTab(command_id - kCommandTab1 + 1);
        return true;
      }
      if (command_id >= kCommandSpace1 && command_id < kCommandSpace1 + 9) {
        GoToSpace(command_id - kCommandSpace1 + 1);
        return true;
      }
      if (command_id >= kCommandMoveTabToSpace1 && command_id < kCommandMoveTabToSpace1 + 9) {
        MoveTabToSpace(command_id - kCommandMoveTabToSpace1 + 1);
        return true;
      }
      return false;
  }
}

// ---- Sidebar ---------------------------------------------------------------

CefRefPtr<CefLabelButton> BrowserWindow::MakeButton(const std::string& text,
                                                    const std::string& name, bool icon) {
  CefRefPtr<CefLabelButton> button = CefLabelButton::CreateLabelButton(this, text);
  TurnHighlightOn(button);
  button->SetAccessibleName(name);
  button->SetTooltipText(name);
  button->SetEnabledTextColors(Ink());
  button->SetTextColor(CEF_BUTTON_STATE_DISABLED, Secondary());
  button->SetFontList(icon ? "Segoe UI, Segoe UI Symbol, 16px" : kTextFont);
  return button;
}

void BrowserWindow::TakeIncognitoLook() {
  if (!incognito_) return;
  // Dark, as the Mac's incognito window: light text over a near-black sidebar.
  const core::IncognitoLook look = WindowLook();
  sidebar_color_ = ColorOf(look.sidebar);
  shown_color_ = ColorOf(look.shown);
  ink_color_ = ColorOf(look.ink);
  secondary_color_ = ColorOf(look.secondary);
  divider_color_ = ColorOf(look.divider);
  dark_look_ = true;
}

void BrowserWindow::ThemeFields(CefRefPtr<CefWindow> window, bool changed) {
  // A light window on a light Windows keeps the engine's own colours, but for what a view without a colour of its own
  // paints: white, over the space's colour.
  if (!dark_look_ && !fields_themed_ && !core::SystemDark()) {
    window->SetThemeColor(CEF_ColorPrimaryBackground, SidebarColor());
    window->SetThemeColor(CEF_ColorDialogBackground, SidebarColor());
    window->SetThemeColor(CEF_ColorSeparator, SidebarColor());  // no line where the tab list goes on out of sight: it runs past the rows
    if (changed) window->ThemeChanged();
    return;
  }
  fields_themed_ = true;
  // Text fields take their colours from the window's theme: the window's own,
  // before any is made, and again whenever Windows' theme comes back.
  window->SetThemeColor(CEF_ColorPrimaryBackground, SidebarColor());
  // A scroll view's viewport (the tab list's) paints the dialog background.
  window->SetThemeColor(CEF_ColorDialogBackground, SidebarColor());
  window->SetThemeColor(CEF_ColorSeparator, SidebarColor());
  window->SetThemeColor(CEF_ColorTextfieldBackground, dark_look_ ? ShownColor() : kShownRow);
  window->SetThemeColor(CEF_ColorTextfieldForeground, Ink());
  window->SetThemeColor(CEF_ColorTextfieldForegroundPlaceholder, Secondary());
  window->SetThemeColor(CEF_ColorTextfieldSelectionBackground, dark_look_ ? Secondary() : kAegean);
  window->SetThemeColor(CEF_ColorTextfieldSelectionForeground, dark_look_ ? SidebarColor() : kShownRow);
  window->SetThemeColor(CEF_ColorTextfieldOutline, DividerColor());
  if (changed) window->ThemeChanged();
}

void BrowserWindow::OnThemeColorsChanged(CefRefPtr<CefWindow> window, bool chrome_theme) {
  const bool dark = checking_ && std::getenv("ARGO_TEST_DARK") ? core::SystemDark() : WindowsAppsDark();
  const bool turned = dark != core::SystemDark();
  core::SetSystemDark(dark);
  ThemeFields(window, false);
  // Windows went dark or light: the spaces on Auto go with it, in every window, once this one has its theme.
  if (turned) {
    CefPostTask(TID_UI, base::BindOnce([] {
      if (!OpenWindows().empty()) CefRefPtr<BrowserWindow>(OpenWindows().front())->SpacesChanged();
    }));
  }
}

void BrowserWindow::CollectControls(CefRefPtr<CefView> view) {
  if (!view) return;
  if (CefRefPtr<CefButton> button = view->AsButton()) {
    if (CefRefPtr<CefLabelButton> label = button->AsLabelButton()) controls_.push_back(label);
  } else if (CefRefPtr<CefPanel> panel = view->AsPanel()) {
    for (size_t i = 0; i < panel->GetChildViewCount(); ++i) CollectControls(panel->GetChildViewAt(static_cast<int>(i)));
  }
}

void BrowserWindow::InkControls() {
  for (const CefRefPtr<CefLabelButton>& button : controls_) {
    button->SetEnabledTextColors(Ink());
    button->SetTextColor(CEF_BUTTON_STATE_DISABLED, Secondary());
  }
  for (const CefRefPtr<CefLabelButton>& quiet :
       {space_cancel_, new_tab_, tidy_, instant_label_, downloads_close_, find_previous_, find_next_, find_close_}) {
    if (quiet) quiet->SetEnabledTextColors(Secondary());
  }
  for (const CefRefPtr<CefLabelButton>& heading : {space_heading_, downloads_title_}) {
    if (heading) heading->SetTextColor(CEF_BUTTON_STATE_DISABLED, Ink());
  }
  RefreshSwatches();
  RefreshSymbols();
  // The downloads list's rows are made again.
  download_rows_.clear();
  RefreshDownloads();
}

void BrowserWindow::OnThemeChanged(CefRefPtr<CefView> view) {
  if (!sidebar_ || !view->IsSame(sidebar_)) return;
  // After the rest of the window has its theme too.
  CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self) { self->Recolor(); },
                                     CefRefPtr<BrowserWindow>(this)));
}

void BrowserWindow::PaintSidebar() {
  // The tab list's scroll view and its rows' panel too: a view without a colour
  // of its own shows the theme's, white.
  if (sidebar_) sidebar_->SetBackgroundColor(SidebarColor());
  for (const CefRefPtr<CefPanel>& panel : {tab_side_, tab_clip_, tab_bar_}) {
    if (panel) panel->SetBackgroundColor(SidebarColor());
  }
  if (tab_thumb_) tab_thumb_->SetBackgroundColor(SidebarColor());
  PaintTabThumb();
  if (tab_scroll_) tab_scroll_->SetBackgroundColor(SidebarColor());
  if (tab_list_) tab_list_->SetBackgroundColor(SidebarColor());
  if (new_tab_) new_tab_->SetImage(CEF_BUTTON_STATE_NORMAL, RowIcon(core::RowGlyph::kPlus, Secondary()));
  for (const CefRefPtr<CefPanel>& row : {space_row_, new_tab_row_, tidy_row_, instant_row_}) PaintPlainRow(row);
  ShowPlaying(true);
  PaintToolbar();
  // The title bar goes on from the sidebar, as the Mac's window has no bar of its own.
  PaintTitleBar(window_, SidebarColor(), Ink(), dark_look_);
}

void BrowserWindow::Recolor() {
  if (!sidebar_) return;
  PaintSidebar();
  if (dark_look_ || fields_themed_) InkControls();
  // A new theme takes the backgrounds of the editor's choices away.
  RefreshSwatches();
  RefreshSymbols();
  if (find_panel_) find_panel_->SetBackgroundColor(SidebarColor());
  if (tab_divider_) tab_divider_->SetBackgroundColor(DividerColor());
  if (content_) content_->SetBackgroundColor(SidebarColor());
  for (const Tab& tab : tabs_) RefreshTabRow(tab);
  for (const Folder& folder : folders_) RefreshFolderRow(folder);
  for (const SplitView& split : splits_) RefreshSplitRow(split);
  for (const TodayGroup& group : groups_) RefreshGroupRow(group);
  for (const Peek& peek : peeks_) PaintPeek(peek);
  CHECK_TRACE("sidebar colours set again, " << (dark_look_ ? "dark" : "light"));
}

void BrowserWindow::BuildSidebar() {
  sidebar_ = CefPanel::CreatePanel(this);
  sidebar_->SetBackgroundColor(SidebarColor());
  CefBoxLayoutSettings column;
  column.horizontal = false;
  column.inside_border_insets = {kPadding, kPadding, kPadding, kPadding};
  column.between_child_spacing = 8;
  CefRefPtr<CefBoxLayout> layout = sidebar_->SetToBoxLayout(column);

  nav_ = CefPanel::CreatePanel(nullptr);
  CefBoxLayoutSettings nav_row;
  nav_row.horizontal = true;
  nav_row.between_child_spacing = 4;
  nav_row.cross_axis_alignment = CEF_AXIS_ALIGNMENT_CENTER;
  CefRefPtr<CefBoxLayout> nav_layout = nav_->SetToBoxLayout(nav_row);
  back_ = MakeButton(BackIcon(), "Back", true);
  forward_ = MakeButton(ForwardIcon(), "Forward", true);
  reload_ = MakeButton(ReloadIcon(), "Reload", true);
  nav_->AddChildView(back_);
  nav_->AddChildView(forward_);
  nav_->AddChildView(reload_);
  // The pop-up blocker's button (the Mac's rectangle.on.rectangle.slash in its toolbar), while the page holds some back.
  popups_ = MakeButton("\xEE\xA2\xA7", "Pop-up Blocked", true);  // U+E8A7, Segoe's open-in-new-window
  popups_->SetFontList(kSymbolFonts);
  popups_->SetVisible(false);
  nav_->AddChildView(popups_);
  // Argo's menu, at the row's other end.
  nav_gap_ = CefPanel::CreatePanel(nullptr);
  nav_->AddChildView(nav_gap_);
  nav_layout->SetFlexForView(nav_gap_, 1);
  // In a word: three dots alone were passed over.
  menu_ = MakeButton(kMenuWords, "Menu", true);
  menu_in_full_ = true;
  menu_->SetTooltipText("Bookmarks, zoom, history, settings and more" + ShortcutHint("argoMenu"));
  nav_->AddChildView(menu_);
  sidebar_->AddChildView(nav_);

  address_ = CefTextfield::CreateTextfield(this);
  address_->SetPlaceholderText("Search or enter an address");
  address_->SetAccessibleName("Address");
  address_->SetFontList(kTextFont);
  sidebar_->AddChildView(address_);

  // The command bar's rows, under the field while typing in it.
  bar_ = CefPanel::CreatePanel(nullptr);
  CefBoxLayoutSettings bar_column;
  bar_column.horizontal = false;
  bar_column.between_child_spacing = 2;
  bar_->SetToBoxLayout(bar_column);
  bar_->SetVisible(false);
  sidebar_->AddChildView(bar_);

  // The space editor and Delete Space's question, shown in place when asked for.
  space_panel_ = CefPanel::CreatePanel(nullptr);
  CefBoxLayoutSettings panel_column;
  panel_column.horizontal = false;
  panel_column.between_child_spacing = 8;
  space_panel_->SetToBoxLayout(panel_column);
  auto text_line = [this](const std::string& name) {
    CefRefPtr<CefLabelButton> line = MakeButton(std::string(), name, false);
    line->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_LEFT);
    TurnHighlightOff(line);
    line->SetEnabled(false);
    return line;
  };
  space_heading_ = text_line("Space");
  space_heading_->SetTextColor(CEF_BUTTON_STATE_DISABLED, Ink());
  space_heading_->SetFontList(kHeadingFont);
  space_panel_->AddChildView(space_heading_);
  // The space editor's icon (an emoji) beside its name, and its colours below.
  CefRefPtr<CefPanel> naming = CefPanel::CreatePanel(nullptr);
  CefBoxLayoutSettings naming_row;
  naming_row.horizontal = true;
  naming_row.between_child_spacing = 4;
  CefRefPtr<CefBoxLayout> naming_layout = naming->SetToBoxLayout(naming_row);
  space_icon_ = CefTextfield::CreateTextfield(this);
  space_icon_->SetPlaceholderText("Icon");
  space_icon_->SetAccessibleName("Space icon");
  space_icon_->SetFontList("Segoe UI, Segoe UI Emoji, 14px");
  space_name_ = CefTextfield::CreateTextfield(this);
  space_name_->SetPlaceholderText("Name");
  space_name_->SetAccessibleName("Space name");
  space_name_->SetFontList(kTextFont);
  naming->AddChildView(space_icon_);
  naming->AddChildView(space_name_);
  naming_layout->SetFlexForView(space_icon_, 1);
  naming_layout->SetFlexForView(space_name_, 4);
  space_panel_->AddChildView(naming);
  space_swatches_ = CefPanel::CreatePanel(nullptr);
  CefBoxLayoutSettings swatch_row;
  swatch_row.horizontal = true;
  swatch_row.between_child_spacing = 0;
  swatch_row.default_flex = 1;  // they share the row, whatever the sidebar's width
  space_swatches_->SetToBoxLayout(swatch_row);
  swatch_colors_ = core::SpaceSwatches();
  for (size_t i = 0; i < swatch_colors_.size(); ++i) {
    CefRefPtr<CefLabelButton> swatch = MakeButton(std::string(), "Color " + std::to_string(i + 1), true);
    TurnHighlightOff(swatch);  // the engine's highlight stays after a press: PaintChoice shows the chosen one
    swatch->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_CENTER);
    swatch->SetInsets(CefInsets(6, 0, 6, 0));
    swatch_buttons_.push_back(swatch);
    space_swatches_->AddChildView(swatch);
  }
  space_panel_->AddChildView(space_swatches_);
  // Symbols as emoji, and a picture from a PNG file.
  space_symbols_ = CefPanel::CreatePanel(nullptr);
  CefBoxLayoutSettings symbol_rows;
  symbol_rows.horizontal = false;
  space_symbols_->SetToBoxLayout(symbol_rows);
  CefRefPtr<CefLabelButton> icon_words = text_line("Pick an icon, or type an emoji");
  icon_words->SetText("Pick an icon, or type an emoji");
  space_symbols_->AddChildView(icon_words);
  symbols_ = core::SpaceSymbols();
  CefRefPtr<CefPanel> symbol_row;
  for (size_t i = 0; i < symbols_.size(); ++i) {
    if (i % kSymbolsAcross == 0) {
      symbol_row = CefPanel::CreatePanel(nullptr);
      CefBoxLayoutSettings row;
      row.horizontal = true;
      row.default_flex = 1;
      symbol_row->SetToBoxLayout(row);
      space_symbols_->AddChildView(symbol_row);
    }
    CefRefPtr<CefLabelButton> symbol = MakeButton(symbols_[i].second, "Symbol " + std::to_string(i + 1), false);
    symbol->SetFontList(kSymbolFonts);
    TurnHighlightOff(symbol);
    symbol->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_CENTER);
    symbol->SetInsets(CefInsets(6, 0, 6, 0));
    symbol_buttons_.push_back(symbol);
    symbol_row->AddChildView(symbol);
  }
  space_panel_->AddChildView(space_symbols_);
  space_picture_ = MakeButton("Choose picture\xE2\x80\xA6", "Choose picture", false);
  space_picture_->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_LEFT);
  space_panel_->AddChildView(space_picture_);
  // The space's profile, and a new one's name when New profile is chosen.
  space_profile_ = MakeButton("Profile: Default", "Profile", false);
  space_profile_->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_LEFT);
  space_panel_->AddChildView(space_profile_);
  space_profile_name_ = CefTextfield::CreateTextfield(this);
  space_profile_name_->SetPlaceholderText("Profile name");
  space_profile_name_->SetAccessibleName("Profile name");
  space_profile_name_->SetFontList(kTextFont);
  space_panel_->AddChildView(space_profile_name_);
  space_note_ = text_line("Message");
  space_note_more_ = text_line("Message");
  space_panel_->AddChildView(space_note_);
  space_panel_->AddChildView(space_note_more_);
  CefRefPtr<CefPanel> answers = CefPanel::CreatePanel(nullptr);
  CefBoxLayoutSettings answers_row;
  answers_row.horizontal = true;
  answers_row.between_child_spacing = 4;
  answers->SetToBoxLayout(answers_row);
  space_confirm_ = MakeButton("Save", "Save", false);
  space_cancel_ = MakeButton("Cancel", "Cancel", false);
  space_cancel_->SetEnabledTextColors(Secondary());
  answers->AddChildView(space_confirm_);
  answers->AddChildView(space_cancel_);
  space_panel_->AddChildView(answers);
  space_panel_->SetVisible(false);
  sidebar_->AddChildView(space_panel_);

  space_label_ = MakeButton("Space", "Edit space", false);
  space_label_->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_LEFT);
  space_label_->SetFontList(kHeadingFont);
  // In rows of their own, so their words begin where the tabs' do and a pointer lights them as it does a tab.
  TurnHighlightOff(space_label_);
  space_row_ = CefPanel::CreatePanel(nullptr);
  space_row_->AddChildView(space_label_);
  LayoutRow(space_row_, space_label_, 0);
  sidebar_->AddChildView(space_row_);

  new_tab_ = MakeButton("New tab", "New tab", false);
  new_tab_->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_LEFT);
  new_tab_->SetEnabledTextColors(Secondary());
  TurnHighlightOff(new_tab_);
  new_tab_row_ = CefPanel::CreatePanel(nullptr);
  new_tab_row_->AddChildView(new_tab_);
  LayoutRow(new_tab_row_, new_tab_, 0);
  sidebar_->AddChildView(new_tab_row_);

  // Reports its layouts to OnLayoutChanged.
  tab_list_ = CefPanel::CreatePanel(this);
  CefBoxLayoutSettings list;
  list.horizontal = false;
  list.between_child_spacing = 2;
  tab_list_->SetToBoxLayout(list);
  tab_divider_ = CefPanel::CreatePanel(this);
  tab_divider_->SetBackgroundColor(DividerColor());
  // Tidy Tabs' offer under the divider, at its right end, as the Mac's divider has it.
  tidy_row_ = CefPanel::CreatePanel(nullptr);
  tidy_ = MakeButton("Tidy", "Tidy Today's tabs into groups", false);
  tidy_->SetFontList(kSmallFont);
  tidy_->SetEnabledTextColors(Secondary());
  tidy_->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_RIGHT);
  tidy_row_->AddChildView(tidy_);
  LayoutRow(tidy_row_, tidy_, 0, kLowRow);
  // Instant Links' row while it searches, at the top of Today.
  instant_row_ = CefPanel::CreatePanel(nullptr);
  instant_label_ = MakeButton(InstantLinksSearching(), "Instant Links", false);
  instant_label_->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_LEFT);
  instant_label_->SetEnabledTextColors(Secondary());
  instant_row_->AddChildView(instant_label_);
  LayoutRow(instant_row_, instant_label_, 0);
  const CefRefPtr<CefView> tabs = BuildTabScroll();
  sidebar_->AddChildView(tabs);
  layout->SetFlexForView(tabs, 1);

  BuildNowPlaying();

  // The downloads list, as the Mac's downloads tray: a heading with a close button, then the rows.
  downloads_panel_ = CefPanel::CreatePanel(nullptr);
  CefBoxLayoutSettings downloads_column;
  downloads_column.horizontal = false;
  downloads_column.between_child_spacing = 2;
  downloads_panel_->SetToBoxLayout(downloads_column);
  CefRefPtr<CefPanel> downloads_head = CefPanel::CreatePanel(nullptr);
  CefBoxLayoutSettings head_row;
  head_row.horizontal = true;
  head_row.cross_axis_alignment = CEF_AXIS_ALIGNMENT_CENTER;
  CefRefPtr<CefBoxLayout> head_layout = downloads_head->SetToBoxLayout(head_row);
  downloads_title_ = MakeButton("Downloads", "Downloads", false);
  downloads_title_->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_LEFT);
  downloads_title_->SetFontList(kHeadingFont);
  TurnHighlightOff(downloads_title_);
  downloads_title_->SetEnabled(false);
  downloads_title_->SetTextColor(CEF_BUTTON_STATE_DISABLED, Ink());
  downloads_head->AddChildView(downloads_title_);
  head_layout->SetFlexForView(downloads_title_, 1);
  downloads_close_ = MakeButton(CloseIcon(), "Close Downloads", true);
  downloads_close_->SetEnabledTextColors(Secondary());
  downloads_head->AddChildView(downloads_close_);
  downloads_panel_->AddChildView(downloads_head);
  download_list_ = CefPanel::CreatePanel(nullptr);
  CefBoxLayoutSettings list_column;
  list_column.horizontal = false;
  download_list_->SetToBoxLayout(list_column);
  downloads_panel_->AddChildView(download_list_);
  downloads_panel_->SetVisible(false);
  sidebar_->AddChildView(downloads_panel_);

  // "Auto archived 3 tabs", once someone is at the window; a press hides it. A label is one line, so a sentence has one
  // for each of its lines.
  notice_ = CefPanel::CreatePanel(nullptr);
  CefBoxLayoutSettings notice_column;
  notice_column.horizontal = false;
  notice_->SetToBoxLayout(notice_column);
  for (size_t i = 0; i < kNoticeLines; ++i) {
    CefRefPtr<CefLabelButton> line = MakeButton(std::string(), "Notice", false);
    line->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_LEFT);
    TurnHighlightOff(line);
    line->SetInsets(CefInsets(2, 8, 2, 8));
    notice_lines_.push_back(line);
    notice_->AddChildView(line);
  }
  notice_->SetVisible(false);
  sidebar_->AddChildView(notice_);
}

CefSize BrowserWindow::GetMinimumSize(CefRefPtr<CefView> view) {
  if (window_ && view->IsSame(window_)) return CefSize(core::kWindowMinWidth, core::kWindowMinHeight);
  return CefSize();
}

CefSize BrowserWindow::GetPreferredSize(CefRefPtr<CefView> view) {
  // Both sides must be non-zero, or CEF treats the size as unset and the sidebar
  // takes its content's width, which can be the whole window.
  if (sidebar_ && view->IsSame(sidebar_)) return CefSize(SidebarWide(), SidebarWide());
  // A hairline between favorites and pinned tabs, and Today.
  if (tab_divider_ && view->IsSame(tab_divider_)) return CefSize(SidebarWide() - 2 * kPadding, 1);
  // As wide as the sidebar even with no height left for it, under the space editor in a short window.
  if ((tab_side_ && view->IsSame(tab_side_)) || (tab_clip_ && view->IsSame(tab_clip_))) return CefSize(SidebarWide() - 2 * kPadding, 1);
  if (tab_bar_ && view->IsSame(tab_bar_)) return CefSize(core::kThumbRoom, 1);
  if (tab_thumb_ && view->IsSame(tab_thumb_)) return CefSize(core::kThumbWide, (std::max)(1, thumb_length_));
  // The page's side takes the room the sidebar leaves, whatever its pages would ask for.
  if (page_side_ && view->IsSame(page_side_)) return CefSize(1, 1);
  if ((toolbar_ && view->IsSame(toolbar_)) || (toolbar_float_ && view->IsSame(toolbar_float_))) return CefSize(1, core::kToolbarHeight);
  if (find_panel_ && view->IsSame(find_panel_)) return CefSize(core::kFindBarWidth, core::kFindBarHeight);
  // A page takes what the content side has, shared equally between a split's panes.
  if (view->AsBrowserView()) return CefSize(1, 1);
  return CefSize();
}

void BrowserWindow::OnLayoutChanged(CefRefPtr<CefView> view, const CefRect& new_bounds) {
  // The scroll view lays the list out just before it decides on scroll bars. Sized any later, a list that was longer
  // leaves bars around one that fits.
  if (tab_list_ && view->IsSame(tab_list_)) {
    FitTabList();
    PlaceTabBarSoon();  // the wheel moves the list, too
  }
  // A window pulled shorter or taller, with the space editor open.
  if (sidebar_ && view->IsSame(sidebar_) && space_panel_ && space_panel_->IsVisible()) {
    CefPostTask(TID_UI, base::BindOnce(&BrowserWindow::FitSpacePanel, CefRefPtr<BrowserWindow>(this)));
  }
  // A split's panes have their lengths, not shares, once one is at the minimum: again at the new size.
  if (content_ && view->IsSame(content_)) {
    const Tab* shown = ShownTab();
    const SplitView* split = shown ? FindSplit(shown->split) : nullptr;
    const int length = split && split->vertical ? new_bounds.height : new_bounds.width;
    if (split && !split->widths.empty() && length != content_length_) LayoutContent();
    // Outside the layout: the cards follow the page's area.
    if (!peeks_.empty()) CefPostTask(TID_UI, base::BindOnce(&BrowserWindow::PlacePeeks, CefRefPtr<BrowserWindow>(this)));
  }
}

void BrowserWindow::FitTabList() {
  if (!tab_scroll_ || !tab_list_) return;
  const CefRect inside = tab_clip_->GetBounds();
  // A view without a size takes the one it prefers and is laid out again, which comes back here, without end.
  if (inside.width <= 0) return;
  const int height = tab_list_->GetPreferredSize().height;
  // Down to the bottom however few the rows: what is under the list paints the theme's colour, which every window
  // shares, so it can be another space's.
  tab_list_->SetSize(CefSize(inside.width, (std::max)(height, inside.height)));
}

void BrowserWindow::OnWindowActivationChanged(CefRefPtr<CefWindow> window, bool active) {
  CHECK_TRACE("window " << (active ? "active" : "inactive"));
  // Page Lens goes with the window's focus, as the Mac's goes when its window resigns key.
  if (!active && lens_) ClosePageLens(false);
  // So does Speak, as the Mac's stops when Argo resigns active: the key's release would go to another app.
  if (!active && (speak_ || speak_keys_ != "idle")) SpeakDismiss();
  if (active && !window_closing_) {
    activated_ = ++g_activations;
    if (OpenWindows().size() > 1) SaveWindows();  // the one in front comes up in front next time
    // The bar searches with the engine of the space this window shows.
    RefreshSpaceLabel();
    ShowArchiveNotice();
    TickLiveFolders();
  }
}

void BrowserWindow::ShowArchiveNotice() {
  // A pass mostly runs while nobody is looking (at launch, overnight): the count
  // waits for someone at the window, adding up, and is said once (AutoArchiveNotice).
  if (!notice_ || !window_ || !window_->IsActive() || archived_pending_ <= 0) return;
  const std::string text = core::AutoArchiveNotice(archived_pending_);
  archived_pending_ = 0;
  if (text.empty()) return;
  ShowNotice(text);
}

void BrowserWindow::ShowNotice(const std::string& text) {
  if (!notice_) return;
  tidy_rename_.reset();
  // The whole of it, over as many lines as the sidebar's width asks for: the first label measures.
  const int room = SidebarWide() - 2 * kPadding;
  const std::vector<std::string> lines = core::WrapWords(text, [&](const std::string& line) {
    notice_lines_.front()->SetText(line);
    return notice_lines_.front()->GetPreferredSize().width <= room;
  }, kNoticeLines);
  bool whole = true;
  for (size_t i = 0; i < notice_lines_.size(); ++i) {
    const bool used = i < lines.size();
    notice_lines_[i]->SetText(used ? lines[i] : std::string());
    notice_lines_[i]->SetAccessibleName(used ? lines[i] : std::string("Notice"));
    notice_lines_[i]->SetTooltipText(used ? text : std::string());
    notice_lines_[i]->SetVisible(used);
    whole &= !used || notice_lines_[i]->GetPreferredSize().width <= room;
  }
  notice_->SetVisible(true);
  Relayout();
  CHECK_TRACE("notice: " << text);
  CHECK_TRACE("notice " << (whole ? "shows all of itself" : "is cut off") << ", lines " << lines.size());
  const int shown = ++notice_shown_;
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, int shown) {
    if (self->notice_ && self->notice_shown_ == shown) {
      self->tidy_rename_.reset();
      self->notice_->SetVisible(false);
      self->Relayout();
    }
  }, CefRefPtr<BrowserWindow>(this), shown), 8000);
}

void BrowserWindow::OnFocus(CefRefPtr<CefView> view) {
  CHECK_TRACE("focus " << view->GetTypeString().ToString());
  if (view->AsButton()) RepaintRowOf(view);
  if (address_ && view->IsSame(address_)) {
    // The page's whole address to read, copy and change, in place of its short form.
    if (const Tab* tab = ShownTab()) {
      const std::string full = ShownAddress(tab->url);
      const std::string says = address_->GetText().ToString();
      if (says != full && says == core::ShortAddress(full)) SetAddressText(full);
    }
    // From its end back, which leaves a long address showing its start.
    address_->SelectAll(true);
    SelectAddressAfterPress();
    // Typing starts over: the first letters replace the selected address.
    bar_typed_.clear();
    bar_text_ = address_->GetText().ToString();
  }
}

void BrowserWindow::SelectAddressAfterPress() {
  // A press in the field gives it the keys, then puts the cursor under the pointer and drops the selection. Once the
  // button is up the whole address is selected again, as in any browser, unless the press dragged over a part of it.
  if (!LeftButtonHeld()) return;
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self) {
    if (!self->address_ || !self->address_->HasFocus() || !self->bar_typed_.empty()) return;
    if (LeftButtonHeld()) {
      self->SelectAddressAfterPress();
      return;
    }
    if (self->address_->HasSelection()) return;
    self->address_->SelectAll(true);
    if (self->checking_) LOG(WARNING) << "check: address selected after a press";
  }, CefRefPtr<BrowserWindow>(this)), 30);
}

void BrowserWindow::Relayout() {
  if (!window_) return;
  const bool in_full = toolbar_place_ != core::ToolbarPlace::kSidebar || core::MenuButtonInFull(SidebarWide(), popups_ && popups_->IsVisible() ? 1 : 0);
  if (menu_ && std::exchange(menu_in_full_, in_full) != in_full) {
    menu_->SetText(in_full ? kMenuWords : kMenuShort);
    menu_->SetAccessibleName("Menu");
    CHECK_TRACE("menu button says " << (in_full ? "its name" : "no name"));
  }
  window_->Layout();
  PlaceFindBar();
  if (toolbar_overlay_) ShowToolbarPlace();
  PlaceBarRows();
  FitTabList();
  PlaceTabBarSoon();
  FitSpacePanel();
  if (checking_) TraceSidebar();
}

void BrowserWindow::FitSpacePanel() {
  if (!space_panel_ || !space_panel_->IsVisible() || !space_symbols_) return;
  // Only the editor and the icon picker have them.
  const bool offered = space_picture_ && space_picture_->IsVisible() && !symbol_buttons_.empty();
  if (!offered) return;
  constexpr int kGap = 8;
  const int without = space_panel_->GetPreferredSize().height -
                      (space_symbols_->IsVisible() ? space_symbols_->GetPreferredSize().height + kGap : 0);
  const int with = without + space_symbols_->GetPreferredSize().height + kGap;
  const bool fits = space_panel_->GetBounds().y + with + kPadding <= sidebar_->GetBounds().height;
  if (fits == space_symbols_->IsVisible()) return;
  // Without the icons an emoji can still be typed, and Save is in reach.
  space_symbols_->SetVisible(fits);
  Relayout();
}

void BrowserWindow::StopLoading() {
  // Stop Loading, the Mac's ⌘. and the reload button while a page loads: the shown
  // page stops where it is; a page that isn't loading is left alone.
  const Tab* tab = ShownTab();
  CefRefPtr<CefBrowser> browser = ShownBrowser();
  if (!tab || !browser || !tab->loading) {
    CHECK_TRACE("stop loading: nothing loading");
    return;
  }
  CHECK_TRACE("stop loading: stopped " << tab->url.substr(0, 80));
  browser->StopLoad();
}

void BrowserWindow::OnButtonPressed(CefRefPtr<CefButton> button) {
  if (row_dragged_) return;
  if (switcher_ && switcher_->shown) {
    // A click on a card switches to it.
    const int card = button->GetID() - kSwitcherCardId;
    if (card >= 0 && card < static_cast<int>(switcher_->ids.size())) {
      switcher_->picked = card;
      CommitSwitcher();
      return;
    }
  }
  CefRefPtr<CefBrowser> browser = ShownBrowser();
  if (button->IsSame(back_)) {
    if (std::exchange(nav_held_, false)) return;
    if (ControlHeld()) {
      OpenHistoryPage(false);
    } else if (browser) {
      GoBack(browser);
    }
  } else if (button->IsSame(forward_)) {
    if (std::exchange(nav_held_, false)) return;
    if (ControlHeld()) {
      OpenHistoryPage(true);
    } else if (browser) {
      browser->GoForward();
    }
  } else if (menu_ && button->IsSame(menu_)) {
    ShowAppMenu();
  } else if (popups_ && button->IsSame(popups_)) {
    ShowPopupsMenu();
  } else if (button->IsSame(reload_)) {
    const Tab* tab = ShownTab();
    if (tab && tab->loading) {
      StopLoading();
    } else if (browser) {
      browser->Reload();
    }
  } else if (button->IsSame(new_tab_)) {
    NewTab(std::string());
  } else if (button->IsSame(space_label_)) {
    OpenSpaceEditor();
  } else if (button->IsSame(space_confirm_)) {
    if (space_panel_mode_ == SpacePanel::kEdit || space_panel_mode_ == SpacePanel::kFolder ||
        space_panel_mode_ == SpacePanel::kTab || space_panel_mode_ == SpacePanel::kTabIcon ||
        space_panel_mode_ == SpacePanel::kLanguages || space_panel_mode_ == SpacePanel::kPinnedPage) {
      SaveSpaceName();
    } else if (space_panel_mode_ == SpacePanel::kDelete) {
      DeleteShownSpace();
    } else if (space_panel_mode_ == SpacePanel::kClearHistory) {
      ClearChosenHistory();
    } else if (space_panel_mode_ == SpacePanel::kImport) {
      ImportChosenBookmarks();
    } else {
      CloseSpacePanel();
    }
  } else if (button->IsSame(space_cancel_)) {
    CloseSpacePanel();
  } else if (space_picture_ && button->IsSame(space_picture_)) {
    ChoosePicture();
  } else if (space_profile_ && button->IsSame(space_profile_) && space_panel_mode_ == SpacePanel::kImport) {
    // The browser to import from: each press goes to the next.
    if (!import_sources_.empty()) chosen_import_ = (chosen_import_ + 1) % import_sources_.size();
    RefreshImportChoice();
  } else if (space_profile_ && button->IsSame(space_profile_) && space_panel_mode_ == SpacePanel::kClearHistory) {
    // Clear History's time: each press goes to the next.
    if (!clear_choices_.empty()) chosen_clear_ = (chosen_clear_ + 1) % clear_choices_.size();
    RefreshClearChoice();
  } else if (space_profile_ && button->IsSame(space_profile_)) {
    chosen_profile_ = (chosen_profile_ + 1) % (profiles_.size() + 1);
    RefreshProfileChoice();
    if (chosen_profile_ == profiles_.size()) space_profile_name_->RequestFocus();
  } else if (find_previous_ && button->IsSame(find_previous_)) {
    FindNext(false);
  } else if (find_next_ && button->IsSame(find_next_)) {
    FindNext(true);
  } else if (find_close_ && button->IsSame(find_close_)) {
    HideFindBar();
  } else if (downloads_close_ && button->IsSame(downloads_close_)) {
    ShowDownloads(false);
  } else if (std::any_of(notice_lines_.begin(), notice_lines_.end(),
                         [&](const CefRefPtr<CefLabelButton>& line) { return button->IsSame(line); })) {
    notice_->SetVisible(false);
    Relayout();
    if (tidy_rename_) RevertTidyDownload();
  } else {
    for (size_t i = 0; i < download_rows_.size(); ++i) {
      if (button->IsSame(download_rows_[i].name)) {
        OpenDownloadRow(i);
        return;
      }
      if (button->IsSame(download_rows_[i].action)) {
        DownloadRowAction(i);
        return;
      }
    }
    if (PeekPressed(button) || PlayingPressed(button)) return;
    if (bar_pill_ && button->IsSame(bar_pill_)) {
      // Once this press is done: the pill can't be destroyed inside it.
      CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self) {
        if (self->bar_scope_) self->LeaveBarScope();
        else if (self->bar_offer_) self->EnterBarScope(core::BarScope(*self->bar_offer_));
      }, CefRefPtr<BrowserWindow>(this)));
      return;
    }
    for (size_t i = 0; i < bar_buttons_.size(); ++i) {
      if (button->IsSame(bar_buttons_[i])) {
        OpenBarRow(i);
        return;
      }
    }
    for (size_t i = 0; i < symbol_buttons_.size() && i < symbols_.size(); ++i) {
      if (button->IsSame(symbol_buttons_[i])) {
        PickSymbol(i);
        return;
      }
    }
    for (size_t i = 0; i < swatch_buttons_.size(); ++i) {
      if (button->IsSame(swatch_buttons_[i])) {
        chosen_swatch_ = static_cast<int>(i);
        RefreshSwatches();
        return;
      }
    }
    for (const SplitView& split : splits_) {
      if (button->IsSame(split.label)) {
        const std::vector<int> panes = PanesOf(split.id);
        if (panes.empty()) return;
        ShowTab(std::find(panes.begin(), panes.end(), split.focus) != panes.end() ? split.focus : panes.front());
        return;
      }
    }
    if (tidy_ && button->IsSame(tidy_)) {
      TidyTabs();
      return;
    }
    for (TodayGroup& group : groups_) {
      if (button->IsSame(group.label)) {
        group.open = !group.open;
        RebuildTabRows();
        Relayout();
        return;
      }
    }
    for (Folder& folder : folders_) {
      if (button->IsSame(folder.label)) {
        SetFolderOpen(folder, !folder.open);
        RebuildTabRows();
        Relayout();
        return;
      }
      if (folder.more && button->IsSame(folder.more)) {
        OpenLiveFolder(folder.id);
        return;
      }
    }
    for (const Tab& tab : tabs_) {
      // A local site's host and port are part of the row: a press there is one on the tab.
      if (button->IsSame(tab.label) || (tab.developer && button->IsSame(tab.developer)) ||
          button->IsSame(tab.recording)) {
        const int id = tab.id;
        if ((ControlHeld() || ShiftHeld()) && PickRow(id, ShiftHeld())) return;
        ClearPicks(id);
        ShowTab(id);
        return;
      }
      if (button->IsSame(tab.close)) {
        CloseTab(tab.id);
        return;
      }
      if (tab.mute && button->IsSame(tab.mute)) {
        SetMuted(*FindTab(tab.id), false);
        return;
      }
    }
  }
}

bool BrowserWindow::OnKeyEvent(CefRefPtr<CefTextfield> textfield, const CefKeyEvent& event) {
  if (event.type != KEYEVENT_RAWKEYDOWN) return false;
  // Argo Speak types into the address field too, as the Mac's into its own fields.
  if (address_ && textfield->IsSame(address_) && SpeakTakesKey(event, nullptr)) return true;
  // With Page Lens open the address field doesn't keep its keys: the arrows and Escape are the lens's, as on the Mac,
  // where the lens is first responder.
  if (address_ && textfield->IsSame(address_) && !(bar_ && bar_->IsVisible()) && LensTakesKey(event)) return true;
  if (find_field_ && textfield->IsSame(find_field_)) {
    // Enter finds the next match and Shift+Enter the one before; Esc closes the bar.
    const bool shift = event.modifiers & EVENTFLAG_SHIFT_DOWN;
    if (event.windows_key_code == kKeyReturn || event.windows_key_code == kKeyF3) {
      FindNext(!shift);
      return true;
    }
    if (event.windows_key_code == kKeyEscape) {
      HideFindBar();
      return true;
    }
    return false;
  }
  if ((space_name_ && textfield->IsSame(space_name_)) || (space_icon_ && textfield->IsSame(space_icon_)) ||
      (space_profile_name_ && textfield->IsSame(space_profile_name_))) {
    if (event.windows_key_code == kKeyReturn) {
      SaveSpaceName();
      return true;
    }
    if (event.windows_key_code == kKeyEscape) {
      CloseSpacePanel();
      return true;
    }
    return false;
  }
  const bool bar_open = bar_ && bar_->IsVisible() && !bar_rows_.empty();
  if (bar_scope_ && address_ && textfield->IsSame(address_)) {
    if (event.windows_key_code == kKeyEscape) {
      CancelBarScope();
      return true;
    }
    if (event.windows_key_code == kKeyBackspace && textfield->GetText().empty()) {
      LeaveBarScope();
      return true;
    }
    // With no row, Enter has nowhere to go: a scope opens nothing else.
    if (event.windows_key_code == kKeyReturn && !bar_open) return true;
  }
  // Instant Links: Shift+Enter on a search opens its top results.
  if (!bar_scope_ && event.windows_key_code == kKeyReturn && (event.modifiers & EVENTFLAG_SHIFT_DOWN) && address_ &&
      textfield->IsSame(address_) && InstantLinksAvailable()) {
    const std::string typed = core::Trim(bar_open ? bar_typed_ : textfield->GetText().ToString());
    if (!typed.empty() && !core::LooksLikeUrl(typed)) {
      HideBar();
      const Tab* tab = ShownTab();
      ShowAddress(tab ? tab->url : std::string());
      InstantLinks(typed);
      return true;
    }
  }
  // Delete Suggestion, with Chromium's keys: the page leaves history, and the bar what it learned for it.
  if (bar_open && !incognito_ && event.windows_key_code == kKeyDelete && (event.modifiers & EVENTFLAG_SHIFT_DOWN) &&
      bar_selected_ < bar_rows_.size() && bar_rows_[bar_selected_].kind == "history") {
    const bool gone = core::DeleteFromHistory(bar_rows_[bar_selected_].url);
    CHECK_TRACE("suggestion " << (gone ? "deleted" : "not found"));
    const size_t line = bar_selected_;
    UpdateBar(false);
    if (!bar_rows_.empty()) SelectBarRow((std::min)(line, bar_rows_.size() - 1));
    return true;
  }
  if (event.windows_key_code == kKeyReturn) {
    if (bar_open) {
      OpenBarRow(bar_selected_);
    } else {
      Navigate(textfield->GetText().ToString());
    }
    return true;
  }
  if (bar_open && (event.windows_key_code == kKeyDown || event.windows_key_code == kKeyUp)) {
    const size_t count = bar_rows_.size();
    SelectBarRow(event.windows_key_code == kKeyDown ? (bar_selected_ + 1) % count
                                                    : (bar_selected_ + count - 1) % count);
    return true;
  }
  if (event.windows_key_code == kKeyEscape) {
    if (!bar_open && !picks_.empty()) {
      ClearPicks();
      return true;
    }
    if (bar_open) {
      // First Escape closes the rows and drops the completion; the next puts the
      // page's address back.
      HideBar();
      textfield->SetText(bar_typed_);
      return true;
    }
    // Put back the shown page's address and hand focus back to the page. Nothing typed is left to keep.
    bar_typed_.clear();
    const Tab* tab = ShownTab();
    ShowAddress(tab ? tab->url : std::string());
    if (tab && tab->view) tab->view->RequestFocus();
    return true;
  }
  return false;
}

void BrowserWindow::OnAfterUserAction(CefRefPtr<CefTextfield> textfield) {
  if (find_field_ && textfield->IsSame(find_field_)) {
    const std::string text = textfield->GetText().ToString();
    if (text == find_query_) return;  // the cursor moved, the text didn't
    // Finds while typing, from the top of the page, as the Mac's bar does.
    find_query_ = text;
    FindOnShownPage(true);
    return;
  }
  if (space_icon_ && textfield->IsSame(space_icon_)) {
    IconBoxTyped();
    return;
  }
  if (!address_ || !textfield->IsSame(address_)) return;
  const std::string text = textfield->GetText().ToString();
  if (text == bar_text_) return;  // the cursor moved, the text didn't
  // A completion only while the text grows: Backspace removes it and it stays gone.
  const bool grew = text.size() > bar_typed_.size() && StartsWithIgnoringCase(text, bar_typed_);
  bar_typed_ = text;
  bar_text_ = text;
  UpdateBar(grew);
  AskForSuggestions();
}

void BrowserWindow::OnBlur(CefRefPtr<CefView> view) {
  if (view->AsButton()) RepaintRowOf(view);
  if (!address_ || !view->IsSame(address_)) return;
  // A click on a row takes the focus first: let it land before the rows go.
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self) {
    if (self->address_ && !self->address_->HasFocus()) {
      const bool scoped = self->bar_scope_.has_value();
      self->HideBar();
      // The page may have gone on while the field had the keys. What was typed and not opened stays.
      if (const Tab* tab = self->ShownTab(); scoped || self->bar_typed_.empty()) {
        self->ShowAddress(tab ? tab->url : std::string());
      }
      self->address_->SelectRange(CefRange(0, 0));
      self->SettleSidebar();
    }
  }, CefRefPtr<BrowserWindow>(this)), 200);
}

// ---- Find in page ----------------------------------------------------------

void BrowserWindow::BuildFindBar() {
  // Over the page's top right corner, in from both edges, as the Mac's find bar
  // (FindBarView): field, "2/7", previous, next, close.
  find_panel_ = CefPanel::CreatePanel(this);
  find_panel_->SetBackgroundColor(SidebarColor());
  CefBoxLayoutSettings row;
  row.horizontal = true;
  row.between_child_spacing = 4;
  row.cross_axis_alignment = CEF_AXIS_ALIGNMENT_CENTER;
  row.inside_border_insets = {4, 8, 4, 4};
  CefRefPtr<CefBoxLayout> layout = find_panel_->SetToBoxLayout(row);
  find_field_ = CefTextfield::CreateTextfield(this);
  find_field_->SetPlaceholderText("Find in page");
  find_field_->SetAccessibleName("Find in page");
  find_panel_->AddChildView(find_field_);
  layout->SetFlexForView(find_field_, 1);
  find_count_ = MakeButton(std::string(), "Matches", false);
  TurnHighlightOff(find_count_);
  find_count_->SetEnabled(false);
  find_panel_->AddChildView(find_count_);
  auto action = [this](const std::string& glyph_text, const std::string& name) {
    CefRefPtr<CefLabelButton> button = MakeButton(glyph_text, name, true);
    button->SetEnabledTextColors(Secondary());
    find_panel_->AddChildView(button);
    return button;
  };
  find_previous_ = action(ChevronUpGlyph(), "Previous match");
  find_next_ = action(ChevronDownGlyph(), "Next match");
  find_close_ = action(CloseIcon(), "Close Find");
  // PlaceFindBar keeps it off a sidebar on the right.
  find_overlay_ = window_->AddOverlayView(find_panel_, CEF_DOCKING_MODE_TOP_RIGHT, true);
  find_overlay_->SetInsets(CefInsets(core::kFindBarInset, 0, 0, core::kFindBarInset));
  find_overlay_->SetVisible(false);
}

void BrowserWindow::ShowFindBar(bool focus) {
  if (!find_overlay_) return;
  const bool opening = !find_visible_;
  find_visible_ = true;
  find_overlay_->SetVisible(true);
  // Opening finds the text again on the page in front: a fresh search, from its first match.
  if (opening && !find_query_.empty()) FindOnShownPage(true);
  RefreshFindCount();
  if (focus) {
    find_field_->RequestFocus();
    find_field_->SelectAll(false);
  }
  CHECK_TRACE("find bar shown");
}

void BrowserWindow::HideFindBar() {
  if (!find_overlay_ || !find_visible_) return;
  find_visible_ = false;
  find_matches_.reset();
  if (find_browser_) find_browser_->GetHost()->StopFinding(true);
  find_browser_ = nullptr;
  find_overlay_->SetVisible(false);
  // Typing goes back to the page.
  if (const Tab* tab = ShownTab(); tab && tab->view) tab->view->RequestFocus();
}

void BrowserWindow::FindNext(bool forward) {
  if (!find_visible_) {
    ShowFindBar();
    return;
  }
  FindOnShownPage(forward);
}

void BrowserWindow::UseSelectionForFind() {
  CefRefPtr<CefBrowser> browser = ShownBrowser();
  if (!browser) return;
  CefRefPtr<BrowserWindow> self(this);
  EvaluateInPage(browser, core::kSelectionScript, [self, browser](CefRefPtr<CefValue> value) {
    const std::string text =
        core::SelectionToFind(value && value->GetType() == VTYPE_STRING ? value->GetString().ToString() : std::string());
    // Only for the page still in front, and only with something selected, as on the Mac.
    CefRefPtr<CefBrowser> shown = self->ShownBrowser();
    if (text.empty() || !shown || !shown->IsSame(browser) || !self->find_field_) {
      if (self->checking_) LOG(WARNING) << "check: use selection to find: nothing selected";
      return;
    }
    if (self->checking_) LOG(WARNING) << "check: use selection to find: " << text.substr(0, 40);
    self->find_query_ = text;
    self->find_field_->SetText(text);
    if (self->find_visible_) {
      self->FindOnShownPage(true);
      self->find_field_->RequestFocus();
    } else {
      self->ShowFindBar();
    }
  });
}

void BrowserWindow::FindOnShownPage(bool forward) {
  CefRefPtr<CefBrowser> browser = ShownBrowser();
  // The page it was found on before keeps no highlights.
  if (find_browser_ && (!browser || !find_browser_->IsSame(browser))) find_browser_->GetHost()->StopFinding(true);
  find_browser_ = browser;
  find_matches_.reset();
  find_active_ = 0;
  if (browser) {
    if (find_query_.empty()) {
      browser->GetHost()->StopFinding(true);
    } else {
      // Always a follow-up find: the engine starts over when the text changes, and
      // selects a match, so the count says "1/3" rather than "0/3" (as on the Mac).
      browser->GetHost()->Find(find_query_, forward, false, true);
    }
  }
  RefreshFindCount();
}

void BrowserWindow::RefreshFindCount() {
  if (!find_count_) return;
  const std::string text = core::FindCountText(find_query_, find_matches_, find_active_);
  find_count_->SetText(text);
  find_count_->SetVisible(!text.empty());
  find_panel_->Layout();
}

void BrowserWindow::OnFindResult(CefRefPtr<CefBrowser> browser, int identifier, int count,
                                 const CefRect& selection_rect, int active_match_ordinal, bool final_update) {
  if (!find_visible_ || !find_browser_ || !find_browser_->IsSame(browser)) return;
  find_matches_ = count;
  if (active_match_ordinal > 0) find_active_ = active_match_ordinal;
  RefreshFindCount();
  if (final_update) {
    CHECK_TRACE("find " << (count > 0 ? "found " : "no match for ") << find_query_ << ": "
                        << core::FindCountText(find_query_, find_matches_, find_active_));
  }
}

// ---- Downloads -------------------------------------------------------------

bool BrowserWindow::OnBeforeDownload(CefRefPtr<CefBrowser> browser, CefRefPtr<CefDownloadItem> download_item,
                                     const CefString& suggested_name, CefRefPtr<CefBeforeDownloadCallback> callback) {
  // The Downloads folder, under a name no other file or running download has
  // (DownloadFileName), as the Mac saves them unless asked otherwise.
  std::set<std::filesystem::path> running;
  for (const LiveDownload& d : live_downloads_) {
    if (!d.path.empty()) running.insert(core::PathFromUtf8(d.path));
  }
  // Its profile's folder, while that is there.
  const core::DownloadPlace place = core::DownloadPlaceOf(SpaceProfile());
  std::filesystem::path folder = core::PathFromUtf8(place.folder);
  std::error_code missing;
  if (place.folder.empty() || !std::filesystem::is_directory(folder, missing)) folder = DownloadsFolder();
  const std::filesystem::path path =
      core::DownloadPath(folder, suggested_name.ToString(), [&](const std::filesystem::path& p) {
        std::error_code error;
        return running.count(p) > 0 || std::filesystem::exists(p, error);
      });
  const uint32_t id = download_item->GetId();
  auto it = std::find_if(live_downloads_.begin(), live_downloads_.end(), [&](const LiveDownload& d) { return d.id == id; });
  if (it == live_downloads_.end()) {
    live_downloads_.push_back(LiveDownload{});
    it = live_downloads_.end() - 1;
    it->id = id;
  }
  it->path = core::PathToUtf8(path);
  it->name = core::PathToUtf8(path.filename());
  if (const Tab* source = FindTab(browser)) {
    it->source_title = source->title;
    it->source_url = source->url;
  }
  it->asked = place.ask;
  CHECK_TRACE("download starts as " << it->name << " in " << core::PathToUtf8(folder.filename()) << (place.ask ? ", asking" : ""));
  callback->Continue(it->path, place.ask);
  ShowDownloads(true);
  return true;
}

void BrowserWindow::OnDownloadUpdated(CefRefPtr<CefBrowser> browser, CefRefPtr<CefDownloadItem> download_item,
                                      CefRefPtr<CefDownloadItemCallback> callback) {
  const uint32_t id = download_item->GetId();
  auto it = std::find_if(live_downloads_.begin(), live_downloads_.end(), [&](const LiveDownload& d) { return d.id == id; });
  if (it == live_downloads_.end()) {
    // Chromium reports before OnBeforeDownload names it; a report on an ended one isn't new.
    if (!download_item->IsInProgress()) return;
    live_downloads_.push_back(LiveDownload{});
    it = live_downloads_.end() - 1;
    it->id = id;
    it->name = download_item->GetSuggestedFileName().ToString();
  }
  const std::string full = download_item->GetFullPath().ToString();
  if (!full.empty()) {
    it->path = full;
    it->name = core::PathToUtf8(core::PathFromUtf8(full).filename());
  }
  it->received = download_item->GetReceivedBytes();
  it->total = download_item->GetTotalBytes();
  it->speed = download_item->GetCurrentSpeed();
  it->control = callback;
  if (download_item->IsComplete()) {
    // Finished: kept in downloads.json with the profile it came in, as on the Mac.
    std::string profile;
    for (const core::SpaceInfo& space : spaces_) {
      if (space.id == space_) profile = space.profile;
    }
    const std::string path = it->path;
    const bool kept = !incognito_ && core::AddDownload(path, profile);
    CHECK_TRACE("download finished" << (kept ? ", kept" : "") << ": " << it->name);
    const std::string title = it->source_title;
    const std::string source = it->source_url;
    live_downloads_.erase(it);
    if (kept) TidyDownload(path, title, source, download_item->GetURL().ToString());
  } else if (download_item->IsCanceled() && it->asked && it->received == 0) {
    live_downloads_.erase(it);  // no place was picked for it
  } else if (download_item->IsCanceled()) {
    it->state = core::DownloadState::kCancelled;
    it->control = nullptr;
  } else if (download_item->IsInterrupted()) {
    it->state = core::DownloadState::kFailed;
    it->control = nullptr;
    CHECK_TRACE("download failed " << it->name << " (" << static_cast<int>(download_item->GetInterruptReason()) << ")");
  } else {
    it->state = download_item->IsPaused() ? core::DownloadState::kPaused : core::DownloadState::kRunning;
  }
  RefreshDownloads();
}

void BrowserWindow::ShowDownloads(bool open) {
  if (!downloads_panel_) return;
  if (open) PeekSidebar();
  downloads_open_ = open;
  downloads_panel_->SetVisible(open);
  RefreshDownloads();
  Relayout();
  if (!open) SettleSidebar();
}

// ---- What pages ask for, and full screen -------------------------------------

void BrowserWindow::MakeAsks() {
  PageAsks::Host host;
  host.window = [this] { return window_; };
  // A page of a space not shown is known too: its question waits for it.
  host.known = [this](CefRefPtr<CefBrowser> browser) { return !IsAhead(browser); };
  host.shown = [this](CefRefPtr<CefBrowser> browser) { return PageShown(browser); };
  host.pages = [this] {
    std::vector<CefRefPtr<CefBrowser>> pages;
    const Tab* shown = ShownTab();
    for (const Tab& tab : tabs_) {
      if (shown && tab.view && (tab.id == shown->id || (shown->split && tab.split == shown->split))) {
        pages.push_back(tab.view->GetBrowser());
      }
    }
    if (const Peek* peek = ShownPeek()) pages.push_back(peek->view->GetBrowser());
    return pages;
  };
  host.before = [this] { LeavePageFullScreen(true); };
  host.notice = [this](const std::string& text) { ShowNotice(text); };
  asks_ = new PageAsks(std::move(host), checking_);
  request_filter_->set_asks(asks_);
  asks_->WatchPages();
  request_filter_->set_link_clicked([this](CefRefPtr<CefBrowser> browser, const std::string& url, int disposition, bool gesture) {
    return LinkClicked(browser, url, disposition, gesture);
  });
}

bool BrowserWindow::PageShown(CefRefPtr<CefBrowser> browser) {
  if (const Peek* peek = ShownPeek(); peek && peek->view->GetBrowser() && peek->view->GetBrowser()->IsSame(browser)) return true;
  const Tab* tab = FindTab(browser);
  const Tab* shown = ShownTab();
  return tab && shown && (tab->id == shown->id || (shown->split && tab->split == shown->split));
}

void BrowserWindow::OnFullscreenModeChange(CefRefPtr<CefBrowser> browser, bool fullscreen) {
  const int browser_id = browser->GetIdentifier();
  if (!fullscreen) {
    if (full_screen_browser_ == browser_id) LeavePageFullScreen(false);
    return;
  }
  if (!window_ || window_closing_ || !content_ || !PageShown(browser)) {
    // A page behind can't take the screen.
    CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<CefBrowser> page) { page->GetHost()->ExitFullscreen(true); }, browser));
    return;
  }
  if (full_screen_browser_) return;
  full_screen_browser_ = browser_id;
  full_screen_window_ = window_->IsFullscreen();
  full_screen_sidebar_ = sidebar_ && sidebar_->IsVisible();
  ClosePreview();
  if (lens_) ClosePageLens(false);
  HideBar();
  if (find_visible_) HideFindBar();
  if (sidebar_) sidebar_->SetVisible(false);
  for (const Tab& tab : tabs_) {
    if (tab.view && tab.browser_id != browser_id) tab.view->SetVisible(false);
  }
  LayoutContent();
  if (!full_screen_window_) window_->SetFullscreen(true);
  Relayout();
  const std::string notice = core::FullScreenNotice(browser->GetMainFrame()->GetURL().ToString());
  full_screen_hint_.Show(window_, notice);
  CHECK_TRACE("full screen: " << notice << ", window " << (window_->IsFullscreen() ? "full" : "not full"));
}

void BrowserWindow::LeavePageFullScreen(bool tell_page) {
  if (!full_screen_browser_) return;
  const int browser_id = std::exchange(full_screen_browser_, 0);
  full_screen_hint_.Hide();
  if (tell_page) {
    if (const Tab* tab = FindTabByBrowser(browser_id); tab && tab->view && tab->view->GetBrowser()) {
      tab->view->GetBrowser()->GetHost()->ExitFullscreen(true);
    }
  }
  if (!window_ || window_closing_) return;
  if (sidebar_) sidebar_->SetVisible(full_screen_sidebar_);
  const Tab* shown = ShownTab();
  for (const Tab& tab : tabs_) {
    if (tab.view) tab.view->SetVisible(tab.id == shown_ || (shown && shown->split && tab.split == shown->split));
  }
  LayoutContent();
  if (!full_screen_window_) window_->SetFullscreen(false);
  Relayout();
  CHECK_TRACE("full screen: left, window " << (window_->IsFullscreen() ? "full" : "not full"));
}

void BrowserWindow::ToggleFullScreen() {
  if (!window_) return;
  if (full_screen_browser_) {
    full_screen_window_ = false;
    LeavePageFullScreen(true);
    return;
  }
  const bool full = !window_->IsFullscreen();
  window_->SetFullscreen(full);
  Relayout();
  CHECK_TRACE("full screen: window " << (window_->IsFullscreen() ? "full" : "not full"));
}

void BrowserWindow::ToggleSidebar() {
  if (!sidebar_) return;
  LeavePageFullScreen(true);
  sidebar_shown_ = !sidebar_shown_;
  core::SaveSidebarShown(sidebar_shown_);
  SaveWindows();
  CHECK_TRACE("sidebar " << (sidebar_shown_ ? "shown" : "hidden"));
  if (!sidebar_shown_) {
    // What it held goes away with it; typing goes to the page.
    HideBar();
    if (space_panel_mode_ != SpacePanel::kNone) CloseSpacePanel();
    downloads_open_ = false;
    if (downloads_panel_) downloads_panel_->SetVisible(false);
    if (Tab* tab = ShownTab(); tab && tab->view) tab->view->RequestFocus();
  }
  sidebar_->SetVisible(sidebar_shown_);
  Relayout();
}

void BrowserWindow::PlaceSidebar() {
  if (!window_ || !sidebar_ || !content_) return;
  const bool right = core::SidebarOnRight();
  window_->ReorderChildView(sidebar_, right ? 1 : 0);
  Relayout();
  PlacePeeks();
  if (checking_) {
    CefPoint sidebar(0, 0), page(0, 0);
    sidebar_->ConvertPointToWindow(sidebar);
    content_->ConvertPointToWindow(page);
    LOG(WARNING) << "check: sidebar on the " << (right ? "right" : "left") << ", "
                 << (!sidebar_->IsVisible() ? "hidden" : sidebar.x > page.x ? "after the page" : "before the page");
  }
}

void BrowserWindow::PlaceFindBar() {
  if (!find_overlay_) return;
  const int beside = core::SidebarOnRight() && sidebar_ && sidebar_->IsVisible() ? SidebarWide() : 0;
  find_overlay_->SetInsets(CefInsets(core::kFindBarInset + ToolbarOverPage(), 0, 0, core::kFindBarInset + beside));
}

void BrowserWindow::PeekSidebar() {
  LeavePageFullScreen(true);
  if (!sidebar_ || sidebar_->IsVisible()) return;
  CHECK_TRACE("sidebar peeks");
  sidebar_->SetVisible(true);
  Relayout();
}

void BrowserWindow::SettleSidebar() {
  // A hidden sidebar shows only while it is in use: the address field, the
  // space editor or a question, the downloads list.
  if (!sidebar_ || sidebar_shown_ || !sidebar_->IsVisible()) return;
  const bool typing = toolbar_place_ == core::ToolbarPlace::kSidebar && address_ && address_->HasFocus();
  if (typing || space_panel_mode_ != SpacePanel::kNone || downloads_open_) return;
  CHECK_TRACE("sidebar hides again");
  sidebar_->SetVisible(false);
  Relayout();
}

void BrowserWindow::RefreshDownloads() {
  if (!downloads_open_ || !download_list_) return;
  // The Mac's tray: its newest rows, oldest first, finished files before what still runs.
  constexpr int kRows = 5;
  const int live_rows = std::min<int>(kRows, static_cast<int>(live_downloads_.size()));
  std::vector<DownloadRowView> rows;
  for (const core::FinishedDownload& f : core::DownloadTray(kRows - live_rows)) {
    DownloadRowView row;
    row.key = "f" + f.id;
    row.finished = f;
    rows.push_back(std::move(row));
  }
  for (size_t i = live_downloads_.size() - live_rows; i < live_downloads_.size(); ++i) {
    DownloadRowView row;
    row.key = "l" + std::to_string(live_downloads_[i].id);
    row.live = live_downloads_[i].id;
    rows.push_back(std::move(row));
  }
  const bool same = rows.size() == download_rows_.size() &&
                    std::equal(rows.begin(), rows.end(), download_rows_.begin(),
                               [](const DownloadRowView& a, const DownloadRowView& b) { return a.key == b.key; });
  if (!same) {
    download_list_->RemoveAllChildViews();
    for (DownloadRowView& row : rows) {
      CefRefPtr<CefPanel> line = CefPanel::CreatePanel(nullptr);
      CefBoxLayoutSettings line_row;
      line_row.horizontal = true;
      line_row.cross_axis_alignment = CEF_AXIS_ALIGNMENT_CENTER;
      CefRefPtr<CefBoxLayout> line_layout = line->SetToBoxLayout(line_row);
      CefRefPtr<CefPanel> words = CefPanel::CreatePanel(nullptr);
      CefBoxLayoutSettings words_column;
      words_column.horizontal = false;
      words->SetToBoxLayout(words_column);
      row.name = MakeButton(std::string(), "Open download", false);
      row.name->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_LEFT);
      row.subtitle = MakeButton(std::string(), "Download", false);
      row.subtitle->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_LEFT);
      TurnHighlightOff(row.subtitle);
      row.subtitle->SetEnabled(false);
      row.subtitle->SetFontList(kSmallFont);
      words->AddChildView(row.name);
      words->AddChildView(row.subtitle);
      line->AddChildView(words);
      line_layout->SetFlexForView(words, 1);
      row.action = MakeButton(std::string(), "Download", false);
      row.action->SetEnabledTextColors(Secondary());
      line->AddChildView(row.action);
      download_list_->AddChildView(line);
    }
    download_rows_ = std::move(rows);
  } else {
    for (size_t i = 0; i < rows.size(); ++i) download_rows_[i].finished = rows[i].finished;
  }
  for (DownloadRowView& row : download_rows_) {
    std::string name, subtitle, action, action_name;
    if (row.finished) {
      name = core::PathToUtf8(core::PathFromUtf8(row.finished->path).filename());
      subtitle = row.finished->subtitle;
      // In words: Windows' icon fonts aren't on every Windows.
      action = "Show";
      action_name = "Show in Folder";
    } else {
      const auto live = std::find_if(live_downloads_.begin(), live_downloads_.end(),
                                     [&](const LiveDownload& d) { return d.id == row.live; });
      if (live == live_downloads_.end()) continue;
      name = live->name.empty() ? "Download" : live->name;
      subtitle = core::DownloadSubtitle(live->state, live->received, live->total, static_cast<double>(live->speed));
      const bool running = live->state == core::DownloadState::kRunning || live->state == core::DownloadState::kPaused;
      action = CloseIcon();
      action_name = running ? "Cancel Download" : "Hide from Library";
    }
    row.name->SetText(name);
    row.name->SetTooltipText(name);
    row.subtitle->SetText(subtitle);
    row.action->SetText(action);
    row.action->SetTooltipText(action_name);
    row.action->SetAccessibleName(action_name);
  }
  // With nothing to list, the heading says so in its place.
  if (download_rows_.empty() && download_list_->GetChildViewCount() == 0) {
    CefRefPtr<CefLabelButton> none = MakeButton("No downloads", "No downloads", false);
    none->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_LEFT);
    TurnHighlightOff(none);
    none->SetEnabled(false);
    download_list_->AddChildView(none);
  }
  Relayout();
}

void BrowserWindow::OpenDownloadRow(size_t index) {
  if (index >= download_rows_.size() || !download_rows_[index].finished) return;
  OpenFile(core::PathFromUtf8(download_rows_[index].finished->path));
}

void BrowserWindow::DownloadRowAction(size_t index) {
  if (index >= download_rows_.size()) return;
  const DownloadRowView& row = download_rows_[index];
  if (row.finished) {
    ShowInFolder(core::PathFromUtf8(row.finished->path));
    return;
  }
  const auto live = std::find_if(live_downloads_.begin(), live_downloads_.end(),
                                 [&](const LiveDownload& d) { return d.id == row.live; });
  if (live == live_downloads_.end()) return;
  if (live->control) {
    live->control->Cancel();  // Chromium's next report shows it cancelled
  } else {
    live_downloads_.erase(live);
    RefreshDownloads();
  }
}

// ---- Command bar -----------------------------------------------------------

void BrowserWindow::UpdateBar(bool complete, bool keep) {
  const std::string typed = core::Trim(bar_typed_);
  if (typed.empty() && !bar_scope_) {
    HideBar();
    return;
  }
  std::vector<core::BarTab> tabs;
  std::optional<size_t> shown;
  const auto now = std::chrono::steady_clock::now();
  for (size_t i = 0; i < tabs_.size(); ++i) {
    const Tab& tab = tabs_[i];
    if (tab.id == shown_) shown = i;
    const double age = tab.last_shown
        ? std::chrono::duration<double>(now - *tab.last_shown).count() : -1.0;
    tabs.push_back({core::IsBuiltInPage(tab.url) ? std::string() : tab.url, tab.name.empty() ? tab.title : tab.name, age, tab.saved_id});
  }
  for (const ElsewhereTab& other : BarElsewhere()) {
    const double age = other.tab.last_active ? std::difftime(std::time(nullptr), static_cast<std::time_t>(other.tab.last_active)) : -1.0;
    tabs.push_back({other.tab.url, other.tab.name.empty() ? other.tab.title : other.tab.name, age, other.tab.id});
  }
  // The shown space's folders go with the spaces, as places to move the tab to.
  std::vector<core::SpaceInfo> places = spaces_;
  for (const Folder& folder : folders_) if (!folder.live) places.push_back({"folder:" + folder.id, folder.name});
  if (const auto app = incognito_ ? std::nullopt : core::NewDocumentOf(SpaceProfile())) places.push_back({"document:" + app->id, app->command});
  const core::BarResult result = core::CommandBarRows(bar_typed_, tabs, shown, places, space_,
                                                       bar_scope_ ? bar_scope_->id : std::string());
  bar_offer_ = result.scope;
  std::optional<core::BarRow> chosen;
  if (keep && bar_selected_ < bar_rows_.size()) chosen = bar_rows_[bar_selected_];
  bar_rows_ = result.rows;
  for (core::BarRow& row : bar_rows_) {
    if (row.kind == "tab" && row.tab && *row.tab >= tabs_.size() && *row.tab - tabs_.size() < BarElsewhere().size()) {
      row.subtitle = BarElsewhere()[*row.tab - tabs_.size()].space_name + "  \xC2\xB7  " + row.subtitle;
    }
  }
  // An incognito window lists only the commands it runs, and no closed tabs to bring back. A Blank Window runs the
  // same commands (its sidebar has no spaces, pins or folders) and brings closed tabs back.
  if (own_space_) {
    const bool incognito = incognito_;
    std::erase_if(bar_rows_, [incognito](const core::BarRow& row) {
      return (incognito && row.kind == "archived") ||
             (row.kind == "command" && !core::IncognitoAllows(row.url) && row.url != "reopenClosedTab");
    });
  }
  // The completion goes in the field, selected, so typing on replaces it.
  if (complete && !result.completion.empty() && result.completion.size() > bar_typed_.size() &&
      StartsWithIgnoringCase(result.completion, bar_typed_)) {
    const std::string full = bar_typed_ + result.completion.substr(bar_typed_.size());
    address_->SetText(full);
    address_->SelectRange(CefRange(FieldLength(bar_typed_), FieldLength(full)));
    bar_text_ = full;
  }
  CHECK_TRACE("bar '" << bar_typed_ << "': " << bar_rows_.size() << " rows, completion '"
                      << result.completion << "'" << (bar_scope_ ? ", in " + bar_scope_->name : std::string())
                      << (bar_offer_ ? ", Tab for " + bar_offer_->name : std::string()));
  ShowBarRows();
  LookoutTopRow();
  if (!chosen) return;
  for (size_t i = 0; i < bar_rows_.size() && i < bar_buttons_.size(); ++i) {
    if (bar_rows_[i].kind == chosen->kind && bar_rows_[i].url == chosen->url) SelectBarRow(i);
  }
}

const std::vector<BrowserWindow::ElsewhereTab>& BrowserWindow::BarElsewhere() {
  if (bar_elsewhere_) return *bar_elsewhere_;
  bar_elsewhere_.emplace();
  if (own_space_ || core::SettingOn("commandBarCurrentSpaceOnly") || !core::ArgoCoreLoaded()) return *bar_elsewhere_;
  // The profile's other spaces, as the Mac's; favorites the spaces share are listed once.
  std::string profile;
  for (const core::SpaceInfo& space : spaces_) if (space.id == space_) profile = space.profile;
  std::set<std::string> listed;
  for (const Tab& tab : tabs_) listed.insert(tab.saved_id);
  for (const core::SpaceInfo& space : spaces_) {
    if (space.id == space_ || space.profile != profile) continue;
    for (core::SavedTab& tab : core::LoadSidebarTabs(space.id)) {
      if (tab.folder || tab.split || tab.url.empty() || core::IsBuiltInPage(tab.url) || !listed.insert(tab.id).second) continue;
      bar_elsewhere_->push_back({space.id, space.title, std::move(tab)});
    }
  }
  CHECK_TRACE("bar searches " << bar_elsewhere_->size() << " tabs of other spaces");
  return *bar_elsewhere_;
}

void BrowserWindow::ShowTabElsewhere(const std::string& space, const std::string& saved_id) {
  int show = 0;
  if (auto it = parked_.find(space); it != parked_.end()) {
    for (const Tab& tab : it->second.tabs) if (tab.saved_id == saved_id) show = tab.id;
  }
  SwitchSpace(space, show);
  BrowserWindow* window = space_ == space ? this : HolderOf(space, true);
  if (!window) return;
  for (const Tab& tab : window->tabs_) {
    if (tab.saved_id != saved_id) continue;
    const int id = tab.id;
    window->ShowTab(id);
    CHECK_TRACE("bar went to a tab in space " << space << ": " << window->FindTab(id)->url.substr(0, 80));
    return;
  }
}

bool BrowserWindow::BarTakesTab() {
  if (!address_ || !address_->HasFocus() || bar_scope_) return false;
  if (bar_offer_ && bar_ && bar_->IsVisible() && bar_selected_ == 0) {
    EnterBarScope(core::BarScope(*bar_offer_));
    return true;
  }
  const std::string text = address_->GetText().ToString();
  if (bar_ && bar_->IsVisible() && !bar_typed_.empty() && text.size() > bar_typed_.size()) {
    // The completion is taken as typed.
    bar_typed_ = text;
    SetAddressText(text);
    UpdateBar(false);
    return true;
  }
  if (!text.empty()) return false;
  EnterBarScope(core::ActionsScope());
  return true;
}

void BrowserWindow::EnterBarScope(const core::BarScope& scope) {
  if (!address_) return;
  const std::string typed = bar_typed_;
  if (!address_->HasFocus()) address_->RequestFocus();  // from a press on the offer
  if (suggest_request_) suggest_request_->Cancel();
  suggest_request_ = nullptr;
  bar_scope_ = scope;
  bar_scope_typed_ = typed;
  bar_typed_.clear();
  SetAddressText(std::string());
  address_->SetPlaceholderText("Search\xE2\x80\xA6");
  UpdateBar(false);
}

void BrowserWindow::LeaveBarScope() {
  if (!bar_scope_ || !address_) return;
  const std::string typed = bar_scope_typed_;
  if (!address_->HasFocus()) address_->RequestFocus();
  HideBar();
  bar_typed_ = typed;
  SetAddressText(typed);
  UpdateBar(false);
  CHECK_TRACE("bar left its scope: '" << typed << "'");
}

void BrowserWindow::CancelBarScope() {
  HideBar();
  const Tab* tab = ShownTab();
  bar_typed_.clear();
  SetAddressText(tab ? ShownAddress(tab->url) : std::string());
  address_->SelectAll(false);
}

void BrowserWindow::SetAddressText(const std::string& text) {
  if (!address_) return;
  // First, so the field's own word of the change isn't taken for typing.
  bar_text_ = text;
  if (text.empty()) {
    // SetText leaves the field as it is when given nothing: CEF passes an empty string on as none.
    address_->SelectAll(false);
    address_->ExecuteCommand(CEF_TFC_DELETE);
  } else {
    address_->SetText(text);
    address_->SelectRange(CefRange(FieldLength(text), FieldLength(text)));
  }
}

void BrowserWindow::ShowAddress(const std::string& url) {
  if (!address_) return;
  // Its short form while nobody is in the field; OnFocus puts the whole address there.
  const std::string full = ShownAddress(url);
  const std::string text = address_->HasFocus() ? full : core::ShortAddress(full);
  bar_text_ = text;
  if (address_->GetText().ToString() != text) SetAddressText(text);
  // From its start: the end of a long address says nothing of whose page it is.
  if (!address_->HasFocus()) address_->SelectRange(CefRange(0, 0));
}

void BrowserWindow::AskForSuggestions() {
  if (bar_scope_) return;
  const std::string url = core::SearchSuggestURL(bar_typed_);
  if (url.empty()) return;
  if (suggest_request_) suggest_request_->Cancel();
  CefRefPtr<CefRequest> request = CefRequest::Create();
  request->SetURL(url);
  request->SetMethod("GET");
  request->SetFlags(UR_FLAG_DISABLE_CACHE);
  suggest_request_ = CefURLRequest::Create(request, new SuggestFetch(this, bar_typed_), nullptr);
}

void BrowserWindow::SearchSuggestionsAnswered(const std::string& query, const std::string* body) {
  suggest_request_ = nullptr;
  const int count = core::SearchSuggestionsAnswered(query, body);
  CHECK_TRACE("search suggestions for '" << query << "': " << (body ? std::to_string(count) : "no answer"));
  // The rows again, if the bar is still open: the one chosen stays chosen.
  if (!address_ || !address_->HasFocus() || bar_scope_ || core::Trim(bar_typed_).empty()) return;
  UpdateBar(false, true);
}

void BrowserWindow::ShowBarRows() {
  if (!bar_) return;
  CloseFolderPreview(false);
  CloseAppMenu(false);
  bar_->RemoveAllChildViews();
  bar_buttons_.clear();
  bar_pill_ = nullptr;
  if (bar_scope_) {
    // The scope's pill, in the site's colour, right under the field: a press leaves it.
    bar_pill_ = MakeButton(bar_scope_->name + "  \xC3\x97", "Leave " + bar_scope_->name + " search", false);
    const cef_color_t color = ColorOf(bar_scope_->color);
    bar_pill_->SetBackgroundColor(color ? color : ShownColor());
    if (color) {
      const double light = (0.299 * CefColorGetR(color) + 0.587 * CefColorGetG(color) + 0.114 * CefColorGetB(color)) / 255;
      bar_pill_->SetEnabledTextColors(light > 0.6 ? CefColorSetARGB(255, 0x11, 0x18, 0x27) : CefColorSetARGB(255, 255, 255, 255));
    }
    bar_->AddChildView(bar_pill_);
  }
  // Only the rows that show, so the arrow keys never land on one that doesn't.
  if (bar_rows_.size() > 5) bar_rows_.resize(5);  // CommandBarRowWindow.visibleRows
  const size_t shown = bar_rows_.size();
  for (size_t i = 0; i < shown; ++i) {
    CefRefPtr<CefLabelButton> button = MakeButton(BarRowText(bar_rows_[i]), bar_rows_[i].title, false);
    button->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_LEFT);
    button->SetTooltipText(bar_rows_[i].url);
    bar_->AddChildView(button);
    bar_buttons_.push_back(button);
  }
  if (bar_scope_ && bar_scope_->id.rfind("site:", 0) != 0 && bar_buttons_.empty()) {
    CefRefPtr<CefLabelButton> none = MakeButton(bar_scope_->id == "tabs" ? "No matching tabs" : "No matching actions",
                                                "No results", false);
    none->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_LEFT);
    none->SetTextColor(CEF_BUTTON_STATE_DISABLED, Secondary());
    none->SetEnabled(false);
    bar_->AddChildView(none);
  } else if (!bar_scope_ && bar_offer_) {
    const std::string offer = bar_offer_->id == "tabs" ? "Search tabs" : "Search " + bar_offer_->name;
    bar_pill_ = MakeButton(offer + "  \xC2\xB7  Tab", offer, false);
    bar_pill_->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_LEFT);
    bar_pill_->SetEnabledTextColors(Secondary());
    bar_->AddChildView(bar_pill_);
  }
  bar_selected_ = 0;
  SelectBarRow(0);
  bar_->SetVisible(!bar_buttons_.empty() || bar_scope_);
  Relayout();
}

void BrowserWindow::SelectBarRow(size_t index) {
  if (index >= bar_rows_.size()) return;
  bar_selected_ = index;
  for (size_t i = 0; i < bar_buttons_.size(); ++i) {
    bar_buttons_[i]->SetBackgroundColor(i == index ? ShownColor() : SidebarColor());
    bar_buttons_[i]->SetEnabledTextColors(i == index ? Ink() : Secondary());
  }
}

void BrowserWindow::OpenBarRow(size_t index) {
  if (index >= bar_rows_.size()) return;
  const core::BarRow row = bar_rows_[index];
  CHECK_TRACE("bar opens " << row.kind << " " << row.url.substr(0, 80));
  CHECK_TRACE("bar opens row " << index << ", " << row.kind);
  // What was typed, for the next time; not in a scope, whose rows are its own, nor in an incognito window.
  if (!incognito_ && !bar_scope_) {
    if (row.kind == "command") core::RecordCommand(row.url);
    else if (row.kind != "space" && row.kind != "move") core::RecordPicked(bar_typed_, row.url);
  }
  std::optional<ElsewhereTab> elsewhere;
  if (row.kind == "tab" && row.tab && *row.tab >= tabs_.size() && *row.tab - tabs_.size() < BarElsewhere().size()) {
    elsewhere = BarElsewhere()[*row.tab - tabs_.size()];
  }
  HideBar();
  if (elsewhere) {
    const Tab* shown = ShownTab();
    ShowAddress(shown ? shown->url : std::string());
    // Once this press or keystroke is done: the window changes under the row.
    CefPostTask(TID_UI, base::BindOnce(&BrowserWindow::ShowTabElsewhere, CefRefPtr<BrowserWindow>(this), elsewhere->space,
                                       elsewhere->tab.id));
    return;
  }
  if (row.kind == "command" || row.kind == "space" || row.kind == "move") {
    // The field goes back to the shown page's address before the action runs.
    bar_typed_.clear();
    if (row.kind == "command") RunCommand(row.url);
    if (row.kind == "space") {
      // In a Blank Window, Arc's "Move to…": its tabs go to the space and the window closes.
      if (blank_) MoveBlankTo(row.url);
      else SwitchSpace(row.url);
    }
    if (row.kind == "move" && row.url.rfind("folder:", 0) == 0) {
      if (const Folder* folder = FindFolder(row.url.substr(7)); folder && shown_) {
        MoveToSection(shown_, folder->section, folder->id);
      }
    } else if (row.kind == "move") {
      MoveShownTab(row.url);
    }
    // Once this keystroke is done, so the field doesn't keep what was typed.
    CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self) {
      const Tab* tab = self->ShownTab();
      if (!self->address_) return;
      const std::string before = self->address_->GetText().ToString();
      self->ShowAddress(tab ? tab->url : std::string());
      self->address_->SelectAll(false);
      self->bar_typed_.clear();
      self->bar_text_ = self->address_->GetText().ToString();
      if (!self->check_file_.empty()) {
        LOG(WARNING) << "check: field after the command: '" << before << "' -> '" << self->bar_text_ << "'";
      }
    }, CefRefPtr<BrowserWindow>(this)));
    return;
  }
  if (row.kind == "archived") {
    // Back out of the archive, as a tab of its own.
    core::RestoreArchived(row.url);
    const Tab* shown = ShownTab();
    ShowAddress(shown ? shown->url : std::string());
    OpenTab(row.url);
    return;
  }
  if (row.kind == "tab" && row.tab && *row.tab < tabs_.size()) {
    const Tab* shown = ShownTab();
    ShowAddress(shown ? shown->url : std::string());
    ShowTab(tabs_[*row.tab].id);
    return;
  }
  // An address entered or a visited page picked counts towards completing it next
  // time, as Chromium's typed_count does; a search doesn't.
  if (row.kind != "search" && !incognito_) core::RecordTyped(row.url);
  if (row.kind != "search" && RouteTyped(row.url)) return;
  OpenInShownTab(row.url);
}

void BrowserWindow::HideBar() {
  LookoutAheadWant(std::string(), 0);
  if (suggest_request_) suggest_request_->Cancel();
  suggest_request_ = nullptr;
  core::ResetSearchSuggestions();
  bar_rows_.clear();
  bar_buttons_.clear();
  bar_pill_ = nullptr;
  bar_offer_.reset();
  bar_elsewhere_.reset();
  if (bar_scope_ && address_) address_->SetPlaceholderText("Search or enter an address");
  bar_scope_.reset();
  bar_text_.clear();
  if (!bar_ || !bar_->IsVisible()) return;
  bar_->SetVisible(false);
  Relayout();
  // The rows go once this press or keystroke is done: a row's button can't be
  // destroyed inside its own OnButtonPressed.
  CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self) {
    if (self->bar_ && !self->bar_->IsVisible()) self->bar_->RemoveAllChildViews();
  }, CefRefPtr<BrowserWindow>(this)));
}

// ---- Commands and spaces ---------------------------------------------------

void BrowserWindow::RunCommand(const std::string& id) {
  CHECK_TRACE("command " << id);
  if (incognito_ && !core::IncognitoAllows(id)) {
    CHECK_TRACE("not in an incognito window: " << id);
    return;
  }
  Tab* tab = ShownTab();
  CefRefPtr<CefBrowser> browser = ShownBrowser();
  CefRefPtr<CefBrowserHost> host = browser ? browser->GetHost() : nullptr;
  const bool page = tab && !tab->url.empty() && !core::IsBuiltInPage(tab->url);
  // On its own: the list below is as long as Windows' compiler takes.
  if (id == "nextSpace" || id == "previousSpace") {
    StepSpace(id == "nextSpace" ? 1 : -1);
    return;
  }
  if (id == "newTab") {
    NewTab(std::string());
  } else if (id == "newBlankWindow") {
    SaveTabs();
    OpenBlank(checking_);
  } else if (id == "newIncognitoWindow") {
    SaveTabs();
    OpenIncognito(checking_);
  } else if (id == "openStronghold") {
    SaveTabs();
    OpenStronghold(checking_);
  } else if (id == "settings") {
    OpenSettings();
  } else if (id == "newWindow") {
    OpenNewWindow();
  } else if (id == "closeWindow") {
    if (window_) window_->Close();
  } else if (id == "importBookmarks") {
    AskImportBookmarks();
  } else if (id == "exportSpaces") {
    ExportSpaces();
  } else if (id == "addSplitView") {
    AddSplitView();
  } else if (id == "closeSplitPane") {
    CloseSplitPane();
  } else if (id == "separateFromSplit") {
    SeparateFromSplit(shown_, true);
  } else if (id == "expandSplitPane") {
    ExpandSplitPane();
  } else if (id == "flipSplitOrientation") {
    FlipSplitOrientation();
  } else if (id == "newLittleWindow") {
    // New Little Window, the Mac's ⌥⌘N: its "Open in" names the space in front here.
    CHECK_TRACE("new little window");
    LittleWindow::Open(std::string(), incognito_ ? LastUsedSpace() : space_, checking_);
  } else if (id == "closeLittleWindows") {
    CHECK_TRACE("close " << LittleWindow::Count() << " little windows");
    LittleWindow::CloseAll();
  } else if (id == "stayOnTop") {
    // The Mac's Window ▸ Stay On Top: above other apps' windows until chosen again; not kept.
    if (window_) {
      window_->SetAlwaysOnTop(!window_->IsAlwaysOnTop());
      CHECK_TRACE("stay on top " << (window_->IsAlwaysOnTop() ? "on" : "off"));
    }
  } else if (id == "revealData") {
    // Help ▸ Reveal Browser Data: the data folder, selected in its own folder (File Explorer).
    const std::filesystem::path data = core::DataFolder();
    CHECK_TRACE("reveal data " << data.filename().string());
    if (!checking_ && !data.empty()) ShowInFolder(data);
  } else if (id == "revealApplication") {
    // Help ▸ Show App in File Explorer (the Mac's Show App in Finder): argo.exe, selected in its folder.
    const std::filesystem::path program = ProgramFile();
    CHECK_TRACE("show app " << program.filename().string());
    if (!checking_ && !program.empty()) ShowInFolder(program);
  } else if (id == "copyAppInfo") {
    // Help ▸ Copy Browser Info: Argo's version and the engine's, then Windows'.
    const std::string info = ArgoInfo();
    const bool copied = CopyToClipboard(info);
    CHECK_TRACE("copy info: " << (copied ? "copied " : "not copied ") << info.substr(0, info.find('\n')) << " / "
                              << info.substr(info.find('\n') + 1));
    ShowNotice(copied ? core::BrowserInfoNotice() : "Couldn\xE2\x80\x99t Copy the Info");
  } else if (id == "setDefaultBrowser") {
    // Windows lets only the person choose: its Default apps page opens on Argo, when the installer registered it.
    const bool registered = ArgoRegistered();
    const bool is_default = ArgoIsDefault();
    const core::DefaultBrowserStep step = core::DefaultBrowserFor(registered, is_default);
    // The website check doesn't open Windows Settings; it says what it would open.
    const bool opened = !checking_ && !step.settings.empty() && OpenWindowsSettings(step.settings);
    CHECK_TRACE("default browser: " << step.step << (registered ? ", registered" : ", not registered")
                                     << (step.settings.empty() ? "" : ", settings " + step.settings));
    if (!step.settings.empty() && !checking_ && !opened) CHECK_TRACE("default browser: Windows Settings didn't open");
    if (!step.notice.empty()) ShowNotice(step.notice);
  } else if (id == "checkForUpdates") {
    // The Mac's App ▸ Check for Updates…: the feed, then a newer release's installer (src/shell/updates.cc).
    CheckForUpdates(true);
  } else if (id == "about" || id == "aboutUpdates") {
    // The Mac's Argo ▸ About; the menu's Check for updates… is the same window, checking.
    AboutWindow::Open(checking_, id == "aboutUpdates");
  } else if (id == "releaseNotes") {
    if (const std::string notes = UpdateReleasesPage(); !notes.empty()) OpenTab(notes);
  } else if (id == "restartToUpdate") {
    // The Mac's update banner's Restart: a ready update installs now, and Argo opens again after it.
    const bool restarting = RestartToUpdate();
    CHECK_TRACE("update: restart " << (restarting ? "installs" : "has nothing ready"));
    if (!restarting) ShowNotice("No update is ready yet");
  } else if (id == "essentialShortcuts") {
    // Help ▸ Essential Keyboard Shortcuts.
    EssentialsWindow::Open(checking_);
  } else if (id == "editShortcuts") {
    OpenShortcuts();
  } else if (id == "joinNextMeeting") {
    JoinMeeting();
  } else if (id == "newDocument") {
    if (const auto app = core::NewDocumentOf(SpaceProfile())) {
      CHECK_TRACE("new document: " << app->url);
      OpenTab(app->url);
    }
  } else if (id == "siteControls") {
    OpenSiteControls();
  } else if (id == "proofCheck") {
    ProofOnShownPage("focusProof");
  } else if (id == "proofRewrite") {
    ProofOnShownPage("rewriteSelection");
  } else if (id == "proofSite") {
    ToggleProofSite();
  } else if (id == "proofInstruct") {
    ProofOnShownPage("instruct");
  } else if (id == "proofDesk") {
    OpenProofDesk();
  } else if (id == "proofSettings") {
    // The Mac's Argo Proof Settings: its switch is on the settings page.
    RunCommand("settings");
  } else if (id == "toggleFullScreen") {
    ToggleFullScreen();
  } else if (id == "resetSitePermissions") {
    CefRefPtr<CefBrowser> asker = ShownBrowser();
    const std::string url = asker ? asker->GetMainFrame()->GetURL().ToString() : std::string();
    if (PageAsks::ResetSite(asker, url)) {
      CHECK_TRACE("permissions reset for " << core::OriginOf(url));
      ShowNotice(core::HostOf(url) + " will ask again");
    } else {
      ShowNotice("This page has no permissions");
    }
  } else if (id == "privacySnapshot") {
    // View ▸ Privacy Snapshot: what protects the page shown, now.
    const Tab* shown = ShownTab();
    if (!shown || shown->url.empty() || !window_) {
      CHECK_TRACE("privacy snapshot: no page");
      return;
    }
    PrivacySnapshot::Open(window_, core::PrivacySnapshotFor(shown->url, incognito_), checking_);
  } else if (id == "quit") {
    CHECK_TRACE("quit with " << OpenWindows().size() << " windows");
    AskToQuit([] { Quit(); });
  } else if (id == "newSpace") {
    const std::string space = core::AddSpace();
    if (space.empty()) return;
    SpacesChanged();
    SwitchSpace(space);
    OpenSpaceEditor();
  } else if (id == "linkRoutes") {
    OpenLinkRoutes();
  } else if (id == "agents") {
    StopZap();
    OpenAgentsPage(boost_token_, window_ ? window_->GetBoundsInScreen() : CefRect());
  } else if (id == "editTheme") {
    OpenThemeEditor();
  } else if (id == "editSpace") {
    OpenSpaceEditor();
  } else if (id == "newProfile") {
    // The editor, with New profile chosen and its name to type.
    OpenSpaceEditor();
    if (space_profile_ && space_profile_->IsVisible()) {
      chosen_profile_ = profiles_.size();
      RefreshProfileChoice();
      space_profile_name_->RequestFocus();
    }
  } else if (id == "deleteSpace") {
    AskDeleteSpace();
  } else if (id == "manageSpaces") {
    OpenManageSpaces();
  } else if (id == "closeTab") {
    if (!ClosePicked() && shown_) CloseTab(shown_);
  } else if (id == "pinTab") {
    if (page) MoveToSection(tab->id, tab->section == "pinned" ? "today" : "pinned");
  } else if (id.rfind("spaceEngine:", 0) == 0) {
    // The shown space searches with its own engine ("" for the settings' one).
    if (core::SetSpaceEngine(space_, id.substr(12))) SpacesChanged();
  } else if (id == "newFolder") {
    NewFolder();
  } else if (id == "newLiveFolder") {
    OpenNewLiveFolder();
  } else if (id == "renameFolder") {
    // The shown tab's folder, or the last one.
    std::string folder = tab ? tab->parent : std::string();
    if (folder.empty() && !folders_.empty()) folder = folders_.back().id;
    OpenFolderEditor(folder);
  } else if (id == "appearanceAutomatic" || id == "appearanceLight" || id == "appearanceDark") {
    ApplySetting("websiteAppearance", id == "appearanceLight" ? "light" : id == "appearanceDark" ? "dark" : "automatic");
  } else if (id == "resetSpaceTabs") {
    ResetSpaceTabs();
  } else if (id == "nextSplitPane" || id == "previousSplitPane") {
    CycleSplitPane(id == "nextSplitPane" ? 1 : -1);
  } else if (id == "goBack" || id == "goForward") {
    if (browser) {
      const bool can = id == "goBack" ? browser->CanGoBack() || (tab && (!tab->earlier.empty() || BackTarget(*tab)))
                                      : browser->CanGoForward();
      CHECK_TRACE((id == "goBack" ? "go back" : "go forward") << (can ? "" : ": nowhere to go"));
      if (id == "goBack") GoBack(browser); else browser->GoForward();
    }
  } else if (id == "copySplitReferences") {
    CopySplitReferences();
  } else if (id == "capturePage") {
    if (page) CaptureArea();
  } else if (id == "captureFullPage" || id == "capturePortrait") {
    if (page) CapturePage(id == "capturePortrait");
  } else if (id == "resetTab") {
    ResetPinnedTab(shown_);
  } else if (id == "tidyTabs") {
    TidyTabs();
  } else if (id == "collapsePinned") {
    TogglePinnedCollapsed();
  } else if (id == "collapseAllFolders" || id == "expandAllFolders") {
    SetAllFoldersOpen(id == "expandAllFolders");
  } else if (id == "favoriteTab") {
    if (page) MoveToSection(tab->id, tab->section == "favorite" ? "today" : "favorite");
  } else if (id == "reopenClosedTab") {
    // The newest tab in the archive, in a new tab.
    if (const auto closed = core::RestoreLastClosedTab(space_)) {
      CHECK_TRACE("restored closed tab " << closed->first.substr(0, 80));
      OpenTab(closed->first);
    }
  } else if (id == "renameTab") {
    if (page) OpenTabEditor(tab->id);
  } else if (id == "changeTabIcon") {
    if (page) OpenTabIconEditor(tab->id);
  } else if (id == "useSiteIcon") {
    if (page) SetTabIcon(*tab, std::string());
  } else if (id == "muteTab") {
    if (page) SetMuted(*tab, !tab->muted);
  } else if (id == "duplicateTab") {
    if (page) DuplicateTab(tab->id);
  } else if (id == "revealTab") {
    RevealShownTab();
  } else if (id == "clearToday") {
    // Today's tabs go to the archive, and a start page stays.
    std::vector<int> today;
    for (const Tab& t : tabs_) {
      if (t.section == "today") today.push_back(t.id);
    }
    NewTab(std::string());
    for (int closing : today) CloseTab(closing, "clear");
  } else if (id == "find") {
    ShowFindBar();
  } else if (id == "viewDownloads") {
    ShowDownloads(true);
  } else if (id == "shareFavorites") {
    // Settings ▸ Tabs ▸ Share Favorites, turned on or off.
    SaveTabs();
    const bool on = !core::SharedFavoritesOn();
    if (core::SetSharedFavorites(on)) {
      CHECK_TRACE("favorites " << (on ? "shared" : "per space"));
      FavoritesReshaped();
    }
  } else if (id == "viewArchive") {
    // View History (the Mac's id for it): Argo's own page of history.json, in a new tab.
    const std::vector<core::HistoryRow> visited = core::VisitedPages(1000);
    CHECK_TRACE("view history, " << visited.size() << " pages");
    OpenTab(core::HistoryPageUrl(visited));
  } else if (id == "taskManager") {
    OpenTaskManager();
  } else if (id == "openLibrary") {
    OpenLibrary("downloads");
  } else if (id == "viewMedia") {
    OpenLibrary("media");
  } else if (id == "toggleDeveloperMode") {
    ToggleDeveloperMode();
  } else if (id == "argoSpeakGuide") {
    // The Mac's Open Argo Speak Guide: Settings, where Speak's guide and its model are.
    OpenSettings();
  } else if (id == "pageLens") {
    // After the bar has given the keys back, as the Mac runs it once the palette yields.
    CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self) { self->TogglePageLens(); },
                                              CefRefPtr<BrowserWindow>(this)), 100);
  } else if (id == "openBlockedPopups") {
    OpenBlockedPopups(shown_, std::nullopt);
  } else if (id == "popupsSite") {
    TogglePopupsSite();
  } else if (id == "argoAskPage" || id == "argoSummarizePage") {
    OpenAskPage(id == "argoSummarizePage");
  } else if (id == "viewBoosts") {
    OpenLibrary("boosts");
  } else if (id == "newBoost") {
    OpenBoostEditor(std::string());
  } else if (id == "showArchive") {
    // View Archive…: Argo's own page of archive.json, in a new tab, as the Mac's Library shows it.
    const std::vector<core::HistoryRow> archived = core::ArchivedTabs(1000);
    CHECK_TRACE("view archive, " << archived.size() << " tabs");
    OpenTab(core::ArchivePageUrl(archived));
  } else if (id == "clearArchive") {
    const int cleared = core::ClearArchive();
    CHECK_TRACE("cleared the archive, " << cleared << " tabs");
  } else if (id == "clearHistory") {
    AskClearHistory();
  } else if (id == "changeProfile") {
    OpenSpaceEditor();
    CHECK_TRACE("change profile: " << (space_panel_ && space_panel_->IsVisible() ? "the space's editor" : "no space"));
  } else if (id == "share") {
    // The Mac's File ▸ Share…: Windows' Share window with the page's link. The website check stops short of the window.
    if (page && window_) {
      const std::string shared = SharePage(window_, tab->name.empty() ? tab->title : tab->name, tab->url, !checking_);
      CHECK_TRACE("share: " << shared << " " << tab->url.substr(0, 80));
      if (shared != "shared" && shared != "ready") ShowNotice("Couldn\xE2\x80\x99t share: " + shared);
    }
  } else if (id == "languageSettings") {
    OpenLanguages();
  } else if (id == "clearBrowsingData") {
    AskClearHistory(true);
  } else if (id == "toggleSidebar") {
    ToggleSidebar();
  } else if (id == "toggleToolbar") {
    ToggleToolbarSetting("showToolbar");
  } else if (id == "autoHideToolbar") {
    ToggleToolbarSetting("autoHideToolbar");
  } else if (id == "copyURL") {
    if (Picked().size() > 1) RunPicked("copyLinks");
    else if (page) CopyToClipboard(core::CleanUrl(tab->url));
  } else if (id == "copyURLMarkdown") {
    if (page) {
      const std::string link = core::MarkdownLink(tab->name, tab->title, tab->url);
      const bool copied = CopyToClipboard(link);
      CHECK_TRACE("copied " << (copied ? "" : "nothing, the clipboard refused: ") << link);
    }
  } else if (id == "copyURLQuote") {
    if (page && browser) CopyURLAsQuote(browser, tab->url);
  } else if (id == "pasteAndGo") {
    PasteAndGo(nullptr);  // the bar has closed: nothing is being typed
  } else if (id == "print") {
    if (host) host->Print();
  } else if (id == "reload") {
    if (browser) browser->Reload();
  } else if (id == "hardReload") {
    if (browser) browser->ReloadIgnoreCache();
  } else if (id == "clearCache" || id == "clearCookies") {
    if (page) ClearSiteDataAndReload(id == "clearCookies");
  } else if (id == "zoomIn" || id == "zoomOut" || id == "resetZoom") {
    Zoom(id == "zoomIn" ? core::ZoomStep::kIn : id == "zoomOut" ? core::ZoomStep::kOut : core::ZoomStep::kReset);
  } else if (id == "viewSource") {
    if (page) OpenTab("view-source:" + tab->url);
  } else if (id == "useSelectionForFind") {
    if (page) UseSelectionForFind();
  } else if (id == "jumpToSelection") {
    if (page && browser) {
      browser->GetMainFrame()->ExecuteJavaScript(core::kJumpToSelectionScript, browser->GetMainFrame()->GetURL(), 0);
      CHECK_TRACE("jump to selection");
    }
  } else if (id == "devTools") {
    if (browser) RunDevTools(browser, DevToolsCommand::kToggle, checking_);
  } else if (id == "jsConsole") {
    if (browser) RunDevTools(browser, DevToolsCommand::kConsole, checking_);
  } else if (id == "inspectElement") {
    if (browser) RunDevTools(browser, DevToolsCommand::kInspect, checking_);
  } else if (id == "pictureInPicture") {
    if (page) PictureInPicture();
  } else if (id == "pauseAllMedia") {
    PauseAllMedia();
  } else if (id == "savePageAs") {
    SavePageAs();
  } else if (id == "lookoutSite") {
    ToggleLookoutSite();
  } else if (id == "keepActiveSite") {
    ToggleKeepActiveSite();
  } else if (id == "thirdPartiesSite") {
    ToggleThirdPartiesSite();
  } else if (id == "siteShieldSite") {
    if (page && browser) ToggleSiteShield(browser, tab->url);
  }
}

void BrowserWindow::SendDevTools(CefRefPtr<CefBrowser> browser, const std::string& method,
                                 CefRefPtr<CefDictionaryValue> params,
                                 std::function<void(CefRefPtr<CefDictionaryValue>)> answered) {
  const int ask = next_evaluation_++;
  CefRefPtr<DevToolsReply> reply = new DevToolsReply(
      [self = CefRefPtr<BrowserWindow>(this), ask, answered](bool ok, std::string result) {
        self->evaluating_.erase(ask);
        CefRefPtr<CefDictionaryValue> answer;
        if (ok) {
          if (CefRefPtr<CefValue> parsed = CefParseJSON(result, JSON_PARSER_RFC);
              parsed && parsed->GetType() == VTYPE_DICTIONARY) {
            // A copy: what's taken from `parsed` is only a view of it, and goes invalid with it.
            answer = parsed->GetDictionary()->Copy(false);
          }
        }
        answered(answer);
      });
  evaluating_[ask] = browser->GetHost()->AddDevToolsMessageObserver(reply);
  const int sent = browser->GetHost()->ExecuteDevToolsMethod(0, method, params);
  if (sent) {
    reply->Await(sent);
  } else {
    evaluating_.erase(ask);
    answered(nullptr);
  }
}

void BrowserWindow::WatchSignIn(CefRefPtr<CefBrowser> browser, const std::string& url) {
  if (!url.starts_with("https://") && !url.starts_with("http://")) return;
  const std::string host = core::HostOf(url);
  // Decided before the visit is recorded, or the page's own visit would make its site one the person uses.
  const std::optional<core::Lookalike> found = core::LookalikeFor(host);
  const std::string watch = core::PasswordWatchScript(found.has_value());
  if (watch.empty()) return;
  if (found) CHECK_TRACE("sign-in guard: " << host << " looks like " << found->real_site << ", watching");
  // In a world of Argo's own in the top frame, which the page can't see or reach, as the Mac's PageScript.world.
  CefRefPtr<BrowserWindow> self(this);
  SendDevTools(browser, "Page.getFrameTree", CefDictionaryValue::Create(),
               [self, browser, url, watch, found](CefRefPtr<CefDictionaryValue> tree) {
    CefRefPtr<CefDictionaryValue> frame_tree = tree ? tree->GetDictionary("frameTree") : nullptr;
    CefRefPtr<CefDictionaryValue> frame = frame_tree ? frame_tree->GetDictionary("frame") : nullptr;
    if (!frame) return;
    CefRefPtr<CefDictionaryValue> world = CefDictionaryValue::Create();
    world->SetString("frameId", frame->GetString("id"));
    world->SetString("worldName", "argo-sign-in");
    self->SendDevTools(browser, "Page.createIsolatedWorld", world,
                       [self, browser, url, watch, found](CefRefPtr<CefDictionaryValue> made) {
      if (!made || made->GetType("executionContextId") != VTYPE_INT) return;
      self->ArmSignInWatch(browser, url, watch, made->GetInt("executionContextId"), found);
    });
  });
}

void BrowserWindow::ArmSignInWatch(CefRefPtr<CefBrowser> browser, const std::string& url, const std::string& watch,
                                   int context, std::optional<core::Lookalike> lookalike) {
  CefRefPtr<CefDictionaryValue> params = CefDictionaryValue::Create();
  params->SetString("expression", watch);
  params->SetInt("contextId", context);
  params->SetBool("returnByValue", true);
  params->SetBool("awaitPromise", true);
  CefRefPtr<BrowserWindow> self(this);
  SendDevTools(browser, "Runtime.evaluate", params,
               [self, browser, url, watch, context, lookalike](CefRefPtr<CefDictionaryValue> answer) {
    CefRefPtr<CefDictionaryValue> inner = answer ? answer->GetDictionary("result") : nullptr;
    if (!inner || inner->GetType("value") != VTYPE_STRING) return;
    // Still the same page: a page left (or its world gone) answers nothing more.
    if (browser->GetMainFrame()->GetURL().ToString() != url || !self->window_) return;
    const std::string value = inner->GetString("value");
    const std::string host = core::HostOf(url);
    if (value == "focus" && lookalike) {
      // Once a run for each site, as the Mac warns.
      static std::set<std::string> warned;
      if (warned.insert(host).second) {
        if (self->checking_) LOG(WARNING) << "check: sign-in guard: a password field on " << host;
        const std::string real = "https://" + lookalike->real_site + "/";
        SignInWarning::Open(self->window_, lookalike->title, lookalike->detail, lookalike->go, lookalike->stay,
                            self->checking_, [browser, real](bool go) {
          if (go) browser->GetMainFrame()->LoadURL(real);
        });
      }
    } else if (value.starts_with("typed:") && value.size() > 6) {
      self->PasswordTyped(browser, url, value.substr(6));
    } else {
      return;
    }
    // Once more for the next field, on the same page.
    self->ArmSignInWatch(browser, url, watch, context, lookalike);
  });
}

void BrowserWindow::PasswordTyped(CefRefPtr<CefBrowser> browser, const std::string& url,
                                  const std::string& password) {
  // Familiar as the shield sees it now, on the UI thread, as the Mac asks SiteShieldControl.
  const bool familiar = !core::ShieldFor(url).shielded;
  const std::string host = core::HostOf(url);
  if (checking_) {
    // Never the password itself.
    LOG(WARNING) << "check: sign-in guard: a password typed on " << host << (familiar ? ", a familiar site" : "");
  }
  CefRefPtr<BrowserWindow> self(this);
  std::function<void()> check = [self, browser, url, password, familiar, host]() {
    // PBKDF2 for each hash kept: off the UI thread.
    const core::PasswordAnswer answer = core::PasswordTyped(url, password, familiar);
    std::function<void()> shown = [self, browser, url, host, answer]() {
      if (self->checking_) {
        if (answer.saved) LOG(WARNING) << "check: sign-in guard: kept a check for " << host;
        if (!answer.save_failed.empty()) LOG(WARNING) << "check: sign-in guard: " << answer.save_failed;
      }
      if (!answer.reused || !self->window_) return;
      // Once a run for each site and the site it's used on, as the Mac warns.
      static std::set<std::string> warned;
      if (!warned.insert(host + " " + answer.other_site).second) return;
      SignInWarning::Open(self->window_, answer.title, answer.detail, answer.ok, std::string(), self->checking_,
                          [](bool) {});
    };
    CefPostTask(TID_UI, base::BindOnce([](std::function<void()> f) { f(); }, std::move(shown)));
  };
  CefPostTask(TID_FILE_USER_BLOCKING, base::BindOnce([](std::function<void()> f) { f(); }, std::move(check)));
}

void BrowserWindow::EvaluateInPage(CefRefPtr<CefBrowser> browser, const std::string& expression,
                                   std::function<void(CefRefPtr<CefValue>)> answered) {
  CefRefPtr<CefDictionaryValue> params = CefDictionaryValue::Create();
  params->SetString("expression", expression);
  params->SetBool("returnByValue", true);
  params->SetBool("awaitPromise", true);
  params->SetBool("userGesture", true);
  SendDevTools(browser, "Runtime.evaluate", params, [answered](CefRefPtr<CefDictionaryValue> answer) {
    // {"result":{"type":"string","value":"ok"}}; a thrown error has no "value".
    CefRefPtr<CefValue> value;
    if (answer) {
      CefRefPtr<CefDictionaryValue> inner = answer->GetDictionary("result");
      if (inner && inner->HasKey("value")) value = inner->GetValue("value")->Copy();
    }
    answered(value);
  });
}

namespace {

// Hands the place picked for Save Page As back to the window, with the page it was for.
class SavePageDialog : public CefRunFileDialogCallback {
 public:
  SavePageDialog(CefRefPtr<BrowserWindow> window, CefRefPtr<CefBrowser> browser) : window_(window), browser_(browser) {}
  void OnFileDialogDismissed(const std::vector<CefString>& paths) override {
    if (!paths.empty()) window_->SavePageTo(browser_, paths.front().ToString());
  }

 private:
  CefRefPtr<BrowserWindow> window_;
  CefRefPtr<CefBrowser> browser_;
  IMPLEMENT_REFCOUNTING(SavePageDialog);
};

class ExportSpacesDialog : public CefRunFileDialogCallback {
 public:
  explicit ExportSpacesDialog(CefRefPtr<BrowserWindow> window) : window_(window) {}
  void OnFileDialogDismissed(const std::vector<CefString>& paths) override {
    if (!paths.empty()) window_->ExportSpacesTo(paths.front().ToString());
  }

 private:
  CefRefPtr<BrowserWindow> window_;
  IMPLEMENT_REFCOUNTING(ExportSpacesDialog);
};

// Today, as `format` (strftime) says it.
std::string Today(const char* format) {
  const std::time_t now = std::time(nullptr);
  std::tm local{};
#if defined(_WIN32)
  localtime_s(&local, &now);
#else
  localtime_r(&now, &local);
#endif
  char text[64] = {};
  return std::string(text, std::strftime(text, sizeof(text), format, &local));
}

}  // namespace

void BrowserWindow::SavePageAs() {
  Tab* tab = ShownTab();
  CefRefPtr<CefBrowser> browser = ShownBrowser();
  if (!tab || !browser || tab->url.empty() || core::IsBuiltInPage(tab->url)) return;
  const std::string name = core::SavePageName(tab->title);
  // The website check saves without the dialog, into its own folder.
  if (checking_) {
    if (const char* folder = std::getenv("ARGO_TEST_SAVE_FOLDER")) {
      SavePageTo(browser, core::PathToUtf8(core::PathFromUtf8(folder) / core::PathFromUtf8(name)));
      return;
    }
  }
  const std::string suggested = core::PathToUtf8(DownloadsFolder() / core::PathFromUtf8(name));
  browser->GetHost()->RunFileDialog(FILE_DIALOG_SAVE, "Save Page As", suggested, {".mhtml", ".html"},
                                    new SavePageDialog(this, browser));
}

void BrowserWindow::SavePageTo(CefRefPtr<CefBrowser> browser, const std::string& path) {
  const bool single = core::SavePageSingleFile(path);
  CefRefPtr<CefDictionaryValue> params = CefDictionaryValue::Create();
  if (single) {
    params->SetString("format", "mhtml");
  } else {
    params->SetString("expression", "'<!DOCTYPE html>\\n'+document.documentElement.outerHTML");
    params->SetBool("returnByValue", true);
  }
  SendDevTools(browser, single ? "Page.captureSnapshot" : "Runtime.evaluate", params,
               [self = CefRefPtr<BrowserWindow>(this), path, single](CefRefPtr<CefDictionaryValue> answer) {
    std::string text;
    if (answer && single) {
      text = answer->GetString("data").ToString();
    } else if (answer) {
      if (CefRefPtr<CefDictionaryValue> inner = answer->GetDictionary("result")) text = inner->GetString("value").ToString();
    }
    bool saved = false;
    if (!text.empty()) {
      std::ofstream out(core::PathFromUtf8(path), std::ios::binary | std::ios::trunc);
      out.write(text.data(), static_cast<std::streamsize>(text.size()));
      saved = static_cast<bool>(out);
    }
    if (!saved) LOG(WARNING) << "save page failed: " << (text.empty() ? "no data" : "couldn't write the file");
    CHECK_TRACE_OF(self, "saved page " << (saved ? "" : "failed ") << (single ? "mhtml " : "html ") << text.size()
                   << " bytes to " << path);
    // The Mac's toasts.
    if (self->window_) self->ShowNotice(saved ? "Page Saved" : "Couldn\xE2\x80\x99t Save the Page");
  });
}

void BrowserWindow::ExportSpaces() {
  CefRefPtr<CefBrowser> browser = ShownBrowser();
  if (!browser || !core::ArgoCoreLoaded() || own_space_) return;
  const std::string name = "Argo Spaces " + Today("%Y-%m-%d") + ".html";
  if (checking_) {
    if (const char* folder = std::getenv("ARGO_TEST_SAVE_FOLDER")) {
      ExportSpacesTo(core::PathToUtf8(core::PathFromUtf8(folder) / core::PathFromUtf8(name)));
      return;
    }
  }
  browser->GetHost()->RunFileDialog(FILE_DIALOG_SAVE, "Export Spaces", core::PathToUtf8(DownloadsFolder() / core::PathFromUtf8(name)),
                                    {".html"}, new ExportSpacesDialog(this));
}

void BrowserWindow::ExportSpacesTo(const std::string& path) {
  for (BrowserWindow* window : OpenWindows()) window->SaveTabs();
  const std::string html = core::ExportedSpaces(Today("%d %B %Y"));
  const std::filesystem::path file = core::PathFromUtf8(path);
  bool saved = false;
  if (!html.empty()) {
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(html.data(), static_cast<std::streamsize>(html.size()));
    out.close();
    saved = static_cast<bool>(out);
  }
  if (!saved) LOG(WARNING) << "export spaces failed: " << (html.empty() ? "nothing to write" : "couldn't write the file");
  CHECK_TRACE("exported spaces " << (saved ? "" : "failed ") << html.size() << " bytes");
  if (window_) ShowNotice(saved ? "Spaces Exported" : "Couldn\xE2\x80\x99t Export Spaces");
  if (saved && !checking_) ShowInFolder(file);
}

void BrowserWindow::PictureInPicture() {
  CefRefPtr<CefBrowser> browser = ShownBrowser();
  if (!browser) return;
  EvaluateInPage(browser, core::PictureInPictureScript(), [self = CefRefPtr<BrowserWindow>(this)](CefRefPtr<CefValue> value) {
    std::optional<std::string> answer;
    if (value && value->GetType() == VTYPE_STRING) answer = value->GetString().ToString();
    const std::string note = core::PictureInPictureNote(answer ? &*answer : nullptr);
    if (!note.empty()) LOG(WARNING) << "picture in picture: the page " << note;
    if (self->checking_) {
      LOG(WARNING) << "check: picture in picture: " << (note.empty() ? std::string("entered") : note);
    }
  });
}

void BrowserWindow::LeaveVideoTab(Tab& tab) {
  CefRefPtr<CefBrowser> browser = tab.view ? tab.view->GetBrowser() : nullptr;
  if (!browser || tab.unloading || core::IsBuiltInPage(tab.url)) return;
  const std::string script = core::AutoPictureInPictureScript(tab.url);
  if (script.empty()) return;
  tab.video_out = true;
  EvaluateInPage(browser, script, [self = CefRefPtr<BrowserWindow>(this), browser, id = tab.id](CefRefPtr<CefValue> value) {
    const std::string answer = value && value->GetType() == VTYPE_STRING ? value->GetString().ToString() : std::string();
    if (answer != "ok") {
      // No video playing aloud, which is most tabs, or the page said no.
      if (Tab* left = self->FindHeldTab(id)) left->video_out = false;
      self->AskPlaying();  // it counted as on screen till now: a song in it gets its card
      if (!answer.empty() && answer != "none") LOG(WARNING) << "automatic picture in picture: the page refuses: " << answer;
      return;
    }
    CHECK_TRACE_OF(self, "automatic picture in picture: out");
    // Back on the tab before the page answered.
    if (Tab* left = self->FindTab(id); left && self->PageShown(browser)) {
      left->video_out = true;
      self->VideoComesHome(*left);
    }
  });
}

void BrowserWindow::VideoComesHome(Tab& tab) {
  if (!std::exchange(tab.video_out, false)) return;
  CefRefPtr<CefBrowser> browser = tab.view ? tab.view->GetBrowser() : nullptr;
  if (!browser) return;
  EvaluateInPage(browser, "document.pictureInPictureElement ? document.exitPictureInPicture().then(() => 'home', () => '') : ''",
                 [self = CefRefPtr<BrowserWindow>(this)](CefRefPtr<CefValue> value) {
    if (value && value->GetType() == VTYPE_STRING && value->GetString() == "home") {
      CHECK_TRACE_OF(self, "automatic picture in picture: home");
    }
  });
}

void BrowserWindow::ToggleAutoPictureInPictureSite() {
  const Tab* tab = ShownTab();
  if (!tab || !core::ChangeSetting("autoPictureInPictureSite", tab->url)) return;
  const bool on = !core::AutoPictureInPictureScript(tab->url).empty();
  CHECK_TRACE("automatic picture in picture " << (on ? "on" : "off") << " for " << core::HostOf(tab->url));
  ShowNotice(on ? "Videos pop out when you leave this site" : "Videos stay in the page on this site");
}

void BrowserWindow::CopyURLAsQuote(CefRefPtr<CefBrowser> browser, const std::string& url) {
  // The page's selection, as the Mac asks for it (PageCommands.copyURLAsQuote).
  EvaluateInPage(browser, "getSelection().toString()", [self = CefRefPtr<BrowserWindow>(this), url](CefRefPtr<CefValue> value) {
    const std::string selection = value && value->GetType() == VTYPE_STRING ? value->GetString().ToString() : std::string();
    const std::string quote = core::QuoteLink(selection, url);
    if (quote.empty()) {
      CHECK_TRACE_OF(self, "quote: nothing selected");
      self->ShowNotice("Select Text to Copy as a Quote");
      return;
    }
    const bool copied = CopyToClipboard(quote);
    CHECK_TRACE_OF(self, "quote " << (copied ? "copied: " : "not copied, the clipboard refused: ") << quote);
    self->ShowNotice(copied ? "Copied URL as Quote" : "Couldn\xE2\x80\x99t Copy the Quote");
  });
}

void BrowserWindow::PauseAllMedia() {
  // Every loaded page Argo holds: each window's tabs and the spaces it keeps parked.
  // A favorite or pinned tab that isn't loaded has nothing to pause, and stays so.
  std::vector<CefRefPtr<CefBrowser>> pages;
  auto add = [&pages](const std::vector<Tab>& tabs) {
    for (const Tab& tab : tabs) {
      if (!tab.view || tab.unloading) continue;
      if (CefRefPtr<CefBrowser> browser = tab.view->GetBrowser()) pages.push_back(browser);
    }
  };
  for (BrowserWindow* window : OpenWindows()) {
    add(window->tabs_);
    for (const auto& [space, parked] : window->parked_) add(parked.tabs);
  }
  struct Run {
    std::vector<std::string> answers;
    size_t left = 0;
    bool done = false;
  };
  auto run = std::make_shared<Run>();
  run->answers.assign(pages.size(), "-");
  run->left = pages.size();
  auto finish = [self = CefRefPtr<BrowserWindow>(this), run, count = pages.size()]() {
    if (std::exchange(run->done, true)) return;
    std::string lines;
    for (const std::string& line : run->answers) lines += (lines.empty() ? "" : "\n") + line;
    const std::string toast = core::PauseMediaToast(lines);
    LOG(INFO) << "pause all media: " << count << " pages, " << toast;
    CHECK_TRACE_OF(self, "pause all media: " << toast << " (" << count << " pages: " << (lines.empty() ? "-" : lines) << ")");
    if (self->window_) self->ShowNotice(toast);
  };
  if (pages.empty()) {
    finish();
    return;
  }
  // A page that never answers (a hung renderer, one closing) counts as not having
  // answered after 1.5 s, as the Mac's engine waits for frames.
  CefPostDelayedTask(TID_UI, base::BindOnce([](std::function<void()> f) { f(); }, std::function<void()>(finish)), 1500);
  const std::string script = core::PauseMediaScript();
  for (size_t n = 0; n < pages.size(); ++n) {
    EvaluateInPage(pages[n], script, [run, n, finish](CefRefPtr<CefValue> value) {
      if (value && value->GetType() != VTYPE_LIST) {
        LOG(WARNING) << "check: pause all media: a page answered " << CefWriteJSON(value, JSON_WRITER_DEFAULT).ToString();
      }
      if (value && value->GetType() == VTYPE_LIST && value->GetList()->GetSize() == 2) {
        CefRefPtr<CefListValue> counts = value->GetList();
        run->answers[n] = std::to_string(counts->GetInt(0)) + "\t" + std::to_string(counts->GetInt(1));
      }
      if (--run->left == 0) finish();
    });
  }
}

void BrowserWindow::ClearCookiesAndCache() {
  // Cookies in every profile a space uses (the default one too), and the engine's cache through one page of each
  // window (Network.clearBrowserCache clears the profile's whole cache, as the Mac's does).
  std::set<std::string> profiles;
  for (const core::SpaceInfo& space : core::LoadSpaces()) {
    if (!space.profile.empty()) profiles.insert(space.profile);
  }
  int stores = 0;
  if (CefRefPtr<CefCookieManager> cookies = CefCookieManager::GetGlobalManager(nullptr)) {
    stores += cookies->DeleteCookies(CefString(), CefString(), nullptr) ? 1 : 0;
  }
  for (const std::string& profile : profiles) {
    CefRefPtr<CefRequestContext> context = ProfileContext(profile);
    CefRefPtr<CefCookieManager> cookies = context ? context->GetCookieManager(nullptr) : nullptr;
    if (cookies) stores += cookies->DeleteCookies(CefString(), CefString(), nullptr) ? 1 : 0;
  }
  int caches = 0;
  for (BrowserWindow* window : OpenWindows()) {
    if (window->incognito_) continue;
    for (const Tab& tab : window->tabs_) {
      if (!tab.view) continue;
      CefRefPtr<CefBrowser> browser = tab.view->GetBrowser();
      if (!browser) continue;
      caches += browser->GetHost()->ExecuteDevToolsMethod(0, "Network.clearBrowserCache", nullptr) ? 1 : 0;
      break;
    }
  }
  CHECK_TRACE("cleared browsing data: cookies in " << stores << " profiles, cache through " << caches << " windows");
}

void BrowserWindow::ClearSiteDataAndReload(bool cookies) {
  const Tab* tab = ShownTab();
  CefRefPtr<CefBrowser> browser = ShownBrowser();
  if (!tab || !browser) return;
  // Cookies for the page's own origin, or the engine's whole cache (the Mac's
  // Network.clearBrowserCache clears the profile's, not only the site's).
  const std::string origin = core::OriginOf(tab->url);
  if (origin.empty()) return;
  CefRefPtr<CefDictionaryValue> params = CefDictionaryValue::Create();
  if (cookies) {
    params->SetString("origin", origin);
    params->SetString("storageTypes", "cookies");
  }
  const int id = browser->GetIdentifier();
  CefRefPtr<SiteDataCleared> observer = new SiteDataCleared(
      cookies ? "cookies of " + origin : std::string("the cache"),
      [self = CefRefPtr<BrowserWindow>(this), id]() { self->clearing_.erase(id); });
  clearing_[id] = browser->GetHost()->AddDevToolsMessageObserver(observer);
  const int sent = browser->GetHost()->ExecuteDevToolsMethod(
      0, cookies ? "Storage.clearDataForOrigin" : "Network.clearBrowserCache", params);
  if (sent) {
    observer->Await(sent);
  } else {
    clearing_.erase(id);
    browser->Reload();
  }
  CHECK_TRACE("clearing " << (cookies ? "cookies" : "cache") << (sent ? "" : ": the engine refused"));
}

namespace {

std::string StringPreference(CefRefPtr<CefPreferenceManager> prefs, const char* name) {
  CefRefPtr<CefValue> value = prefs ? prefs->GetPreference(name) : nullptr;
  return value && value->GetType() == VTYPE_STRING ? value->GetString().ToString() : std::string();
}

// What the engine holds now: Local State's Secure DNS and the profile's spell check.
core::EngineSettings EngineNow(CefRefPtr<CefRequestContext> context) {
  core::EngineSettings engine;
  if (CefRefPtr<CefPreferenceManager> global = CefPreferenceManager::GetGlobalPreferenceManager()) {
    engine.dns_mode = StringPreference(global, "dns_over_https.mode");
    engine.dns_templates = StringPreference(global, "dns_over_https.templates");
    engine.dns_managed = global->HasPreference("dns_over_https.mode") && !global->CanSetPreference("dns_over_https.mode");
  }
  if (!context) context = CefRequestContext::GetGlobalContext();
  CefRefPtr<CefValue> spell = context ? context->GetPreference("browser.enable_spellchecking") : nullptr;
  if (spell && spell->GetType() == VTYPE_BOOL) engine.spell_check = spell->GetBool();
  return engine;
}

}  // namespace

// static
std::vector<core::SettingRow> BrowserWindow::SettingsRowsWithModel(CefRefPtr<CefRequestContext> context,
                                                                    const std::string& profile) {
  std::vector<core::SettingRow> rows = core::SettingsRows(profile);
  for (core::SettingRow& row : rows) {
    if (row.key == "askOnPage") row.detail += " " + core::MaxExplanation(ModelBridge::State());
    // How much that kept from loading, as the Mac's quiet line under the same switch.
    if (row.key == "blockAdsAndTrackers") {
      if (const std::string saved = RequestFilter::KeepSavings(); !saved.empty()) row.detail += " " + saved;
    }
  }
  // Secure DNS and spell check go before Data, after every row the page had before them.
  const std::vector<core::SettingRow> engine = core::EngineSettingsRows(EngineNow(context));
  auto data = std::find_if(rows.begin(), rows.end(), [](const core::SettingRow& row) { return row.key == "clearHistory"; });
  rows.insert(data, engine.begin(), engine.end());
  // Speak goes after them, before Data.
  const std::vector<core::SettingRow> speak = SpeakSettingsRows();
  data = std::find_if(rows.begin(), rows.end(), [](const core::SettingRow& row) { return row.key == "clearHistory"; });
  rows.insert(data, speak.begin(), speak.end());
  return rows;
}

void BrowserWindow::ApplyEngineSetting(const std::string& key, const std::string& value) {
  CefString error;
  bool set = false;
  if (key == "secureDNS") {
    const std::optional<std::pair<std::string, std::string>> change = core::SecureDNSChange(value);
    CefRefPtr<CefPreferenceManager> global = CefPreferenceManager::GetGlobalPreferenceManager();
    if (change && global && global->CanSetPreference("dns_over_https.mode")) {
      CefRefPtr<CefValue> mode = CefValue::Create();
      mode->SetString(change->first);
      CefRefPtr<CefValue> templates = CefValue::Create();
      templates->SetString(change->second);
      // The servers first, so the mode never applies to the last choice's.
      set = global->SetPreference("dns_over_https.templates", templates, error) &&
            global->SetPreference("dns_over_https.mode", mode, error);
    }
    const core::EngineSettings now = EngineNow(nullptr);
    CHECK_TRACE("secure dns " << (set ? "set: " : "not set: ") << core::SecureDNSLine(now.dns_mode, now.dns_templates)
                              << (error.empty() ? std::string() : ", " + error.ToString()));
  } else if (key == "spellCheck") {
    const std::optional<bool> on = core::SpellCheckChange(value);
    CefRefPtr<CefRequestContext> context = SpaceContext();
    if (!context) context = CefRequestContext::GetGlobalContext();
    if (on && context) {
      CefRefPtr<CefValue> pref = CefValue::Create();
      pref->SetBool(*on);
      set = context->SetPreference("browser.enable_spellchecking", pref, error);
    }
    CHECK_TRACE("spell check " << (set ? "set: " : "not set: ") << (EngineNow(context).spell_check ? "on" : "off")
                               << (error.empty() ? std::string() : ", " + error.ToString()));
  }
  if (!set) ShowNotice("Couldn\xE2\x80\x99t change this setting");
  RefreshSettingsPages();
}

// static
void BrowserWindow::RefreshSettingsPages() {
  CEF_REQUIRE_UI_THREAD();
  for (BrowserWindow* window : OpenWindows()) {
    for (const Tab& tab : window->tabs_) {
      if (!core::IsSettingsPage(tab.url) || !tab.view) continue;
      if (CefRefPtr<CefBrowser> browser = tab.view->GetBrowser()) {
        browser->GetMainFrame()->LoadURL(
            core::SettingsPageUrl(SettingsRowsWithModel(window->SpaceContext(), window->SpaceProfile()), window->settings_token_));
      }
    }
  }
}

void BrowserWindow::OpenSettings() {
  // One settings page: a tab already showing it comes to the front with today's values.
  const std::string url = core::SettingsPageUrl(SettingsRowsWithModel(SpaceContext(), SpaceProfile()), settings_token_);
  for (const Tab& tab : tabs_) {
    if (!core::IsSettingsPage(tab.url)) continue;
    ShowTab(tab.id);
    if (CefRefPtr<CefBrowser> browser = ShownBrowser()) browser->GetMainFrame()->LoadURL(url);
    return;
  }
  OpenTab(url);
}

void BrowserWindow::OpenLibrary(const std::string& start) {
  std::vector<core::LibraryList> lists;
  library_media_.clear();
  library_media_videos_.clear();
  library_boosts_.clear();
  library_downloads_.clear();
  library_spaces_.clear();
  int thumbs = 0;
  for (const core::LibraryPageInfo& page : core::LibraryPages()) {
    core::LibraryList list{page.id, page.title, page.one, page.many, page.prompt, {}};
    if (page.id == "downloads") {
      // Newest first, those whose files are still there.
      std::vector<core::FinishedDownload> finished = core::DownloadTray(200);
      for (auto it = finished.rbegin(); it != finished.rend(); ++it) {
        list.items.push_back({core::PathToUtf8(core::PathFromUtf8(it->path).filename()), it->subtitle, "", "", 0, false});
        library_downloads_.emplace_back(it->id, it->path);
      }
    } else if (page.id == "media") {
      // The website check lists a folder of its own.
      const char* test_folder = checking_ ? std::getenv("ARGO_TEST_MEDIA_FOLDER") : nullptr;
      const std::vector<core::MediaFile> shown =
          core::LibraryMedia(MediaFolderFiles(core::LibraryFolders(), test_folder ? test_folder : ""), 500);
      for (const core::MediaFile& file : shown) {
        // Windows' small copies for the newest; the rest show their kind.
        std::string thumb = library_media_.size() < 60 ? MediaThumbnail(file.path, 256) : std::string();
        if (!thumb.empty()) ++thumbs;
        list.items.push_back({core::PathToUtf8(core::PathFromUtf8(file.path).filename()), "", "", std::move(thumb),
                              file.date, file.video});
        library_media_.push_back(file.path);
        library_media_videos_.push_back(file.video);
      }
    } else if (page.id == "archive") {
      for (const core::HistoryRow& row : core::ArchivedTabs(1000)) {
        list.items.push_back({row.title, "", row.url, "", row.visited, false});
      }
    } else if (page.id == "boosts") {
      library_boosts_ = core::BoostList();
      for (const core::BoostRow& boost : library_boosts_) {
        list.items.push_back({boost.name, boost.enabled ? boost.host : boost.host + " \xC2\xB7 Off", "", "", 0, false});
      }
    } else if (page.id == "spaces") {
      // A window of its own space can't show another.
      if (!own_space_) {
        for (const core::SpaceInfo& space : spaces_) {
          list.items.push_back({space.emoji.empty() ? space.title : space.emoji + " " + space.title,
                                space.id == space_ ? "Shown in this window" : "", "", "", 0, false});
          library_spaces_.push_back(space.id);
        }
      }
    } else {
      continue;
    }
    lists.push_back(std::move(list));
  }
  CHECK_TRACE("library opened at " << start << ", " << library_downloads_.size() << " downloads, "
                                   << library_media_.size() << " media, " << thumbs << " small copies");
  const std::string url = core::LibraryPageUrl(lists, start, library_token_);
  // One library page: a tab already showing it comes to the front with today's files.
  for (const Tab& tab : tabs_) {
    if (!core::IsLibraryPage(tab.url)) continue;
    ShowTab(tab.id);
    if (CefRefPtr<CefBrowser> browser = ShownBrowser()) browser->GetMainFrame()->LoadURL(url);
    return;
  }
  OpenTab(url);
}

void BrowserWindow::OpenBoostEditor(const std::string& boost) {
  const Tab* tab = ShownTab();
  std::string id = boost;
  if (id.empty()) id = tab ? core::BoostForSite(tab->url) : std::string();
  const std::string state = id.empty() ? std::string() : core::BoostEditorState(id);
  if (state.empty()) {
    // The Mac's toast for a page that isn't a website.
    ShowNotice("Boosts work on websites");
    CHECK_TRACE("boost: not a website");
    return;
  }
  // The site's host, for the pages that take its changes.
  std::string host;
  if (CefRefPtr<CefDictionaryValue> read = [&] {
        CefRefPtr<CefValue> value = CefParseJSON(state, JSON_PARSER_RFC);
        return value && value->GetType() == VTYPE_DICTIONARY ? value->GetDictionary()->Copy(false) : nullptr;
      }()) {
    host = read->GetString("host").ToString();
  }
  const CefRect beside = window_ ? window_->GetBoundsInScreen() : CefRect();
  StopZap();
  CHECK_TRACE("boost editor opened for " << host);
  BoostWindow::Open("Boost", core::BoostEditorPageUrl(state, boost_token_), boost_token_, beside,
                    [self = CefRefPtr<BrowserWindow>(this), id, host](const std::string& key, const std::string& value) {
                      self->BoostChanged(id, host, key, value);
                    });
}

void BrowserWindow::OpenThemeEditor() {
  if (own_space_ || space_.empty()) return;
  const std::string space = space_;
  const std::string state = core::SpaceThemeState(space);
  if (state.empty()) return;
  StopZap();
  const CefRect beside = window_ ? window_->GetBoundsInScreen() : CefRect();
  BoostWindow::Open("Theme color", core::ThemeEditorPageUrl(state, boost_token_), boost_token_, beside,
                    [self = CefRefPtr<BrowserWindow>(this), space](const std::string& key, const std::string& value) {
                      const bool saved = core::ChangeSpaceTheme(space, key, value);
                      if (saved) self->SpacesChanged();
                      CHECK_TRACE_OF(self, "theme: " << key << "=" << value << (saved ? " saved" : " unchanged"));
                      BoostWindow::Run("argoTheme(" + core::SpaceThemeState(space) + ")");
                    });
  CHECK_TRACE("theme editor open");
}

void BrowserWindow::OpenLinkRoutes() {
  const std::string state = core::LinkRoutesState();
  if (state.empty()) return;
  StopZap();
  const CefRect beside = window_ ? window_->GetBoundsInScreen() : CefRect();
  BoostWindow::Open("Air Traffic Control", core::LinkRoutesPageUrl(state, boost_token_), boost_token_, beside,
                    [self = CefRefPtr<BrowserWindow>(this)](const std::string& key, const std::string& value) {
                      if (key != "linkRoutes") return;
                      const bool saved = core::ChangeSetting(key, value);
                      CHECK_TRACE_OF(self, "link routes " << (saved ? "saved" : "unchanged"));
                    });
  CHECK_TRACE("link routes open");
}

void BrowserWindow::OpenBlockLists() {
  const std::string state = core::BlockListsState(std::string(), BlockListsBusy());
  if (state.empty()) return;
  StopZap();
  const CefRect beside = window_ ? window_->GetBoundsInScreen() : CefRect();
  BoostWindow::Open("Block lists", core::BlockListsPageUrl(state, boost_token_), boost_token_, beside,
                    [self = CefRefPtr<BrowserWindow>(this)](const std::string& key, const std::string& hex) {
                      const std::string value = core::TextFromHex(hex);
                      std::string note;
                      bool saved = false;
                      if (key == "update") {
                        UpdateBlockLists();
                      } else {
                        saved = core::ChangeBlockLists(key, value, &note);
                        if (saved) {
                          BlockListsChanged();
                          RefreshSettingsPages();
                        }
                      }
                      CHECK_TRACE_OF(self, "block lists: " << key << (saved ? " saved" : "") << (note.empty() ? "" : ", " + note));
                      BoostWindow::Run("argoLists(" + core::BlockListsState(note, BlockListsBusy()) + ")");
                    });
  // Another page may be in the window by the time a round of fetches ends.
  OnBlockLists([] {
    if (!BoostWindow::IsOpen()) return;
    BoostWindow::Run("window.argoLists&&argoLists(" + core::BlockListsState(std::string(), BlockListsBusy()) + ")");
  });
  CHECK_TRACE("block lists open");
}

void BrowserWindow::OpenShortcuts() {
  const std::string state = core::ShortcutsState(ShortcutActions(), std::string());
  if (state.empty()) return;
  StopZap();
  const CefRect beside = window_ ? window_->GetBoundsInScreen() : CefRect();
  BoostWindow::Open("Keyboard shortcuts", core::ShortcutsPageUrl(state, boost_token_), boost_token_, beside,
                    [self = CefRefPtr<BrowserWindow>(this)](const std::string& key, const std::string& value) {
                      std::string note;
                      const bool saved = core::ChangeShortcuts(ShortcutActions(), key, value, &note);
                      if (saved) {
                        ReloadShortcuts();
                        for (BrowserWindow* window : OpenWindows()) window->SetShortcuts();
                      }
                      CHECK_TRACE_OF(self, "shortcuts: " << key << (saved ? " saved" : " unchanged") << ", " << note);
                      BoostWindow::Run("argoShortcuts(" + core::ShortcutsState(ShortcutActions(), note) + ")");
                    });
  CHECK_TRACE("shortcuts open");
}

void BrowserWindow::LiveFoldersLater() {
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self) {
    if (!self->window_) return;
    self->TickLiveFolders();
    self->LiveFoldersLater();
  }, CefRefPtr<BrowserWindow>(this)), 15 * 1000);
}

void BrowserWindow::TickLiveFolders() {
  if (own_space_ || space_.empty() || window_closing_ || !window_ || !window_->IsActive()) return;
  if (std::none_of(folders_.begin(), folders_.end(), [](const Folder& f) { return f.live; })) return;
  SaveTabs();  // the file first has what the window knows
  std::vector<std::string> open;
  for (const Tab& tab : tabs_) {
    if (tab.id == shown_ && !tab.saved_id.empty()) open.push_back(tab.saved_id);
  }
  if (core::ExpireLiveTabs(space_, open)) ReloadPlace("pinned", true);
  for (const core::LiveFolderInfo& info : core::LoadLiveFolders(space_)) {
    if (Folder* folder = FindFolder(info.id); folder && folder->warning != info.warning) {
      folder->warning = info.warning;
      RefreshFolderRow(*folder);
    }
    if (info.due) RefreshLiveFolder(info.id);
  }
}

void BrowserWindow::RefreshLiveFolder(const std::string& id) {
  if (own_space_ || window_closing_ || !content_ || !FindFolder(id)) return;
  if (!live_refreshing_.insert(id).second) {
    live_again_.insert(id);
    return;
  }
  const std::string space = space_;
  auto context = std::make_shared<std::string>();
  ShowLiveState(id);
  LivePage::Run(
      content_,
      [id, context](const std::string& mark) {
        core::LiveRun run = core::LiveRefresh(id, LivePluginsFolder(), mark);
        *context = run.context;
        return run.script;
      },
      [id](const std::string& ask, std::string& url, std::vector<std::string>& headers) {
        return core::LivePermits(id, ask, url, headers);
      },
      SpaceContext(),
      [self = CefRefPtr<BrowserWindow>(this), id, space, context](const std::string& answer) {
        self->live_refreshing_.erase(id);
        const bool again = self->live_again_.erase(id) > 0;
        // A space left meanwhile keeps its tabs as they were left: it is read again when it's shown.
        if (!self->window_ || self->window_closing_ || self->space_ != space || !self->FindFolder(id)) return;
        self->SaveTabs();
        const bool applied = core::ApplyLiveRefresh(id, *context, answer);
        if (applied) self->ReloadPlace("pinned", true);
        for (const core::LiveFolderInfo& info : core::LoadLiveFolders(space)) {
          if (Folder* folder = self->FindFolder(info.id)) {
            folder->warning = info.warning;
            self->RefreshFolderRow(*folder);
            if (info.id == id) {
              const auto held = std::count_if(self->tabs_.begin(), self->tabs_.end(), [&](const Tab& t) { return t.parent == id; });
              CHECK_TRACE_OF(self, "live folder " << folder->name << (applied ? " read: " : " not read: ") << held << " tabs"
                                                  << (info.warning.empty() ? "" : ", " + info.warning));
            }
          }
        }
        self->ShowLiveState(id);
        if (again) self->RefreshLiveFolder(id);
      });
}

void BrowserWindow::ShowLiveState(const std::string& id) {
  if (live_open_ != id || !BoostWindow::IsOpen()) return;
  const std::string state = core::LiveFolderState(id);
  if (state.empty()) return;
  BoostWindow::Run("window.argoLive?.({..." + state + ",refreshing:" + (live_refreshing_.count(id) ? "true" : "false") + "})");
}

void BrowserWindow::OpenNewLiveFolder() {
  if (own_space_ || space_.empty()) return;
  StopZap();
  live_open_.clear();
  const CefRect beside = window_ ? window_->GetBoundsInScreen() : CefRect();
  const std::string space = space_;
  BoostWindow::Open("New live folder", core::NewLiveFolderPageUrl(core::LiveServices(LivePluginsFolder()), boost_token_), boost_token_,
                    beside, [self = CefRefPtr<BrowserWindow>(this), space](const std::string& key, const std::string& value) {
    // "add=<service in hex>x<address in hex>".
    const size_t split = value.find('x');
    if (key != "add" || split == std::string::npos) return;
    const std::string service = core::FromHex(value.substr(0, split)).value_or("");
    const std::string address = core::FromHex(value.substr(split + 1)).value_or("");
    LivePage::Run(
        self->content_,
        [service, address](const std::string& mark) {
          return core::LiveAddScript(LivePluginsFolder(), service, address, mark);
        },
        nullptr, nullptr, [self, space, service](const std::string& answer) {
          if (!self->window_ || self->window_closing_ || self->space_ != space) return;
          self->SaveTabs();
          std::string error;
          const std::string id = core::AddLiveFolder(space, LivePluginsFolder(), service, answer, &error);
          CHECK_TRACE_OF(self, "live folder " << service << (id.empty() ? " not added: " + error : " added"));
          if (id.empty()) {
            CefRefPtr<CefValue> words = CefValue::Create();
            words->SetString(error);
            BoostWindow::Run("window.argoLiveError?.(" + CefWriteJSON(words, JSON_WRITER_DEFAULT).ToString() + ")");
            return;
          }
          self->expanded_.insert(id);
          core::SaveExpandedFolders(self->expanded_);
          self->ReloadPlace("pinned", true);
          BoostWindow::CloseOpen();
          self->RefreshLiveFolder(id);
        });
  });
  CHECK_TRACE("new live folder open");
}

void BrowserWindow::OpenLiveFolder(const std::string& id) {
  if (own_space_ || !FindFolder(id)) return;
  const std::string state = core::LiveFolderState(id);
  if (state.empty()) return;
  StopZap();
  live_open_ = id;
  const CefRect beside = window_ ? window_->GetBoundsInScreen() : CefRect();
  BoostWindow::Open("Live folder", core::LiveFolderPageUrl(state, boost_token_), boost_token_, beside,
                    [self = CefRefPtr<BrowserWindow>(this), id](const std::string& key, const std::string& value) {
                      self->LiveFolderChanged(id, key, value);
                    });
  CHECK_TRACE("live folder open");
}

void BrowserWindow::LiveFolderChanged(const std::string& id, const std::string& key, const std::string& value) {
  if (!window_ || window_closing_ || !FindFolder(id)) return;
  if (key == "refresh") {
    RefreshLiveFolder(id);
    return;
  }
  if (key == "open") {
    // One of the page's sign-ins, by its place: the address is the folder's, not the page's to say.
    CefRefPtr<CefValue> state = CefParseJSON(core::LiveFolderState(id), JSON_PARSER_RFC);
    CefRefPtr<CefListValue> links = state && state->GetType() == VTYPE_DICTIONARY ? state->GetDictionary()->GetList("links") : nullptr;
    const size_t at = static_cast<size_t>(std::strtoul(value.c_str(), nullptr, 10));
    if (links && at < links->GetSize() && links->GetType(at) == VTYPE_LIST) OpenTab(links->GetList(at)->GetString(1).ToString());
    return;
  }
  SaveTabs();
  const bool changed = core::ChangeLiveFolder(id, key, value);
  CHECK_TRACE("live folder: " << key << (changed ? " changed" : " unchanged"));
  if (!changed) return;
  if (key == "delete") {
    live_open_.clear();
    ReloadPlace("pinned", true);
    BoostWindow::CloseOpen();
    return;
  }
  RefreshLiveFolder(id);
}

void BrowserWindow::OpenAskPage(bool summary) {
  CefRefPtr<CefBrowser> browser = ShownBrowser();
  const std::string url = browser ? browser->GetMainFrame()->GetURL().ToString() : std::string();
  if (!browser || !core::AskCanOffer(url, incognito_)) {
    // The Mac's toasts.
    ShowNotice("Open a regular web page to use the page assistant");
    CHECK_TRACE("ask: not a web page");
    return;
  }
  if (core::Ask(std::string(), url, std::nullopt, incognito_).find("\"state\":\"off\"") != std::string::npos) {
    ShowNotice("Turn on Ask About This Page in Settings to use it here");
    CHECK_TRACE("ask: off in Settings");
    return;
  }
  const CefRect beside = window_ ? window_->GetBoundsInScreen() : CefRect();
  CHECK_TRACE("ask opened for " << core::HostOf(url) << (summary ? ", summary" : ""));
  const bool model = core::ModelReady(ModelBridge::State());
  AskWindow::Open(core::AskPageUrl(ask_token_, summary, model), ask_token_, beside,
                  [self = CefRefPtr<BrowserWindow>(this), browser](const std::string& key, const std::string& value) {
                    self->AskRequest(browser, key, value);
                  });
}

void BrowserWindow::AskRequest(CefRefPtr<CefBrowser> browser, const std::string& key, const std::string& value) {
  if (key == "find") {
    // The passage on its page, with the find bar, while that page is still in front.
    CefRefPtr<CefBrowser> shown = ShownBrowser();
    if (!shown || !shown->IsSame(browser) || !find_field_) {
      CHECK_TRACE("ask: find skipped, the page isn't in front");
      return;
    }
    CHECK_TRACE("ask: find " << value.substr(0, 40));
    find_query_ = value;
    find_field_->SetText(value);
    if (find_visible_) {
      FindOnShownPage(true);
    } else {
      ShowFindBar(false);
    }
    return;
  }
  std::optional<std::string> question;
  if (key == "ask") question = value;
  CefRefPtr<CefDictionaryValue> params = CefDictionaryValue::Create();
  params->SetString("expression", core::AskScript());
  params->SetBool("returnByValue", true);
  const bool incognito = incognito_;
  CefRefPtr<BrowserWindow> self(this);
  // Only what the page shows, read in the page by value: Runtime.evaluate's whole answer goes to ArgoCore, which
  // takes it only for the address the page has now.
  SendDevTools(browser, "Runtime.evaluate", params,
               [self, browser, question, incognito](CefRefPtr<CefDictionaryValue> answer) {
    std::string evaluation;
    if (answer) {
      CefRefPtr<CefValue> value = CefValue::Create();
      value->SetDictionary(answer);
      evaluation = CefWriteJSON(value, JSON_WRITER_DEFAULT).ToString();
    }
    const std::string url = browser->GetMainFrame()->GetURL().ToString();
    if (core::ModelReady(ModelBridge::State())) {
      self->AskModel(evaluation, url, question, incognito, std::nullopt, 3072, 0);
      return;
    }
    self->ShowAskPassages(evaluation, url, question, incognito);
  });
}

void BrowserWindow::AskModel(const std::string& evaluation, const std::string& url,
                             const std::optional<std::string>& question, bool incognito,
                             const std::optional<std::string>& form, int input_limit, int tries) {
  const std::string request = core::AskModelRequest(evaluation, url, question, incognito, form, input_limit);
  CefRefPtr<CefValue> read = CefParseJSON(request, JSON_PARSER_RFC);
  const std::string state =
      read && read->GetType() == VTYPE_DICTIONARY ? read->GetDictionary()->GetString("state").ToString() : "";
  if (state != "ok") {
    // Off, not a page, unreadable or too long: said as it is, as without the model.
    CHECK_TRACE("ask: model request " << (state.empty() ? "missing" : state));
    if (state.empty()) {
      ShowAskPassages(evaluation, url, question, incognito);
    } else {
      AskWindow::Run(core::AskPageUpdate(request));
    }
    return;
  }
  AskWindow::Run(core::AskPageUpdate("{\"state\":\"thinking\",\"text\":\"Thinking\u2026\"}"));
  CefRefPtr<BrowserWindow> self(this);
  ModelBridge::Ask(request, [self, request, evaluation, url, question, incognito, input_limit,
                             tries](const std::string& line) {
    std::string status;
    std::string text;
    if (CefRefPtr<CefValue> said = CefParseJSON(line, JSON_PARSER_RFC); said && said->GetType() == VTYPE_DICTIONARY) {
      CefRefPtr<CefDictionaryValue> object = said->GetDictionary()->Copy(false);
      status = object->GetString("status").ToString();
      text = object->GetString("text").ToString();
      if (!object->GetString("error").empty()) LOG(WARNING) << "model: ask " << object->GetString("error").ToString();
    }
    CHECK_TRACE_OF(self, "ask: model " << (status.empty() ? "didn't answer" : status));
    // The Mac's retries: less of the page when it didn't fit, the plain form after a refusal, once each.
    if (status == "tooLong" && tries < 2) {
      self->AskModel(evaluation, url, question, incognito, std::nullopt, input_limit / 2, tries + 1);
      return;
    }
    if (status == "refused" && tries < 2) {
      self->AskModel(evaluation, url, question, incognito, std::string("plain"), input_limit, 2);
      return;
    }
    const std::string answer = status == "complete" ? core::AskModelAnswer(request, text) : std::string();
    if (answer.find("\"state\":\"ok\"") == std::string::npos) {
      // No usable answer: the page's own passages, as without the model.
      self->ShowAskPassages(evaluation, url, question, incognito);
      return;
    }
    AskWindow::Run(core::AskPageUpdate(answer));
  });
}

void BrowserWindow::ShowAskPassages(const std::string& evaluation, const std::string& url,
                                    const std::optional<std::string>& question, bool incognito) {
  const std::string result = core::Ask(evaluation, url, question, incognito);
  if (checking_) {
    int count = 0;
    std::string first;
    std::string state;
    if (CefRefPtr<CefValue> read = CefParseJSON(result, JSON_PARSER_RFC);
        read && read->GetType() == VTYPE_DICTIONARY) {
      CefRefPtr<CefDictionaryValue> object = read->GetDictionary()->Copy(false);
      state = object->GetString("state").ToString();
      if (CefRefPtr<CefListValue> list = object->GetList("passages")) {
        count = static_cast<int>(list->GetSize());
        if (count > 0) first = list->GetString(0).ToString().substr(0, 40);
      }
    }
    LOG(WARNING) << "check: ask " << (question ? "question" : "summary") << ": " << state << ", " << count
                 << " passages" << (first.empty() ? "" : ": " + first);
  }
  AskWindow::Run(core::AskPageUpdate(result.empty() ? "{\"state\":\"unreadable\",\"text\":\"\"}" : result));
}

void BrowserWindow::BoostChanged(const std::string& id, const std::string& host, const std::string& key,
                                 const std::string& value) {
  if (key == "zap") {
    if (value == "1") {
      StartZap(id, host);
    } else {
      StopZap();
    }
    return;
  }
  if (key == "dim") {
    ZapEvaluate(value == "1" ? core::ZapStep::kDim : core::ZapStep::kUndim, nullptr);
    return;
  }
  const bool saved = core::ChangeBoost(id, key, value);
  const bool code = key == "code" || key == "js";
  CHECK_TRACE("boost: " << key << "=" << (code || key == "css" || key == "name" ? std::to_string(value.size()) + " hex"
                                                                                  : value)
                        << (saved ? " saved" : " unchanged"));
  if (key == "delete") BoostWindow::CloseOpen();
  if (saved && (key == "zapped" || key == "unzap")) {
    BoostWindow::Run("argoState(" + core::BoostEditorState(id) + ")");
    ZapEvaluate(core::ZapStep::kUndim, nullptr);
  }
  if (saved) ReapplyBoosts(host, code || key == "delete" || key == "enabled");
}

namespace {
constexpr int kZapPollMs = 150;  // as the Mac asks the page what was hidden
}  // namespace

void BrowserWindow::StartZap(const std::string& boost, const std::string& host) {
  StopZap();
  const Tab* tab = ShownTab();
  if (!tab || !tab->view || !ShownBrowser()) return;
  Zap zap;
  zap.boost = boost;
  zap.host = host;
  zap.tab = tab->id;
  zap.serial = ++zap_serial_;
  zap_ = zap;
  BoostWindow::StayOnTop(true);
  BoostWindow::Run("argoZapping(true)");
  CHECK_TRACE("zap on for " << host);
  ZapTick(zap.serial);
}

void BrowserWindow::StopZap() {
  if (!zap_) return;
  ZapEvaluate(core::ZapStep::kStop, nullptr);
  zap_.reset();
  BoostWindow::StayOnTop(false);
  BoostWindow::Run("argoZapping(false)");
  CHECK_TRACE("zap off");
}

void BrowserWindow::ZapEvaluate(core::ZapStep step, std::function<void(bool, const std::string&)> answered) {
  const Tab* tab = zap_ ? FindTab(zap_->tab) : nullptr;
  CefRefPtr<CefBrowser> browser = tab && tab->view ? tab->view->GetBrowser() : nullptr;
  if (!browser || !zap_->world) return;
  CefRefPtr<CefDictionaryValue> params = CefDictionaryValue::Create();
  params->SetString("expression", core::BoostZapScript(step));
  params->SetInt("contextId", zap_->world);
  params->SetBool("returnByValue", true);
  SendDevTools(browser, "Runtime.evaluate", params, [answered](CefRefPtr<CefDictionaryValue> answer) {
    if (!answered) return;
    CefRefPtr<CefDictionaryValue> inner = answer ? answer->GetDictionary("result") : nullptr;
    answered(inner != nullptr, inner && inner->GetType("value") == VTYPE_STRING ? inner->GetString("value").ToString()
                                                                                 : std::string());
  });
}

void BrowserWindow::ZapTick(int serial) {
  if (!zap_ || zap_->serial != serial) return;
  const Tab* tab = FindTab(zap_->tab);
  CefRefPtr<CefBrowser> browser = tab && tab->view ? tab->view->GetBrowser() : nullptr;
  // It belongs to the page it started on, and to the editor.
  if (!browser || shown_ != zap_->tab || !BoostWindow::IsOpen()) {
    StopZap();
    return;
  }
  CefRefPtr<BrowserWindow> self(this);
  auto on = [self, serial] { return self->zap_ && self->zap_->serial == serial; };
  if (!zap_->in_flight && !zap_->world) {
    // The page's first time, or a new page in the tab: a world of Argo's own in its top frame.
    zap_->in_flight = true;
    SendDevTools(browser, "Page.getFrameTree", CefDictionaryValue::Create(), [self, browser, on](CefRefPtr<CefDictionaryValue> tree) {
      if (!on()) return;
      CefRefPtr<CefDictionaryValue> frame_tree = tree ? tree->GetDictionary("frameTree") : nullptr;
      CefRefPtr<CefDictionaryValue> frame = frame_tree ? frame_tree->GetDictionary("frame") : nullptr;
      if (!frame) {
        self->zap_->in_flight = false;
        return;
      }
      CefRefPtr<CefDictionaryValue> world = CefDictionaryValue::Create();
      world->SetString("frameId", frame->GetString("id"));
      world->SetString("worldName", "argo-zap");
      self->SendDevTools(browser, "Page.createIsolatedWorld", world, [self, on](CefRefPtr<CefDictionaryValue> made) {
        if (!on()) return;
        self->zap_->in_flight = false;
        if (made && made->GetType("executionContextId") == VTYPE_INT) self->zap_->world = made->GetInt("executionContextId");
      });
    });
  } else if (!zap_->in_flight) {
    zap_->in_flight = true;
    ZapEvaluate(core::ZapStep::kRun, [self, on](bool answered, const std::string& hidden) {
      if (!on()) return;
      self->zap_->in_flight = false;
      if (!answered) {
        self->zap_->world = 0;
      } else if (!hidden.empty()) {
        // Copied out: what changes the boost may end Zap.
        const std::string boost = self->zap_->boost, host = self->zap_->host;
        self->BoostChanged(boost, host, "zapped", hidden);
      }
    });
    if (checking_) {
      ZapEvaluate(core::ZapStep::kState, [self, on](bool, const std::string& shown) {
        if (!on() || shown == self->zap_->asks) return;
        self->zap_->asks = shown;
        CefRefPtr<CefValue> read = CefParseJSON(shown, JSON_PARSER_RFC);
        CefRefPtr<CefDictionaryValue> state = read && read->GetType() == VTYPE_DICTIONARY ? read->GetDictionary() : nullptr;
        CefRefPtr<CefListValue> popover = state && state->GetType("popover") == VTYPE_LIST ? state->GetList("popover") : nullptr;
        const Tab* zapped = self->FindTab(self->zap_->tab);
        if (!popover || popover->GetSize() < 2 || !zapped || !zapped->view) return;
        CefPoint at(popover->GetInt(0) + 40, popover->GetInt(1) + 28);  // on "Zap this"
        zapped->view->ConvertPointToScreen(at);
        CHECK_TRACE_OF(self, "zap asks at " << at.x << " " << at.y << ": " << state->GetString("footer").ToString());
      });
    }
  }
  CefPostDelayedTask(TID_UI, base::BindOnce(&BrowserWindow::ZapTick, self, serial), kZapPollMs);
}

// static
void BrowserWindow::ReapplyBoosts(const std::string& host, bool run_script) {
  CEF_REQUIRE_UI_THREAD();
  auto on_site = [&host](const std::string& url) {
    std::string page = core::HostOf(url);
    if (page.rfind("www.", 0) == 0) page.erase(0, 4);
    return !host.empty() && (page == host || (page.size() > host.size() && page.ends_with("." + host)));
  };
  for (BrowserWindow* window : OpenWindows()) {
    auto apply = [&](const Tab& tab) {
      if (!tab.view) return;
      CefRefPtr<CefBrowser> browser = tab.view->GetBrowser();
      if (!browser) return;
      const std::string url = browser->GetMainFrame()->GetURL().ToString();
      if (!on_site(url)) return;
      window->ApplyPageFilter(browser, url, true, true);
      if (run_script) {
        if (const std::optional<core::BoostPage> boost = core::BoostsForPage(url); boost && !boost->js.empty()) {
          browser->GetMainFrame()->ExecuteJavaScript(boost->js, url, 0);
        }
      }
    };
    for (const Tab& tab : window->tabs_) apply(tab);
    for (const auto& [space, parked] : window->parked_) {
      for (const Tab& tab : parked.tabs) apply(tab);
    }
  }
}

void BrowserWindow::OpenTaskManager() {
  bool found = false;
  for (const Tab& tab : tabs_) {
    if (!core::IsTaskManagerPage(tab.url)) continue;
    ShowTab(tab.id);
    found = true;
    break;
  }
  if (!found) OpenTab(core::TaskManagerPageUrl(tasks_token_));
  if (!tasks_ticking_) {
    tasks_ticking_ = true;
    TickTaskManager();
  }
}

void BrowserWindow::TickTaskManager() {
  if (!window_) {
    tasks_ticking_ = false;
    tasks_manager_ = nullptr;
    return;
  }
  // Only while a task manager page is open in this window.
  std::vector<CefRefPtr<CefBrowser>> pages;
  for (const Tab& tab : tabs_) {
    if (!core::IsTaskManagerPage(tab.url) || !tab.view) continue;
    if (CefRefPtr<CefBrowser> browser = tab.view->GetBrowser()) pages.push_back(browser);
  }
  bool waiting = false;
  for (const Tab& tab : tabs_) waiting = waiting || (core::IsTaskManagerPage(tab.url) && !tab.view);
  if (pages.empty() && !waiting) {
    tasks_ticking_ = false;
    tasks_manager_ = nullptr;
    return;
  }
  std::vector<core::EngineTask> tasks;
  // The same one from tick to tick: the engine measures the processes only while one is held, and each call makes a new
  // one, so memory and processor use stayed at zero.
  if (!tasks_manager_) tasks_manager_ = CefTaskManager::GetTaskManager();
  if (const CefRefPtr<CefTaskManager>& manager = tasks_manager_) {
    CefTaskManager::TaskIdList ids;
    if (manager->GetTaskIdsList(ids)) {
      for (const int64_t id : ids) {
        CefTaskInfo info;
        if (!manager->GetTaskInfo(id, info)) continue;
        tasks.push_back({info.id, static_cast<int>(info.type), CefString(&info.title).ToString(), info.cpu_usage,
                         info.number_of_processors, info.memory, info.is_killable != 0});
      }
    }
  }
  const auto [summary, rows] = core::TaskManagerRows(tasks);
  std::vector<std::vector<std::string>> cells;
  std::string kinds;
  for (const core::TaskRow& row : rows) {
    cells.push_back({std::to_string(row.id), row.kind, row.title, row.memory, row.cpu, row.killable ? "1" : "0"});
    kinds += (kinds.empty() ? "" : ", ") + row.kind + " " + row.title;
  }
  const std::string script = core::TaskManagerUpdate(summary, cells);
  for (const CefRefPtr<CefBrowser>& browser : pages) {
    browser->GetMainFrame()->ExecuteJavaScript(script, browser->GetMainFrame()->GetURL(), 0);
  }
  // The check's line, once the engine lists the browser and a page's process.
  if (!tasks_traced_ && rows.size() >= 3 && kinds.find("Browser") != std::string::npos) {
    tasks_traced_ = true;
    CHECK_TRACE("task manager: " << summary << ": " << kinds.substr(0, 400));
  }
  if (tasks_traced_ && !tasks_measured_ && std::any_of(tasks.begin(), tasks.end(), [](const core::EngineTask& t) { return t.memory > 0; })) {
    tasks_measured_ = true;
    CHECK_TRACE("task manager measures: " << summary);
  }
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self) { self->TickTaskManager(); },
                                            CefRefPtr<BrowserWindow>(this)), 2000);
}

void BrowserWindow::LibraryAction(CefRefPtr<CefBrowser> browser, const std::string& action, int index) {
  auto name = [](const std::string& path) { return core::PathToUtf8(core::PathFromUtf8(path).filename()); };
  const size_t i = static_cast<size_t>(index);
  if (action.rfind("media", 0) == 0 && i < library_media_.size()) {
    const std::string& path = library_media_[i];
    if (action == "mediapreview") {
      // The preview shows the grid's small copy at once; Windows' bigger one, and the app Open hands the file to,
      // follow.
      const std::string picture = MediaThumbnail(path, 1600);
      const std::string app = MediaAppName(path);
      CHECK_TRACE("library: preview " << name(path) << ", " << (picture.empty() ? "no bigger copy" : "a bigger copy")
                                      << ", opens in " << (app.empty() ? "-" : app));
      if (browser) {
        CefRefPtr<CefFrame> frame = browser->GetMainFrame();
        frame->ExecuteJavaScript(core::LibraryPreviewUpdate(index, picture, app), frame->GetURL(), 0);
      }
    } else if (action == "mediacopy") {
      // Only the clipboard: the check tries it too.
      const bool picture = i < library_media_videos_.size() && !library_media_videos_[i];
      bool picture_copied = false;
      const bool copied = CopyMediaToClipboard(path, picture, &picture_copied);
      CHECK_TRACE("library: copied " << name(path) << (!copied ? ", refused" : picture_copied ? " as a file and a picture"
                                                                                               : " as a file"));
    } else if (action == "mediahide") {
      CHECK_TRACE("library: hid " << name(path) << (core::HideMedia(path) ? "" : ", not saved"));
    } else if (checking_) {
      // The check doesn't start other apps.
      CHECK_TRACE("library: " << action << " " << name(path));
    } else if (action == "mediaopen") {
      OpenFile(core::PathFromUtf8(path));
    } else if (action == "mediareveal") {
      ShowInFolder(core::PathFromUtf8(path));
    }
  } else if (action.rfind("downloads", 0) == 0 && i < library_downloads_.size()) {
    const auto& [download, path] = library_downloads_[i];
    if (action == "downloadshide") {
      CHECK_TRACE("library: hid download " << name(path) << (core::HideDownload(download) ? "" : ", not saved"));
    } else if (checking_) {
      CHECK_TRACE("library: " << action << " " << name(path));
    } else if (action == "downloadsopen") {
      OpenFile(core::PathFromUtf8(path));
    } else if (action == "downloadsreveal") {
      ShowInFolder(core::PathFromUtf8(path));
    }
  } else if (action.rfind("boosts", 0) == 0 && i < library_boosts_.size()) {
    const core::BoostRow boost = library_boosts_[i];
    if (action == "boostsopen") {
      OpenBoostEditor(boost.id);
    } else if (action == "boostshide") {
      const bool deleted = core::ChangeBoost(boost.id, "delete", "1");
      CHECK_TRACE("library: deleted the boost of " << boost.host << (deleted ? "" : ", not saved"));
      if (deleted) ReapplyBoosts(boost.host, true);
    }
  } else if (action == "spacesopen" && i < library_spaces_.size() && !own_space_) {
    CHECK_TRACE("library: space " << library_spaces_[i]);
    SwitchSpace(library_spaces_[i]);
  }
}

void BrowserWindow::ApplySetting(const std::string& key, const std::string& value) {
  if (key == "clearHistory") {
    AskClearHistory();
    return;
  }
  if (key == "exportSpaces") {
    ExportSpaces();
    return;
  }
  if (key == "shortcutsOpen") {
    OpenShortcuts();
    return;
  }
  if (key == "linkRoutesOpen") {
    OpenLinkRoutes();
    return;
  }
  if (key == "blockListsOpen") {
    OpenBlockLists();
    return;
  }
  if (key == "downloadFolderOpen") {
    PickDownloadFolder();
    return;
  }
  if (key == "downloadAsk" || key == "newDocument") {
    const bool saved = core::ChangeSetting(key, SpaceProfile() + "|" + value);
    CHECK_TRACE("setting " << key << "=" << value << (saved ? " saved" : " not saved"));
    return;
  }
  if (key == "autoArchive") {
    // For this space's profile; the others keep what they do now.
    std::set<std::string> others;
    for (const core::SpaceInfo& space : spaces_) others.insert(space.profile);
    others.erase(SpaceProfile());
    std::string sent = SpaceProfile() + "|" + value + "|";
    for (const std::string& other : others) sent += other + ",";
    const bool saved = core::ChangeSetting(key, sent);
    CHECK_TRACE("setting " << key << "=" << value << (saved ? " saved" : " not saved"));
    return;
  }
  if (key.rfind("sync", 0) == 0) {
    SyncSetting(key);
    return;
  }
  if (key == "agentsOpen") {
    RunCommand("agents");
    return;
  }
  if (key == "secureDNS" || key == "spellCheck") {
    ApplyEngineSetting(key, value);
    return;
  }
  if (key == "speakDownload" || key == "speakCancel" || key == "speakRemove") {
    CHECK_TRACE("setting " << key);
    SpeakSetting(key);
    return;
  }
  if (key == "sharedFavorites") SaveTabs();
  const bool blocking = core::SettingOn("blockAdsAndTrackers");
  if (!core::ChangeSetting(key, value)) {
    LOG(WARNING) << "settings: " << key << "=" << value << " not saved";
    return;
  }
  LOG(WARNING) << "settings: " << key << "=" << value << " saved";
  CHECK_TRACE("setting " << key << "=" << value << " saved");
  if (key == "argoProof" && value == "0") {
    // Settings ▸ Argo Proof off: every page's editor stops, as turning the Mac's extension off does.
    const std::map<int, ProofWorld> worlds = proof_worlds_;
    for (const auto& [id, world] : worlds) {
      const Tab* tab = FindTabByBrowser(id);
      CefRefPtr<CefBrowser> browser = tab && tab->view ? tab->view->GetBrowser() : nullptr;
      if (browser) RunProofCommand(browser, world.serial, "endProof", false);
    }
  }
  if (key == "httpsOnly") {
    ApplyHttpsOnlyEverywhere();
  } else if (key == "websiteAppearance") {
    ApplyWebsiteAppearanceEverywhere();
    // What the shown page now says it prefers, for the website check.
    if (checking_) {
      CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, std::string value) {
        CefRefPtr<CefBrowser> browser = self->ShownBrowser();
        if (!browser) return;
        self->EvaluateInPage(browser, "matchMedia('(prefers-color-scheme: dark)').matches ? 'dark' : 'light'",
                             [value](CefRefPtr<CefValue> answer) {
                               LOG(WARNING) << "check: website appearance " << value << ", page prefers "
                                            << (answer && answer->GetType() == VTYPE_STRING ? answer->GetString().ToString() : "?");
                             });
      }, CefRefPtr<BrowserWindow>(this), value), 1500);
    }
  } else if (key == "calendarTimeToNextMeeting") {
    for (BrowserWindow* window : OpenWindows()) window->RefreshCountdowns();
  } else if (key == "sidebarOnRight") {
    for (BrowserWindow* window : OpenWindows()) window->PlaceSidebar();
  } else if (key == "showToolbar" || key == "autoHideToolbar") {
    ToolbarSettingChanged();
  } else if (key == "sharedFavorites") {
    FavoritesReshaped();
  } else if ((key == "askOnPage" || key == "tidyTabTitles" || key == "tidyDownloads" || key == "tidyTabs" ||
              key == "instantLinks" || key == "fiveSecondPreviews") &&
             value == "1") {
    // Max on: Windows' on-device model is set up for Argo (Windows asks once), and Settings says how it went.
    CHECK_TRACE("model: setting up");
    RefreshSettingsPages();
    ModelBridge::SetUp([self = CefRefPtr<BrowserWindow>(this)]() {
      const core::ModelState& model = ModelBridge::State();
      if (self->checking_) {
        LOG(WARNING) << "check: model: setup " << (model.setup_error.empty() ? "done" : model.setup_error)
                     << ", identity " << (model.identity ? "yes" : "no") << ", state " << model.state;
      }
      RefreshSettingsPages();
    });
  } else if (key == "blockAdsAndTrackers" || key == "adBlockingLevel") {
    // Off this thread, as loading the lists takes seconds; then the pages get the new rules, and lists newly on are fetched.
    BlockListsChanged();
    // The one follows from the other: a level switches blocking on, and off goes back to Standard.
    if (blocking != (key == "adBlockingLevel")) RefreshSettingsPages();
  }
}

CefRefPtr<CefTextfield> BrowserWindow::FocusedField() {
  for (const CefRefPtr<CefTextfield>& field :
       {address_, find_field_, space_name_, space_icon_, space_profile_name_}) {
    if (field && field->HasFocus()) return field;
  }
  return nullptr;
}

std::optional<std::string> BrowserWindow::PasteAndGoClipboard() const {
  // The website check's own text, so it never reads or needs what the PC copied.
  if (checking_) {
    if (const char* text = std::getenv("ARGO_TEST_CLIPBOARD")) return std::string(text);
  }
  return ClipboardText();
}

void BrowserWindow::PasteAndGo(const std::function<void()>& paste) {
  const core::PasteAndGoOutcome outcome = core::PasteAndGo(paste != nullptr, PasteAndGoClipboard());
  switch (outcome.kind) {
    case core::PasteAndGoOutcome::Kind::kPaste:
      CHECK_TRACE("paste and go: pasted into the field");
      if (paste) paste();
      break;
    case core::PasteAndGoOutcome::Kind::kAddress:
    case core::PasteAndGoOutcome::Kind::kSearch:
      CHECK_TRACE("paste and go: " << (outcome.kind == core::PasteAndGoOutcome::Kind::kAddress ? "address" : "search"));
      NewTab(outcome.line);
      break;
    case core::PasteAndGoOutcome::Kind::kNothing:
      CHECK_TRACE("paste and go: nothing to open");
      AlertSound();
      break;
  }
}

void BrowserWindow::PasteAndGoFromPage(CefRefPtr<CefBrowser> browser) {
  // The page says whether its focused element takes typing; until it answers,
  // nothing happens. Without an answer it pastes, so a press never leaves a field.
  const int id = browser->GetIdentifier();
  auto paste = [browser]() {
    if (CefRefPtr<CefFrame> frame = browser->GetFocusedFrame()) frame->Paste();
  };
  CefRefPtr<DevToolsReply> reply = new DevToolsReply(
      [self = CefRefPtr<BrowserWindow>(this), id, paste](bool ok, std::string result) {
        self->asking_.erase(id);
        if (!self->window_) return;
        bool typing = true;
        if (ok) {
          // {"result":{"type":"boolean","value":false}}
          if (CefRefPtr<CefValue> value = CefParseJSON(result, JSON_PARSER_RFC)) {
            CefRefPtr<CefDictionaryValue> answer =
                value->GetType() == VTYPE_DICTIONARY ? value->GetDictionary()->GetDictionary("result") : nullptr;
            if (answer && answer->GetType("value") == VTYPE_BOOL) typing = answer->GetBool("value");
          }
        }
        if (self->checking_) LOG(WARNING) << "check: paste and go: page typing " << (typing ? "yes" : "no");
        self->PasteAndGo(typing ? std::function<void()>(paste) : std::function<void()>());
      });
  asking_[id] = browser->GetHost()->AddDevToolsMessageObserver(reply);
  CefRefPtr<CefDictionaryValue> params = CefDictionaryValue::Create();
  params->SetString("expression", kPageTyping);
  params->SetBool("returnByValue", true);
  const int sent = browser->GetHost()->ExecuteDevToolsMethod(0, "Runtime.evaluate", params);
  if (sent) {
    reply->Await(sent);
  } else {
    asking_.erase(id);
    PasteAndGo(paste);
  }
}

void BrowserWindow::Zoom(core::ZoomStep step) {
  // Chromium keeps the level for the page's site in its profile, so the site
  // opens at it again, as on the Mac.
  CefRefPtr<CefBrowser> browser = ShownBrowser();
  if (!browser) return;
  CefRefPtr<CefBrowserHost> host = browser->GetHost();
  const double level = core::ZoomedLevel(host->GetZoomLevel(), step);
  host->SetZoomLevel(level);
  CHECK_TRACE("zoom set to " << core::ZoomPercent(level));
  ShowAppMenuZoom(core::ZoomPercent(level));
}

void BrowserWindow::SwitchSpace(const std::string& space, int show) {
  if (space == space_ || !core::ArgoCoreLoaded() || own_space_) return;
  CloseFolderPreview(false);
  CloseAppMenu(false);
  LeavePageFullScreen(true);
  // A space shows in one window at a time: the window showing it comes to the front.
  if (BrowserWindow* holder = HolderOf(space, true)) {
    CHECK_TRACE("space " << space << " is in another window");
    holder->Activate();
    return;
  }
  if (BrowserWindow* holder = HolderOf(space, false)) holder->ReleaseParked(space);
  picks_.clear();
  pick_anchor_ = 0;
  SaveTabs();  // this space's tabs, as they are
  // The tab on screen was until now, for the recent tabs' order.
  if (Tab* leaving_tab = FindTab(shown_)) leaving_tab->last_shown = std::chrono::steady_clock::now();
  // This space's pages stay open, out of sight, for coming back to.
  Parked& leaving = parked_[space_];
  leaving.shown = shown_;
  leaving.splits = std::move(splits_);
  splits_.clear();
  leaving.groups = std::move(groups_);
  groups_.clear();
  leaving.folders = std::move(folders_);
  leaving.order = std::move(order_);
  folders_.clear();
  order_.clear();
  for (Tab& tab : tabs_) {
    if (tab.view) tab.view->SetVisible(false);
    leaving.tabs.push_back(tab);
  }
  tabs_.clear();
  shown_ = 0;
  previous_.reset();
  space_ = space;
  std::optional<int> first;
  if (auto it = parked_.find(space); it != parked_.end()) {
    tabs_ = std::move(it->second.tabs);
    splits_ = std::move(it->second.splits);
    groups_ = std::move(it->second.groups);
    folders_ = std::move(it->second.folders);
    order_ = std::move(it->second.order);
    first = it->second.shown;
    if (show) first = show;
    const bool stale = it->second.stale;
    parked_.erase(it);
    if (stale) {
      ReloadSpaceTabs();
    } else {
      for (Tab& tab : tabs_) RefreshTabRow(tab);
      // Another space may have changed favorites this one shares (Share Favorites).
      ReloadFavorites(false);
    }
  } else {
    first = RestoreTabs();
  }
  RebuildTabRows();
  CHECK_TRACE("space " << space << ", " << tabs_.size() << " tabs");
  RefreshSpaceLabel();
  SaveWindows();
  if (first && FindTab(*first)) {
    ShowTab(*first);
  } else if (!tabs_.empty()) {
    ShowTab(tabs_.front().id);
  } else {
    NewTab(std::string());
  }
  RefreshCountdowns();
  Relayout();
}

void BrowserWindow::RefreshSpaceLabel() {
  if (!space_label_) return;
  const core::SpaceInfo* shown = nullptr;
  for (const core::SpaceInfo& space : spaces_) {
    if (space.id == space_) shown = &space;
  }
  std::string title = shown ? shown->title : std::string();
  const core::IncognitoLook incognito = incognito_ ? WindowLook() : core::IncognitoLook{};
  if (incognito_) title = incognito.title;
  const core::BlankLook blank = blank_ ? core::BlankWindowLook() : core::BlankLook{};
  if (blank_) title = blank.title;
  // The bar searches with the space's own engine while it's shown.
  core::UseSpaceEngine(shown ? shown->engine : std::string());
  CHECK_TRACE("search engine " << core::SearchEngineName());
  // Its icon: an emoji or a symbol's glyph before the name, or its picture.
  std::string mark = shown ? shown->emoji : std::string();
  if (mark.empty() && shown && !shown->glyph.empty()) mark = shown->glyph;
  // ▸ after the name while its pinned tabs are collapsed, as the Mac turns its chevron.
  if (!own_space_ && shown && CollapsedPinned().count(shown->id)) {
    title += "  \xE2\x96\xB8";
    CHECK_TRACE("pinned tabs collapsed in this space");
  }
  space_label_->SetText(mark.empty() ? title : mark + "  " + title);
  space_label_->SetFontList(kHeadingFont);
  CefRefPtr<CefImage> picture;
  if (shown && shown->picture) {
    const std::string base64 = core::SpacePicture(shown->id);
    CefRefPtr<CefBinaryValue> png = CefBase64Decode(base64);
    if (png && png->GetSize() > 24) {
      std::vector<unsigned char> bytes(png->GetSize());
      png->GetData(bytes.data(), bytes.size(), 0);
      // Shown 16 points wide whatever its pixels: the width (bytes 16-19 of the header) over 16.
      const unsigned width = (bytes[16] << 24) | (bytes[17] << 16) | (bytes[18] << 8) | bytes[19];
      picture = CefImage::CreateImage();
      if (width == 0 || !picture->AddPNG(width / 16.0f, bytes.data(), bytes.size())) picture = nullptr;
    }
  }
  space_label_->SetImage(CEF_BUTTON_STATE_NORMAL, picture);
  if (shown && !shown->symbol.empty()) {
    CHECK_TRACE("space symbol " << shown->symbol << (shown->glyph.empty() ? ", no glyph" : ", shown"));
  }
  if (shown && shown->picture) CHECK_TRACE("space picture " << (picture ? "shown" : "not shown"));
  space_label_->SetVisible(!title.empty());
  space_row_->SetVisible(!title.empty());
  // The space's light tint over the sidebar, as its theme colours the Mac's, or its dark side; an
  // incognito window keeps its dark look.
  if (!incognito_) {
    const auto color = [](const std::string& hex) { return hex.empty() ? 0 : ColorOf(hex); };
    const bool was_dark = dark_look_;
    const cef_color_t was = sidebar_color_;
    if (blank_) {
      dark_look_ = blank.dark;
      sidebar_color_ = color(blank.sidebar);
      shown_color_ = color(blank.shown);
      ink_color_ = color(blank.ink);
      secondary_color_ = color(blank.secondary);
      divider_color_ = color(blank.divider);
    } else {
      const core::SpaceInfo look = shown ? *shown : core::SpaceInfo{};
      dark_look_ = look.dark;
      sidebar_color_ = color(look.sidebar);
      shown_color_ = color(look.shown);
      ink_color_ = color(look.ink);
      secondary_color_ = color(look.secondary);
      divider_color_ = color(look.divider);
    }
    // The fields' and the plain views' colours are the window's; the views' own come back in Recolor, after the
    // window's theme.
    if (dark_look_ != was_dark || sidebar_color_ != was) {
      ThemeFields(window_, true);
      Recolor();
    }
  }
  PaintSidebar();
  for (const Tab& tab : tabs_) RefreshTabRow(tab);
  for (const Folder& folder : folders_) RefreshFolderRow(folder);
  if (shown) CHECK_TRACE("space look '" << shown->emoji << "' " << shown->sidebar << (shown->dark ? ", dark" : ""));
}

cef_color_t BrowserWindow::SidebarColor() const { return sidebar_color_ ? sidebar_color_ : kSidebar; }
cef_color_t BrowserWindow::ShownColor() const { return shown_color_ ? shown_color_ : kShownRow; }
cef_color_t BrowserWindow::Ink() const { return ink_color_ ? ink_color_ : kInk; }
cef_color_t BrowserWindow::Secondary() const { return secondary_color_ ? secondary_color_ : kSecondary; }
cef_color_t BrowserWindow::DividerColor() const { return divider_color_ ? divider_color_ : kDivider; }

void BrowserWindow::RefreshSwatches() {
  // ● for each colour, ◉ for the chosen one (U+25CF, U+25C9).
  for (size_t i = 0; i < swatch_buttons_.size() && i < swatch_colors_.size(); ++i) {
    const unsigned long rgb = std::strtoul(swatch_colors_[i].c_str() + 1, nullptr, 16);
    const cef_color_t color = CefColorSetARGB(255, (rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
    swatch_buttons_[i]->SetText(static_cast<int>(i) == chosen_swatch_ ? "\xE2\x97\x89" : "\xE2\x97\x8F");
    swatch_buttons_[i]->SetEnabledTextColors(color);
    PaintChoice(swatch_buttons_[i], static_cast<int>(i) == chosen_swatch_);
  }
}

void BrowserWindow::OpenManageSpaces() {
  if (!window_ || own_space_ || !core::ArgoCoreLoaded()) return;
  SaveTabs();  // the counts as the sidebar has them
  CefRefPtr<BrowserWindow> self(this);
  // The window that shows `space` (switching this one to it when none does), for the editor and Delete Space.
  auto showing = [self](const std::string& space) -> BrowserWindow* {
    self->SwitchSpace(space);
    if (self->space_ == space) return self.get();
    return self->HolderOf(space, true);
  };
  SpacesWindowActions actions;
  actions.spaces = [self]() { return self->spaces_; };
  actions.shown = [self]() { return self->space_; };
  actions.open = [self](const std::string& space) { self->SwitchSpace(space); };
  actions.move = [self](const std::string& space, int index) {
    if (core::MoveSpace(space, index)) self->SpacesChanged();
  };
  actions.edit = [showing](const std::string& space) {
    if (BrowserWindow* window = showing(space)) window->OpenSpaceEditor();
  };
  actions.remove = [showing](const std::string& space) {
    if (BrowserWindow* window = showing(space)) window->AskDeleteSpace();
  };
  actions.add = [self]() { self->RunCommand("newSpace"); };
  SpacesWindow::Open(window_, std::move(actions), checking_);
}

void BrowserWindow::OpenSpaceEditor() {
  if (!space_panel_ || space_.empty() || !core::ArgoCoreLoaded() || own_space_) return;
  std::string title;
  for (const core::SpaceInfo& space : spaces_) {
    if (space.id == space_) title = space.title;
  }
  space_panel_mode_ = SpacePanel::kEdit;
  space_heading_->SetText("Edit space");
  space_name_->SetText(title);
  space_name_->SetVisible(true);
  chosen_swatch_ = -1;
  for (const core::SpaceInfo& space : spaces_) {
    if (space.id != space_) continue;
    // Its symbol shows as the emoji Windows has for it.
    SetIconText(space.symbol.empty() ? space.emoji : space.glyph);
    chosen_swatch_ = space.swatch;
  }
  space_icon_->SetVisible(true);
  space_swatches_->SetVisible(!swatch_buttons_.empty());
  RefreshSwatches();
  profiles_ = core::LoadProfiles();
  chosen_profile_ = 0;
  for (const core::SpaceInfo& space : spaces_) {
    if (space.id != space_) continue;
    for (size_t i = 0; i < profiles_.size(); ++i) {
      if (profiles_[i].folder == space.profile) chosen_profile_ = i;
    }
  }
  chosen_symbol_.clear();
  chosen_picture_.clear();
  icon_cleared_ = false;
  for (const core::SpaceInfo& space : spaces_) {
    if (space.id == space_) chosen_symbol_ = space.symbol;
  }
  space_symbols_->SetVisible(!symbol_buttons_.empty());
  space_picture_->SetVisible(true);
  space_picture_->SetText("Choose picture\xE2\x80\xA6");
  RefreshSymbols();
  EmptyField(space_profile_name_);
  space_profile_->SetVisible(!profiles_.empty());
  RefreshProfileChoice();
  space_note_->SetVisible(false);
  space_note_more_->SetVisible(false);
  space_confirm_->SetText("Save");
  space_cancel_->SetVisible(true);
  PeekSidebar();
  space_panel_->SetVisible(true);
  Relayout();
  space_name_->RequestFocus();
  space_name_->SelectAll(false);
  CHECK_TRACE("space editor open");
}

void BrowserWindow::RefreshSymbols() {
  for (size_t i = 0; i < symbol_buttons_.size() && i < symbols_.size(); ++i) {
    PaintChoice(symbol_buttons_[i], symbols_[i].second == icon_text_);
  }
}

void BrowserWindow::PaintChoice(CefRefPtr<CefLabelButton> button, bool chosen) {
  if (!space_panel_) return;
  const cef_color_t plain = space_panel_->GetBackgroundColor();
  const bool pointed = button->GetState() == CEF_BUTTON_STATE_HOVERED || button->GetState() == CEF_BUTTON_STATE_PRESSED;
  button->SetBackgroundColor(chosen ? Blend(plain, dark_look_ ? Ink() : kAegean, 30) : pointed ? Blend(plain, Ink(), 8) : plain);
}

void BrowserWindow::SetIconText(const std::string& text) {
  icon_text_ = text;  // first: the field says it changed while it does
  if (text.empty()) EmptyField(space_icon_);
  else space_icon_->SetText(text);
}

void BrowserWindow::IconBoxTyped() {
  const std::string text = space_icon_->GetText().ToString();
  if (text == icon_text_) return;  // the cursor moved, or Argo set it
  const std::string kept = core::IconTyped(icon_text_, text);
  if (kept != text) SetIconText(kept);
  icon_text_ = kept;
  chosen_symbol_.clear();
  chosen_picture_.clear();
  icon_cleared_ = core::Trim(kept).empty();
  space_picture_->SetText("Choose picture\xE2\x80\xA6");
  RefreshSymbols();
  CHECK_TRACE("icon box '" << kept << "'");
}

void BrowserWindow::PickSymbol(size_t index) {
  // An icon in place of the emoji or a picked picture. Pressing the chosen one takes it out again.
  const auto& [symbol, emoji] = symbols_[index];
  icon_cleared_ = emoji == icon_text_;
  chosen_symbol_ = icon_cleared_ ? std::string() : symbol;
  chosen_picture_.clear();
  SetIconText(icon_cleared_ ? std::string() : emoji);
  space_picture_->SetText("Choose picture\xE2\x80\xA6");
  RefreshSymbols();
  CHECK_TRACE("icon " << (icon_cleared_ ? "let go: " : "picked: ") << symbol << ", the box has '"
                      << space_icon_->GetText().ToString() << "'");
}

namespace {

// Hands the picked file back to the window.
class PictureDialog : public CefRunFileDialogCallback {
 public:
  explicit PictureDialog(CefRefPtr<BrowserWindow> window) : window_(window) {}
  void OnFileDialogDismissed(const std::vector<CefString>& paths) override {
    if (!paths.empty()) window_->PictureChosen(paths.front().ToString());
  }

 private:
  CefRefPtr<BrowserWindow> window_;
  IMPLEMENT_REFCOUNTING(PictureDialog);
};

}  // namespace

void BrowserWindow::ChoosePicture() {
  CefRefPtr<CefBrowser> browser = ShownBrowser();
  if (!browser) return;
  browser->GetHost()->RunFileDialog(FILE_DIALOG_OPEN, "Choose picture", CefString(), {".png"},
                                    new PictureDialog(this));
}

void BrowserWindow::PictureChosen(const std::string& path) {
  if ((space_panel_mode_ != SpacePanel::kEdit && space_panel_mode_ != SpacePanel::kTabIcon) || !space_picture_) return;
  std::ifstream in(core::PathFromUtf8(path), std::ios::binary);
  const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  if (bytes.empty()) return;
  // ArgoCore takes only a PNG within the Mac's size; Save says if it did.
  chosen_picture_ = CefBase64Encode(bytes.data(), bytes.size()).ToString();
  chosen_symbol_.clear();
  icon_cleared_ = false;
  SetIconText(std::string());
  space_picture_->SetText("Picture chosen");
  RefreshSymbols();
}

void BrowserWindow::RefreshProfileChoice() {
  if (!space_profile_) return;
  const bool made = chosen_profile_ >= profiles_.size();
  space_profile_->SetText(made ? std::string("Profile: New profile")
                               : "Profile: " + profiles_[chosen_profile_].name);
  space_profile_name_->SetVisible(made && space_profile_->IsVisible());
  Relayout();
}

std::string BrowserWindow::SpaceProfile() const {
  for (const core::SpaceInfo& space : spaces_) {
    if (space.id == space_) return space.profile;
  }
  return {};
}

CefRefPtr<CefRequestContext> BrowserWindow::SpaceContext() const {
  if (stronghold_) return StrongholdContext();
  if (incognito_) return IncognitoContext();
  for (const core::SpaceInfo& space : spaces_) {
    if (space.id == space_) return ProfileContext(space.profile);
  }
  return nullptr;
}

void BrowserWindow::ReloadInProfile() {
  std::string profile = "Default";
  for (const core::SpaceInfo& space : spaces_) {
    if (space.id == space_ && !space.profile.empty()) profile = space.profile;
  }
  CHECK_TRACE("space profile " << profile);
  // Each loaded page opens again at its address in the new profile; the old one closes.
  CefRefPtr<CefRequestContext> context = SpaceContext();
  for (Tab& tab : tabs_) {
    if (!tab.view || tab.unloading) continue;
    CefRefPtr<CefBrowserView> old = tab.view;
    CefBrowserSettings settings;
    tab.view = CefBrowserView::CreateBrowserView(this, FirstLoad(tab.url), settings, nullptr, context, this);
    tab.view->SetVisible(false);
    content_->AddChildView(tab.view);
    tab.browser_id = 0;
    if (CefRefPtr<CefBrowser> browser = tab.view->GetBrowser()) tab.browser_id = browser->GetIdentifier();
    old->SetVisible(false);
    if (CefRefPtr<CefBrowser> browser = old->GetBrowser()) {
      retiring_.emplace_back(browser->GetIdentifier(), old);
      browser->GetHost()->CloseBrowser(true);
    } else {
      content_->RemoveChildView(old);
    }
  }
  if (shown_) ShowTab(shown_);
  Relayout();
}

void BrowserWindow::AskDeleteSpace() {
  if (!space_panel_ || space_.empty() || !core::ArgoCoreLoaded()) return;
  std::string title;
  for (const core::SpaceInfo& space : spaces_) {
    if (space.id == space_) title = space.title;
  }
  space_name_->SetVisible(false);
  space_icon_->SetVisible(false);
  space_swatches_->SetVisible(false);
  space_profile_->SetVisible(false);
  space_profile_name_->SetVisible(false);
  space_symbols_->SetVisible(false);
  space_picture_->SetVisible(false);
  if (spaces_.size() < 2) {
    space_panel_mode_ = SpacePanel::kOnlyOne;
    space_heading_->SetText("You need at least one space.");
    space_note_->SetVisible(false);
    space_note_more_->SetVisible(false);
    space_confirm_->SetText("OK");
    space_cancel_->SetVisible(false);
  } else {
    space_panel_mode_ = SpacePanel::kDelete;
    space_heading_->SetText("Delete your \xE2\x80\x9C" + title + "\xE2\x80\x9D Space?");
    space_note_->SetText("This will archive all the tabs");
    space_note_more_->SetText("and folders inside it.");
    space_note_->SetVisible(true);
    space_note_more_->SetVisible(true);
    space_confirm_->SetText("Delete");
    space_cancel_->SetVisible(true);
  }
  PeekSidebar();
  space_panel_->SetVisible(true);
  Relayout();
  space_cancel_->RequestFocus();
}

void BrowserWindow::AskClearHistory(bool everything) {
  if (!space_panel_ || !core::ArgoCoreLoaded()) return;
  clear_choices_ = core::ClearHistoryChoices();
  if (clear_choices_.empty()) return;
  clear_everything_ = everything;
  chosen_clear_ = 0;  // Last hour, as Chrome's dialog opens on it
  space_panel_mode_ = SpacePanel::kClearHistory;
  space_name_->SetVisible(false);
  space_icon_->SetVisible(false);
  space_swatches_->SetVisible(false);
  space_profile_name_->SetVisible(false);
  space_symbols_->SetVisible(false);
  space_picture_->SetVisible(false);
  if (everything) {
    space_heading_->SetText("Clear Browsing Data");
    space_note_->SetText("History from this time goes, with");
    space_note_more_->SetText("every cookie and cached file.");
  } else {
    space_heading_->SetText("Clear History");
    space_note_->SetText("Pages visited and tabs closed in this");
    space_note_more_->SetText("time leave history and the archive.");
  }
  space_note_->SetVisible(true);
  space_note_more_->SetVisible(true);
  space_profile_->SetVisible(true);
  RefreshClearChoice();
  space_confirm_->SetText("Clear");
  space_cancel_->SetVisible(true);
  PeekSidebar();
  space_panel_->SetVisible(true);
  Relayout();
  space_cancel_->RequestFocus();
  CHECK_TRACE((everything ? "clear browsing data asked" : "clear history asked"));
}

void BrowserWindow::RefreshClearChoice() {
  if (!space_profile_ || clear_choices_.empty()) return;
  space_profile_->SetText("Time: " + clear_choices_[chosen_clear_ % clear_choices_.size()].second);
  Relayout();
}

void BrowserWindow::ClearChosenHistory() {
  if (!clear_choices_.empty()) {
    const auto& [period, name] = clear_choices_[chosen_clear_ % clear_choices_.size()];
    const int removed = core::ClearHistory(period);
    CHECK_TRACE("cleared history, " << name << ": " << removed << " pages");
    // All time: the icons name every site, so they go too; pages load theirs again.
    if (name == "All time") {
      ForgetSiteIcons();
      CHECK_TRACE("cleared the sites' icons");
    }
    if (clear_everything_) ClearCookiesAndCache();
  }
  CloseSpacePanel();
}

namespace {
// A folder named by the environment (%LOCALAPPDATA%), empty when it isn't set.
std::filesystem::path EnvFolder(const char* name) {
#if defined(_WIN32)
  const std::wstring wide(name, name + std::strlen(name));
  wchar_t* value = nullptr;
  size_t size = 0;
  if (_wdupenv_s(&value, &size, wide.c_str()) != 0 || !value) return {};
  std::filesystem::path folder(value);
  std::free(value);
  return folder;
#else
  const char* value = std::getenv(name);
  return value ? std::filesystem::path(value) : std::filesystem::path();
#endif
}
}  // namespace

std::vector<core::ImportSource> BrowserWindow::ImportSources() {
  // The website check brings its own browser folder, so it never reads the PC's.
  std::filesystem::path local = EnvFolder("LOCALAPPDATA");
  std::filesystem::path roaming = EnvFolder("APPDATA");
  if (checking_) {
    if (const std::filesystem::path test = EnvFolder("ARGO_TEST_LOCALAPPDATA"); !test.empty()) local = roaming = test;
  }
  return core::BookmarkSources(local, roaming);
}

void BrowserWindow::AskImportBookmarks() {
  if (!space_panel_ || !core::ArgoCoreLoaded()) return;
  import_sources_ = ImportSources();
  chosen_import_ = 0;
  space_name_->SetVisible(false);
  space_icon_->SetVisible(false);
  space_swatches_->SetVisible(false);
  space_profile_name_->SetVisible(false);
  space_symbols_->SetVisible(false);
  space_picture_->SetVisible(false);
  space_heading_->SetText("Import Bookmarks");
  if (import_sources_.empty()) {
    space_panel_mode_ = SpacePanel::kOnlyOne;
    space_note_->SetText("No other browser on this PC");
    space_note_more_->SetText("has bookmarks or tabs to bring over.");
    space_profile_->SetVisible(false);
    space_confirm_->SetText("OK");
    space_cancel_->SetVisible(false);
  } else {
    space_panel_mode_ = SpacePanel::kImport;
    space_profile_->SetVisible(true);
    RefreshImportChoice();
    space_confirm_->SetText("Import");
    space_cancel_->SetVisible(true);
  }
  space_note_->SetVisible(true);
  space_note_more_->SetVisible(true);
  PeekSidebar();
  space_panel_->SetVisible(true);
  Relayout();
  (space_cancel_->IsVisible() ? space_cancel_ : space_confirm_)->RequestFocus();
  CHECK_TRACE("import asked, " << import_sources_.size() << " browsers with bookmarks or tabs");
}

void BrowserWindow::RefreshImportChoice() {
  if (!space_profile_ || import_sources_.empty()) return;
  const core::ImportSource& source = import_sources_[chosen_import_ % import_sources_.size()];
  space_profile_->SetText("From: " + source.name);
  space_note_->SetText(source.has_spaces() ? "Its spaces come over with their" : "Each profile becomes a space:");
  space_note_more_->SetText(source.has_spaces() ? "favorites, pinned tabs and folders." : "bookmarks pinned, open tabs in Today.");
  Relayout();
}

void BrowserWindow::ImportChosenBookmarks() {
  if (import_sources_.empty()) {
    CloseSpacePanel();
    return;
  }
  const core::ImportSource source = import_sources_[chosen_import_ % import_sources_.size()];
  SaveTabs();  // this space's tabs, before the file gains spaces
  std::vector<std::string> added;
  int open_tabs = 0;
  const int count = core::ImportBookmarks(source, &added, &open_tabs);
  LookAgainForSiteIcons();
  CHECK_TRACE("imported " << count << " bookmarks and " << open_tabs << " open tabs from " << source.name << " into "
                          << added.size() << " spaces");
  CloseSpacePanel();
  if (count < 0 || added.empty()) {
    AlertSound();
    return;
  }
  SpacesChanged();
  // The first new space comes into view, its bookmarks as pinned tabs.
  SwitchSpace(added.front());
}

void BrowserWindow::CloseSpacePanel() {
  space_panel_mode_ = SpacePanel::kNone;
  if (!space_panel_ || !space_panel_->IsVisible()) return;
  space_panel_->SetVisible(false);
  Relayout();
  // Back to where typing goes: the field on a start page, else the page.
  if (const Tab* tab = ShownTab()) {
    if (core::IsStartPage(tab->url) && address_) {
      // Its address, selected, so what's typed next replaces anything the bar left.
      ShowAddress(tab->url);
      address_->SelectAll(false);
      BringOutToolbar();
      address_->RequestFocus();
      SettleSidebar();
      CHECK_TRACE("field after the panel: '" << address_->GetText().ToString() << "'");
    } else if (tab->view) {
      tab->view->RequestFocus();
    }
  }
  SettleSidebar();
}

void BrowserWindow::SaveSpaceName() {
  if (space_panel_mode_ == SpacePanel::kLanguages) {
    SaveLanguages();
    return;
  }
  if (space_panel_mode_ == SpacePanel::kTabIcon) {
    SaveTabIcon();
    return;
  }
  if (space_panel_mode_ == SpacePanel::kPinnedPage) {
    SavePinnedPage();
    return;
  }
  if (space_panel_mode_ == SpacePanel::kTab && space_name_) {
    if (Tab* tab = FindTab(editing_tab_)) {
      // Trimmed, and nothing left is no name: the page's title shows again (SidebarStore.rename).
      tab->name = core::Trim(space_name_->GetText().ToString());
      RefreshTabRow(*tab);
      SaveTabs();
      CHECK_TRACE("tab named '" << tab->name << "'");
    }
    editing_tab_ = 0;
    CloseSpacePanel();
    return;
  }
  if (space_panel_mode_ == SpacePanel::kFolder && space_name_) {
    if (Folder* folder = FindFolder(editing_folder_)) {
      const std::string name = core::Trim(space_name_->GetText().ToString());
      folder->name = name.empty() ? std::string("Untitled") : name;
      RefreshFolderRow(*folder);
      SaveTabs();
      CHECK_TRACE("folder named " << folder->name);
    }
    editing_folder_.clear();
    CloseSpacePanel();
    return;
  }
  if (space_panel_mode_ != SpacePanel::kEdit || !space_name_) return;
  const std::string title = core::Trim(space_name_->GetText().ToString());
  const std::string icon = space_icon_ ? core::Trim(space_icon_->GetText().ToString()) : std::string();
  if (core::RenameSpace(space_, title)) CHECK_TRACE("space renamed to " << title);
  // The box holds a typed emoji or a picked symbol's, which is kept as the symbol the Mac knows; a picture leaves it empty.
  const std::string emoji = chosen_symbol_.empty() ? icon : std::string();
  if (core::StyleSpace(space_, emoji, chosen_swatch_)) CHECK_TRACE("space icon '" << emoji << "', colour " << chosen_swatch_);
  if (!chosen_picture_.empty()) {
    if (core::SetSpacePicture(space_, chosen_picture_)) CHECK_TRACE("space picture saved");
  } else if (!chosen_symbol_.empty() || (icon.empty() && icon_cleared_)) {
    if (core::SetSpaceSymbol(space_, chosen_symbol_)) CHECK_TRACE("space symbol '" << chosen_symbol_ << "'");
  }
  // The profile: one of the list, or a new one when a name was typed for it.
  std::string profile_before;
  for (const core::SpaceInfo& space : spaces_) {
    if (space.id == space_) profile_before = space.profile;
  }
  SaveTabs();  // the favorites as the window has them, before they may move to another list
  if (chosen_profile_ < profiles_.size()) {
    core::SetSpaceProfile(space_, profiles_[chosen_profile_].id, std::string());
  } else if (!core::Trim(space_profile_name_->GetText().ToString()).empty()) {
    core::SetSpaceProfile(space_, std::string(), space_profile_name_->GetText().ToString());
  }
  SpacesChanged();
  // The pages open again in the new profile before the panel closes, so the field it
  // leaves selected for typing stays that way.
  for (const core::SpaceInfo& space : spaces_) {
    if (space.id != space_ || space.profile == profile_before) continue;
    // Favorites belong to the profile when they're shared: the space shows its new profile's list.
    if (core::SharedFavoritesOn()) ReloadFavorites();
    ReloadInProfile();
  }
  CloseSpacePanel();
}

void BrowserWindow::DeleteShownSpace() {
  CloseSpacePanel();
  if (spaces_.size() < 2 || space_.empty()) return;
  const std::string leaving = space_;
  SaveTabs();  // its tabs as they are, for the archive
  const std::vector<core::SavedTab> held = core::SpaceTabs(leaving);
  std::string next;
  for (const core::SpaceInfo& space : spaces_) {
    if (space.id != leaving && next.empty() && !HolderOf(space.id, true)) next = space.id;
  }
  if (next.empty()) {
    // Every other space is in another window, and this window needs one to show.
    CHECK_TRACE("not deleting space " << leaving << ": the others are in other windows");
    AlertSound();
    return;
  }
  SwitchSpace(next);
  if (space_ == leaving || !core::DeleteSpace(leaving)) return;
  for (const core::SavedTab& tab : held) core::ArchiveTab(tab.url, tab.title, tab.id, leaving, "spaceDeleted");
  CloseParked(leaving);
  SpacesChanged();
  CHECK_TRACE("deleted space " << leaving << ", " << held.size() << " tabs archived");
}

void BrowserWindow::CloseParked(const std::string& leaving) {
  // Its pages, parked by the switch, close; OnBeforeClose lets them go.
  if (auto it = parked_.find(leaving); it != parked_.end()) {
    for (const Tab& tab : it->second.tabs) {
      if (!tab.view) continue;
      if (CefRefPtr<CefBrowser> browser = tab.view->GetBrowser()) browser->GetHost()->CloseBrowser(true);
    }
    // Unloaded ones have no page to close.
    std::erase_if(it->second.tabs, [](const Tab& tab) { return !tab.view; });
    if (it->second.tabs.empty()) parked_.erase(it);
  }
}

void BrowserWindow::MoveBlankTo(const std::string& space) {
  if (!blank_ || !window_) return;
  // The pages, the shown one last so it is the one in front where they go.
  std::vector<const Tab*> pages;
  const Tab* shown = ShownTab();
  for (const Tab& tab : tabs_) {
    if (&tab != shown && !tab.url.empty() && !core::IsBuiltInPage(tab.url)) pages.push_back(&tab);
  }
  if (shown && !shown->url.empty() && !core::IsBuiltInPage(shown->url)) pages.push_back(shown);
  std::string title = space;
  for (const core::SpaceInfo& info : spaces_) {
    if (info.id == space) title = info.title;
  }
  if (BrowserWindow* holder = HolderOf(space, true)) {
    for (const Tab* tab : pages) holder->OpenTab(tab->url);
    holder->Activate();
  } else {
    if (BrowserWindow* parked = HolderOf(space, false)) parked->ReleaseParked(space);
    for (const Tab* tab : pages) core::AddTodayTab(space, tab->url, tab->name.empty() ? tab->title : tab->name);
    Open(std::string(), std::string(), space);
  }
  CHECK_TRACE("blank window moved " << pages.size() << " tabs to " << title);
  window_->Close();
}

bool BrowserWindow::MoveShownTab(const std::string& space) { return MoveTab(shown_, space); }

bool BrowserWindow::MoveTab(int id, const std::string& space) {
  Tab* tab = FindTab(id);
  if (!tab || space == space_ || tab->url.empty() || core::IsBuiltInPage(tab->url) || incognito_) return false;
  if (BrowserWindow* holder = HolderOf(space, true)) {
    // That window has the space's tabs: the page opens there, and leaves here.
    holder->OpenTab(tab->url);
    holder->Activate();
  } else {
    if (BrowserWindow* parked = HolderOf(space, false)) parked->ReleaseParked(space);
    if (!core::AddTodayTab(space, tab->url, tab->title)) return false;
  }
  CHECK_TRACE("moved a tab to " << space);
  // The window keeps a tab: the last one moving leaves a start page.
  if (tabs_.size() == 1) NewTab(std::string());
  // It leaves this space whatever its place here, and isn't archived.
  if (Tab* moving = FindTab(id)) {
    moving->section = "today";
    moving->parent.clear();
  }
  std::erase(order_, "t" + std::to_string(id));
  CloseTab(id, nullptr);
  return true;
}

// ---- Tabs ------------------------------------------------------------------

int BrowserWindow::AddTab(CefRefPtr<CefBrowserView> view, const std::string& section) {
  Tab tab;
  tab.id = next_id_++;
  tab.view = view;
  tab.section = section;
  if (CefRefPtr<CefBrowser> browser = view ? view->GetBrowser() : nullptr) {
    tab.browser_id = browser->GetIdentifier();
  }

  tab.row = CefPanel::CreatePanel(nullptr);
  tab.label = MakeButton("New tab", "Show tab", false);
  tab.label->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_LEFT);
  TurnHighlightOff(tab.label);
  tab.mute = MakeButton(MutedGlyph(), "Unmute tab", true);
  tab.mute->SetFontList(kSymbolFonts);
  tab.mute->SetEnabledTextColors(Secondary());
  tab.mute->SetVisible(false);
  tab.close = MakeButton(CloseIcon(), "Close tab", true);
  tab.recording = MakeButton("", "Using the camera or the microphone", false);
  tab.recording->SetImage(CEF_BUTTON_STATE_NORMAL, RowIcon(core::RowGlyph::kDot, kRecording));
  tab.recording->SetInsets(CefInsets(0, 6, 0, 0));
  tab.recording->SetMinimumSize(CefSize(core::kGlyphSide + 6, core::kGlyphSide));
  tab.recording->SetFocusable(false);
  tab.recording->SetVisible(false);
  // Developer Mode's host and port (the Mac's subtitle), beside the title in the row.
  tab.developer = MakeButton("", "Developer Mode", false);
  tab.developer->SetFontList(kSmallFont);
  tab.developer->SetEnabledTextColors(Secondary());
  tab.developer->SetVisible(false);
  tab.developer->SetFocusable(false);
  for (const CefRefPtr<CefLabelButton>& button : {tab.mute, tab.close, tab.developer, tab.recording}) TurnHighlightOff(button);
  tab.row->AddChildView(tab.recording);  // leads the row, as the Mac's dot
  tab.row->AddChildView(tab.label);
  tab.row->AddChildView(tab.developer);
  tab.row->AddChildView(tab.mute);
  tab.row->AddChildView(tab.close);
  LayoutRow(tab.row, tab.label, 0);

  // Favorites, then pinned tabs, then Today: a new tab goes last in its place.
  auto rank = [](const std::string& place) { return place == "favorite" ? 0 : place == "pinned" ? 1 : 2; };
  auto at = std::find_if(tabs_.begin(), tabs_.end(), [&](const Tab& t) { return rank(t.section) > rank(section); });
  const int id = tab.id;
  tabs_.insert(at, tab);
  if (section != "today") PlaceEntry("t" + std::to_string(id), section, std::string());
  if (view) {
    view->SetVisible(false);
    content_->AddChildView(view);
    // Adding the view to the window creates its browser, and OnBrowserCreated runs
    // before the tab has it: take the id here, or the page's address and title
    // never reach the tab.
    if (CefRefPtr<CefBrowser> browser = view->GetBrowser()) FindTab(id)->browser_id = browser->GetIdentifier();
  }
  RebuildTabRows();
  RefreshTabRow(*FindTab(id));
  Relayout();
  return id;
}

void BrowserWindow::RebuildTabRows() {
  if (!tab_list_ || !tab_divider_) return;
  tab_list_->RemoveAllChildViews();
  // A favorite or pinned tab order_ doesn't hold yet goes at the end of its place.
  for (Tab& tab : tabs_) {
    if (tab.section == "today") continue;
    if (!tab.parent.empty() && !FindFolder(tab.parent)) tab.parent.clear();
    const std::string key = "t" + std::to_string(tab.id);
    if (std::find(order_.begin(), order_.end(), key) == order_.end()) PlaceEntry(key, tab.section, tab.parent);
  }
  const std::string shown_key = "t" + std::to_string(shown_);
  // A collapsed pinned section keeps only the open tab's row and the one last open.
  std::optional<std::set<std::string>> pinned_listed;
  if (!own_space_ && CollapsedPinned().count(space_)) {
    std::vector<std::string> rows;
    for (const std::string& key : order_) {
      if (EntryParent(key).empty() && EntrySection(key) == "pinned") rows.push_back(key);
    }
    auto peek = pinned_peek_.find(space_);
    const std::vector<std::string> listed =
        core::PinnedListed(PinnedRowOf(shown_), peek == pinned_peek_.end() ? std::string() : peek->second, rows);
    pinned_listed.emplace(listed.begin(), listed.end());
  }
  for (const std::string& key : order_) {
    if (pinned_listed && EntrySection(key) == "pinned") {
      std::string root = key;
      for (std::string up = EntryParent(root); !up.empty(); up = EntryParent(root)) root = "f" + up;
      if (!pinned_listed->count(root)) continue;
    }
    // Inside a closed folder only the shown tab stays in sight.
    int depth = 0;
    bool hidden = false;
    for (std::string up = EntryParent(key); !up.empty(); up = EntryParent("f" + up)) {
      const Folder* folder = FindFolder(up);
      if (!folder) break;
      ++depth;
      hidden |= !folder->open && key != shown_key;
    }
    if (hidden) continue;
    if (key[0] == 't') {
      if (const Tab* tab = FindTab(std::stoi(key.substr(1)))) {
        LayoutRow(tab->row, tab->label, depth);
        tab_list_->AddChildView(tab->row);
      }
    } else if (const Folder* folder = FindFolder(key.substr(1))) {
      LayoutRow(folder->row, folder->label, depth);
      RefreshFolderRow(*folder);
      tab_list_->AddChildView(folder->row);
    }
  }
  if (!order_.empty()) tab_list_->AddChildView(tab_divider_);
  if (tidy_row_ && TidyTabsOffered()) {
    tidy_->SetText(tidying_ ? "Tidying\xE2\x80\xA6" : "Tidy");
    tidy_->SetEnabled(!tidying_);
    tab_list_->AddChildView(tidy_row_);
  }
  if (instant_row_ && (instant_running_ > 0 || instant_failed_)) {
    instant_label_->SetText(instant_running_ > 0 ? InstantLinksSearching() : std::string("Oops, something went wrong."));
    instant_label_->SetEnabledTextColors(Secondary());
    tab_list_->AddChildView(instant_row_);
  }
  // A group holds Today tabs outside splits; one left with none goes.
  for (Tab& tab : tabs_) {
    if (tab.section != "today" || tab.split || !FindGroup(tab.group)) tab.group = 0;
  }
  std::erase_if(groups_, [&](TodayGroup& group) {
    if (std::any_of(tabs_.begin(), tabs_.end(), [&](const Tab& t) { return t.group == group.id; })) {
      group.held = true;
      return false;
    }
    return group.held;
  });
  // A group's tabs sit together, where its first one is (tabs_ changes only when they don't).
  if (!groups_.empty()) {
    std::vector<Tab> ordered;
    std::set<int> placed;
    ordered.reserve(tabs_.size());
    for (size_t i = 0; i < tabs_.size(); ++i) {
      if (!tabs_[i].group) {
        ordered.push_back(tabs_[i]);
      } else if (placed.insert(tabs_[i].group).second) {
        for (size_t j = i; j < tabs_.size(); ++j) {
          if (tabs_[j].group == tabs_[i].group) ordered.push_back(tabs_[j]);
        }
      }
    }
    if (!std::equal(ordered.begin(), ordered.end(), tabs_.begin(),
                    [](const Tab& a, const Tab& b) { return a.id == b.id; })) {
      tabs_ = std::move(ordered);
    }
  }
  // A split's row comes before its panes, which sit under it; a group's before its tabs, which a closed group
  // hides but for the one shown.
  int last_split = 0;
  int last_group = 0;
  for (const Tab& tab : tabs_) {
    if (tab.section != "today") continue;
    if (tab.group && tab.group != last_group) {
      if (const TodayGroup* group = FindGroup(tab.group)) {
        LayoutRow(group->row, group->label, 0);
        RefreshGroupRow(*group);
        tab_list_->AddChildView(group->row);
      }
    }
    last_group = tab.group;
    if (tab.group) {
      const TodayGroup* group = FindGroup(tab.group);
      if (group && !group->open && tab.id != shown_) continue;
      LayoutRow(tab.row, tab.label, 1);
      tab_list_->AddChildView(tab.row);
      continue;
    }
    if (tab.split && tab.split != last_split) {
      if (SplitView* split = FindSplit(tab.split)) {
        LayoutRow(split->row, split->label, 0);
        RefreshSplitRow(*split);
        tab_list_->AddChildView(split->row);
      }
    }
    last_split = tab.split;
    LayoutRow(tab.row, tab.label, tab.split ? 1 : 0);
    tab_list_->AddChildView(tab.row);
  }
  // A row that left the list under the pointer never hears that the pointer went: it would stay lit wherever it is now.
  // A view put in the window takes its theme's colour, in place of the one it was given.
  for (const Tab& tab : tabs_) {
    RestRow(tab.row);
    PaintTabRow(tab);
  }
  for (const Folder& folder : folders_) RestRow(folder.row), PaintPlainRow(folder.row);
  for (const SplitView& split : splits_) RestRow(split.row), PaintPlainRow(split.row);
  for (const TodayGroup& group : groups_) RestRow(group.row), PaintPlainRow(group.row);
  for (const CefRefPtr<CefPanel>& row : {tidy_row_, instant_row_}) RestRow(row), PaintPlainRow(row);
  tab_divider_->SetBackgroundColor(DividerColor());
}

void BrowserWindow::MoveToSection(int id, const std::string& section, const std::string& folder) {
  if (own_space_) return;  // its tabs stay in Today, kept nowhere
  // A pane leaves its split first, as the Mac's pinTab takes it out.
  if (const Tab* pane = FindTab(id); pane && pane->split && section != "today") SeparateFromSplit(id, false);
  auto it = std::find_if(tabs_.begin(), tabs_.end(), [&](const Tab& t) { return t.id == id; });
  if (it == tabs_.end() || (it->section == section && it->parent == folder)) return;
  Tab tab = *it;
  const bool pinning = section == "pinned" && tab.section != "pinned";
  tabs_.erase(it);
  tab.section = section;
  tab.parent = folder;
  auto rank = [](const std::string& place) { return place == "favorite" ? 0 : place == "pinned" ? 1 : 2; };
  // Pinned and favorites take it last; Today takes it first (the Mac's unpinTab).
  auto at = section == "today"
      ? std::find_if(tabs_.begin(), tabs_.end(), [&](const Tab& t) { return rank(t.section) >= 2; })
      : std::find_if(tabs_.begin(), tabs_.end(), [&](const Tab& t) { return rank(t.section) > rank(section); });
  tabs_.insert(at, tab);
  const std::string key = "t" + std::to_string(id);
  if (section == "today") {
    std::erase(order_, key);
  } else {
    PlaceEntry(key, section, folder);
  }
  std::string folder_name;
  if (Folder* holder = FindFolder(folder)) {
    SetFolderOpen(*holder, true);
    folder_name = " in folder " + holder->name;
  }
  RebuildTabRows();
  Relayout();
  SaveTabs();
  CHECK_TRACE("tab moved to " << section << folder_name);
  if (pinning) TidyTitle(id, false);
}

void BrowserWindow::MoveAfter(int id, int after) {
  const Tab* target = FindTab(after);
  if (id == after || !target || target->split) return;
  MoveToSection(id, target->section, target->parent);
  auto it = std::find_if(tabs_.begin(), tabs_.end(), [&](const Tab& t) { return t.id == id; });
  target = FindTab(after);
  if (it == tabs_.end() || !target || it->section != target->section || it->split) return;
  Tab tab = *it;
  tab.group = target->group;
  tabs_.erase(it);
  it = std::find_if(tabs_.begin(), tabs_.end(), [&](const Tab& t) { return t.id == after; });
  tabs_.insert(it + 1, tab);
  const std::string key = "t" + std::to_string(id);
  if (const auto place = std::find(order_.begin(), order_.end(), "t" + std::to_string(after)); place != order_.end()) {
    std::erase(order_, key);
    order_.insert(std::find(order_.begin(), order_.end(), "t" + std::to_string(after)) + 1, key);
  }
  RebuildTabRows();
  Relayout();
  SaveTabs();
  CHECK_TRACE("tab moved after another");
}

namespace {
// The language Windows shows, named in English as the Mac names it for its model ("French").
std::string DisplayLanguage() {
#if defined(_WIN32)
  wchar_t name[LOCALE_NAME_MAX_LENGTH];
  wchar_t language[128];
  if (GetUserDefaultLocaleName(name, LOCALE_NAME_MAX_LENGTH) &&
      GetLocaleInfoEx(name, LOCALE_SENGLISHLANGUAGENAME, language, 128)) {
    return CefString(language).ToString();
  }
#endif
  return "English";
}

// ARGO_TIDY_FAKE_MODEL=1 in the website check, as on the Mac: the title up to its first separator, as the model's
// answer, so a runner without the model renames ("Example Domain - Test" -> "Example Domain").
std::string FakeTidyAnswer(const std::string& title) {
  const char* value = std::getenv("ARGO_TIDY_FAKE_MODEL");
  if (!value || std::string(value) != "1") return std::string();
  const size_t cut = title.find_first_of("|-:");
  std::string name = core::Trim(title.substr(0, cut));
  CefRefPtr<CefDictionaryValue> answer = CefDictionaryValue::Create();
  answer->SetString("filtered", name);
  answer->SetString("rewritten", name);
  CefRefPtr<CefValue> text = CefValue::Create();
  text->SetDictionary(answer);
  // As argo-model.exe --ask says it.
  CefRefPtr<CefDictionaryValue> line = CefDictionaryValue::Create();
  line->SetBool("ok", true);
  line->SetString("status", "complete");
  line->SetString("text", CefWriteJSON(text, JSON_WRITER_DEFAULT));
  CefRefPtr<CefValue> said = CefValue::Create();
  said->SetDictionary(line);
  return CefWriteJSON(said, JSON_WRITER_DEFAULT).ToString();
}
}  // namespace

namespace {
// ARGO_TIDY_FAKE_MODEL=1 in the website check: the file's name tidied by hand, as the Mac's test copies do
// ("report_2026-12_884.pdf" -> "Report.pdf"), in argo-model.exe's words.
std::string FakeTidyDownloadAnswer(const std::string& file) {
  const char* value = std::getenv("ARGO_TIDY_FAKE_MODEL");
  if (!value || std::string(value) != "1") return std::string();
  const size_t dot = file.rfind('.');
  std::string stem = dot == std::string::npos ? file : file.substr(0, dot);
  std::string words;
  bool start = true;
  for (char c : stem) {
    if (c == '_' || c == '-' || c == ' ') {
      if (!words.empty() && words.back() != ' ') words += ' ';
      start = true;
    } else if (c < '0' || c > '9') {
      words += start ? static_cast<char>(std::toupper(static_cast<unsigned char>(c))) : c;
      start = false;
    }
  }
  words = core::Trim(words);
  CefRefPtr<CefDictionaryValue> answer = CefDictionaryValue::Create();
  answer->SetString("newName", dot == std::string::npos ? words : words + file.substr(dot));
  CefRefPtr<CefValue> text = CefValue::Create();
  text->SetDictionary(answer);
  CefRefPtr<CefDictionaryValue> line = CefDictionaryValue::Create();
  line->SetBool("ok", true);
  line->SetString("status", "complete");
  line->SetString("text", CefWriteJSON(text, JSON_WRITER_DEFAULT));
  CefRefPtr<CefValue> said = CefValue::Create();
  said->SetDictionary(line);
  return CefWriteJSON(said, JSON_WRITER_DEFAULT).ToString();
}

// `path` moved to a free name `name` beside it ("Report (1).pdf" when taken); the new path, empty when it couldn't.
std::filesystem::path MoveBeside(const std::filesystem::path& path, const std::string& name) {
  std::error_code error;
  if (!std::filesystem::exists(path, error)) return {};
  const std::filesystem::path folder = path.parent_path();
  std::string free = name;
  for (int n = 1; std::filesystem::exists(folder / core::PathFromUtf8(free), error); ++n) {
    if (n > 100) return {};
    const size_t dot = name.rfind('.');
    free = dot == std::string::npos ? name + " (" + std::to_string(n) + ")"
                                    : name.substr(0, dot) + " (" + std::to_string(n) + ")" + name.substr(dot);
  }
  const std::filesystem::path to = folder / core::PathFromUtf8(free);
  std::filesystem::rename(path, to, error);
  return error ? std::filesystem::path() : to;
}
}  // namespace

void BrowserWindow::TidyDownload(const std::string& path, const std::string& title, const std::string& url,
                                 const std::string& download_url) {
  const std::string original = core::PathToUtf8(core::PathFromUtf8(path).filename());
  const std::string fake = checking_ ? FakeTidyDownloadAnswer(original) : std::string();
  if (fake.empty() && !core::ModelReady(ModelBridge::State())) return;
  const std::string request = core::TidyDownloadRequest(original, title, url, download_url, DisplayLanguage());
  if (request.find("\"state\":\"ok\"") == std::string::npos) return;
  CHECK_TRACE("tidy download: asking for " << original);
  CefRefPtr<BrowserWindow> self(this);
  auto named = [self, path, original](const std::string& line) {
    std::string status;
    std::string text;
    if (CefRefPtr<CefValue> said = CefParseJSON(line, JSON_PARSER_RFC); said && said->GetType() == VTYPE_DICTIONARY) {
      CefRefPtr<CefDictionaryValue> answer = said->GetDictionary()->Copy(false);
      status = answer->GetString("status").ToString();
      text = answer->GetString("text").ToString();
    }
    const std::string name = status == "complete" ? core::TidyDownloadName(text, original) : std::string();
    if (name.empty()) {
      CHECK_TRACE_OF(self, "tidy download: kept " << original << " (" << (status.empty() ? "no answer" : status) << ")");
      return;
    }
    const std::filesystem::path to = MoveBeside(core::PathFromUtf8(path), name);
    if (to.empty()) {
      CHECK_TRACE_OF(self, "tidy download: couldn't rename " << original);
      return;
    }
    const std::string moved = core::PathToUtf8(to);
    core::MoveDownload(path, moved);
    self->RefreshDownloads();
    // Arc's card: "Download renamed to:" with a way back, for 8 seconds.
    self->ShowNotice("Download renamed to " + core::PathToUtf8(to.filename()) + ". Click to revert");
    self->tidy_rename_ = std::make_pair(path, moved);
    CHECK_TRACE_OF(self, "tidy download: renamed to " << core::PathToUtf8(to.filename()));
  };
  if (!fake.empty()) {
    named(fake);
    return;
  }
  ModelBridge::Ask(request, named);
}

void BrowserWindow::RevertTidyDownload() {
  if (!tidy_rename_) return;
  const auto [from, to] = *tidy_rename_;
  tidy_rename_.reset();
  const std::filesystem::path back =
      MoveBeside(core::PathFromUtf8(to), core::PathToUtf8(core::PathFromUtf8(from).filename()));
  if (back.empty()) return;
  core::MoveDownload(to, core::PathToUtf8(back));
  RefreshDownloads();
  ShowNotice("Download name reverted");
  CHECK_TRACE("tidy download: reverted to " << core::PathToUtf8(back.filename()));
}

void BrowserWindow::TidyTitle(int id, bool compact) {
  Tab* tab = FindTab(id);
  if (!tab || tab->section != "pinned" || !tab->name.empty() || tab->url.empty() || core::IsBuiltInPage(tab->url)) {
    return;
  }
  const std::string fake = checking_ ? FakeTidyAnswer(tab->title) : std::string();
  if (fake.empty() && !core::ModelReady(ModelBridge::State())) return;
  const std::string request = core::TidyTitleRequest(tab->title, tab->url, DisplayLanguage(), compact);
  CefRefPtr<CefValue> read = CefParseJSON(request, JSON_PARSER_RFC);
  if (!read || read->GetType() != VTYPE_DICTIONARY) return;
  CefRefPtr<CefDictionaryValue> object = read->GetDictionary()->Copy(false);
  if (object->GetString("state").ToString() != "ok") return;
  const std::string shown = object->GetString("shown").ToString();
  const std::string url = tab->url;
  CHECK_TRACE("tidy title: asking for '" << tab->title << "'");
  CefRefPtr<BrowserWindow> self(this);
  auto named = [self, id, shown, url, compact](const std::string& line) {
    std::string status;
    std::string text;
    if (CefRefPtr<CefValue> said = CefParseJSON(line, JSON_PARSER_RFC); said && said->GetType() == VTYPE_DICTIONARY) {
      CefRefPtr<CefDictionaryValue> answer = said->GetDictionary()->Copy(false);
      status = answer->GetString("status").ToString();
      text = answer->GetString("text").ToString();
    }
    // The Mac's one retry, shorter, when the prompt didn't fit.
    if (status == "tooLong" && !compact) {
      self->TidyTitle(id, true);
      return;
    }
    Tab* now = self->FindTab(id);
    // Only while it is still pinned on the same page with no name of its own (the Mac's canApply).
    if (status != "complete" || !now || now->section != "pinned" || !now->name.empty() || now->url != url) {
      CHECK_TRACE_OF(self, "tidy title: not renamed (" << (status.empty() ? "no answer" : status) << ")");
      return;
    }
    const int width = now->label ? now->label->GetBounds().width : 0;
    const int room = width > 0 ? width / 8 : 24;  // about 8 pixels a character in the sidebar's font
    const std::string name = core::TidyTitleName(text, shown, room);
    if (name.empty()) {
      CHECK_TRACE_OF(self, "tidy title: kept the title");
      return;
    }
    now->name = name;
    self->RefreshTabRow(*now);
    self->SaveTabs();
    CHECK_TRACE_OF(self, "tidy title: named '" << name << "'");
  };
  if (!fake.empty()) {
    named(fake);
    return;
  }
  ModelBridge::Ask(request, named);
}

namespace {
// Shift as the pointer reaches a link; the website check holds it with ARGO_TEST_PREVIEW_SHIFT=1.
bool ShiftHeld(bool checking) {
  if (checking) {
    if (const char* held = std::getenv("ARGO_TEST_PREVIEW_SHIFT"); held && std::string(held) == "1") return true;
  }
#if defined(_WIN32)
  return (GetKeyState(VK_SHIFT) & 0x8000) != 0;
#else
  return false;
#endif
}

// The card's height for what it shows: its rows and lines, roughly, at the card's 300 pixel width.
int CardHeight(const std::string& state, const std::string& card) {
  if (state == "link") return 52;
  if (state == "loading") return 104;
  if (state != "ok") return 78;
  int height = 32 + 20 + 22;
  CefRefPtr<CefValue> read = CefParseJSON(card, JSON_PARSER_RFC);
  if (read && read->GetType() == VTYPE_DICTIONARY) {
    CefRefPtr<CefDictionaryValue> object = read->GetDictionary();
    const size_t quick = object->GetString("quickSummary").ToString().size();
    if (quick) height += 12 + 19 * static_cast<int>(1 + quick / 40);
    CefRefPtr<CefListValue> details = object->GetList("details");
    for (size_t i = 0; details && i < details->GetSize(); ++i) {
      CefRefPtr<CefDictionaryValue> d = details->GetDictionary(i);
      const size_t length = d->GetString("label").ToString().size() + d->GetString("info").ToString().size();
      height += 6 + 19 * static_cast<int>(1 + length / 36);
    }
  }
  return (std::min)(height, 360);
}
}  // namespace

void BrowserWindow::PreviewHover(CefRefPtr<CefBrowser> browser, const std::string& link) {
  if (link == preview_link_) return;
  preview_link_ = link;
  const int serial = ++preview_serial_;
  if (link.empty()) return;  // the card stays while the pointer is on it (PreviewWatch)
  if (!preview_shown_.empty() && preview_shown_ != link) ClosePreview();
  CefRefPtr<CefFrame> frame = browser->GetMainFrame();
  const std::string page = frame ? frame->GetURL().ToString() : std::string();
  const bool shift = ShiftHeld(checking_);
  if (incognito_ || !core::LinkPreviewMayOpen(page, shift)) return;
  // Arc's rest: about a second on the link before its card opens.
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, int serial, int browser_id,
                                               std::string page, bool shift) {
    if (self->preview_serial_ != serial) return;
    const Tab* tab = self->ShownTab();
    CefRefPtr<CefBrowser> shown = self->ShownBrowser();
    if (!tab || !tab->view || !shown || shown->GetIdentifier() != browser_id) return;
    // Where the pointer rests, as fractions of the page's view.
    double x = 0.5, y = 0.5;
#if defined(_WIN32)
    POINT cursor;
    const CefRect bounds = tab->view->GetBoundsInScreen();
    if (GetCursorPos(&cursor) && bounds.width > 0 && bounds.height > 0) {
      // Screen bounds are in DIPs; the cursor is in pixels.
      const float scale = self->window_ ? self->window_->GetDisplay()->GetDeviceScaleFactor() : 1.0f;
      x = (cursor.x / scale - bounds.x) / bounds.width;
      y = (cursor.y / scale - bounds.y) / bounds.height;
    }
#endif
    self->EvaluateInPage(shown, core::LinkPreviewHoverScript(x, y, page),
                         [self, serial, page, shift, browser_id](CefRefPtr<CefValue> value) {
      if (self->preview_serial_ != serial || !value || value->GetType() != VTYPE_DICTIONARY) return;
      CefRefPtr<CefDictionaryValue> hit = value->GetDictionary();
      const std::string href = hit->GetString("href").ToString();
      const std::string kind = core::LinkPreviewKind(href, page, shift, hit->GetBool("arc"));
      CHECK_TRACE_OF(self, "preview: rest on " << href.substr(0, 80) << ", card '" << kind << "'");
      if (kind.empty()) return;
      auto fraction = [&](const char* key) {
        return hit->GetType(key) == VTYPE_INT ? hit->GetInt(key) : hit->GetDouble(key);
      };
      self->preview_rect_[0] = fraction("x");
      self->preview_rect_[1] = fraction("y");
      self->preview_rect_[2] = fraction("width");
      self->preview_rect_[3] = fraction("height");
      if (kind == "link") {
        self->ShowPreview("link", href, std::string());
        return;
      }
      self->ShowPreview("loading", href, std::string());
      self->FetchPreview(href, page, serial);
    });
  }, CefRefPtr<BrowserWindow>(this), serial, browser->GetIdentifier(), page, shift), 1000);
}

void BrowserWindow::FetchPreview(const std::string& link, const std::string& page, int serial) {
  const bool https_only = core::HttpsOnly();
  CefRefPtr<BrowserWindow> self(this);
  auto answered = [self, link, serial](const std::string& title, const std::string& line) {
    if (self->preview_shown_ != link) return;
    std::string text;
    if (CefRefPtr<CefValue> said = CefParseJSON(line, JSON_PARSER_RFC); said && said->GetType() == VTYPE_DICTIONARY) {
      CefRefPtr<CefDictionaryValue> answer = said->GetDictionary()->Copy(false);
      if (answer->GetString("status").ToString() == "complete") text = answer->GetString("text").ToString();
    }
    const std::string card = text.empty() ? std::string() : core::LinkPreviewCard(link, title, text);
    const bool ok = card.find("\"state\":\"ok\"") != std::string::npos;
    self->ShowPreview(ok ? "ok" : "none", link, card);
    CHECK_TRACE_OF(self, "preview: answered (" << (ok ? "ok" : "none") << ") for " << link.substr(0, 80));
  };
  FetchPreviewPage(
      link, [https_only](const std::string& raw, const std::string& base) {
        return core::LinkPreviewTarget(raw, base, https_only);
      },
      5, 1048576, [self, link, page, serial, answered](const std::string& url, const std::string& html) {
        if (self->preview_shown_ != link) return;
        if (url.empty()) {
          CHECK_TRACE_OF(self, "preview: the page couldn't be read");
          answered(std::string(), std::string());
          return;
        }
        const std::string request = core::LinkPreviewRequest(url, html, page, DisplayLanguage(), false);
        CefRefPtr<CefValue> read = CefParseJSON(request, JSON_PARSER_RFC);
        if (!read || read->GetType() != VTYPE_DICTIONARY ||
            read->GetDictionary()->GetString("state").ToString() != "ok") {
          answered(std::string(), std::string());
          return;
        }
        const std::string title = read->GetDictionary()->GetString("title").ToString();
        if (self->checking_ && FakeModel()) {
          // As argo-model.exe --ask says it.
          CefRefPtr<CefDictionaryValue> line = CefDictionaryValue::Create();
          line->SetBool("ok", true);
          line->SetString("status", "complete");
          line->SetString("text", core::LinkPreviewFake(html));
          CefRefPtr<CefValue> said = CefValue::Create();
          said->SetDictionary(line);
          answered(title, CefWriteJSON(said, JSON_WRITER_DEFAULT).ToString());
          return;
        }
        if (!core::ModelReady(ModelBridge::State())) {
          answered(title, std::string());
          return;
        }
        ModelBridge::Ask(request, [answered, title](const std::string& line) { answered(title, line); });
      });
}

void BrowserWindow::ShowPreview(const std::string& state, const std::string& link, const std::string& card) {
  const Tab* tab = ShownTab();
  if (!window_ || !tab || !tab->view) return;
  const std::string html = core::LinkPreviewPage(state, link, card);
  if (html.empty()) return;
  const std::string url = "data:text/html;charset=utf-8," + CefURIEncode(html, false).ToString();
  // Under the link, 6 pixels down and 7 to the left of its start, as Arc hangs it; kept inside the page.
  const CefRect page = tab->view->GetBounds();
  const int width = 302;
  const int height = CardHeight(state, card);
  int x = static_cast<int>(preview_rect_[0] * page.width) - 7;
  int y = static_cast<int>((preview_rect_[1] + preview_rect_[3]) * page.height) + 6;
  if (y + height > page.height) y = static_cast<int>(preview_rect_[1] * page.height) - height - 6;
  x = (std::max)(0, (std::min)(x, page.width - width));
  y = (std::max)(0, y);
  CefPoint origin(x, y);
  tab->view->ConvertPointToWindow(origin);
  if (!preview_view_ || preview_shown_ != link) {
    ClosePreview();
    CefBrowserSettings settings;
    settings.background_color = CefColorSetARGB(255, 255, 255, 255);
    CefRefPtr<CardPage> client(new CardPage());
    preview_view_ = CefBrowserView::CreateBrowserView(client, url, settings, nullptr, nullptr, client);
    preview_overlay_ = window_->AddOverlayView(preview_view_, CEF_DOCKING_MODE_CUSTOM, false);
    preview_shown_ = link;
    PreviewWatch(preview_serial_);
  } else if (CefRefPtr<CefBrowser> browser = preview_view_->GetBrowser()) {
    browser->GetMainFrame()->LoadURL(url);
  }
  preview_overlay_->SetBounds(CefRect(origin.x, origin.y, width, height));
  preview_overlay_->SetVisible(true);
  CHECK_TRACE("preview: " << state << " card for " << link.substr(0, 80));
}

void BrowserWindow::PreviewWatch(int serial) {
  // While the card shows: it goes once the pointer is neither on its link nor on the card.
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, int serial) {
    if (self->preview_shown_.empty() || !self->preview_overlay_) return;
    bool on_card = false;
#if defined(_WIN32)
    POINT cursor;
    if (GetCursorPos(&cursor) && self->window_) {
      const float scale = self->window_->GetDisplay()->GetDeviceScaleFactor();
      CefRect card = self->preview_overlay_->GetBounds();
      CefPoint corner(card.x, card.y);
      self->window_->ConvertPointToScreen(corner);
      const double cx = cursor.x / scale, cy = cursor.y / scale;
      on_card = cx >= corner.x && cx < corner.x + card.width && cy >= corner.y && cy < corner.y + card.height;
    }
#endif
    if (!on_card && self->preview_link_ != self->preview_shown_ && !self->checking_) {
      self->ClosePreview();
      return;
    }
    self->PreviewWatch(serial);
  }, CefRefPtr<BrowserWindow>(this), serial), 400);
}

void BrowserWindow::ClosePreview() {
  if (preview_overlay_) preview_overlay_->Destroy();
  preview_overlay_ = nullptr;
  if (preview_view_) {
    if (CefRefPtr<CefBrowser> browser = preview_view_->GetBrowser()) browser->GetHost()->CloseBrowser(true);
  }
  preview_view_ = nullptr;
  preview_shown_.clear();
}

bool BrowserWindow::InstantLinksAvailable() {
  if (!core::ArgoCoreLoaded()) return false;
  CefRefPtr<CefValue> read = CefParseJSON(core::InstantLinksRequest("x"), JSON_PARSER_RFC);
  if (!read || read->GetType() != VTYPE_DICTIONARY || read->GetDictionary()->GetString("state").ToString() != "ok") {
    return false;
  }
  return (checking_ && FakeModel()) || core::ModelReady(ModelBridge::State());
}

void BrowserWindow::InstantLinks(const std::string& phrase) {
  const std::string request = core::InstantLinksRequest(phrase);
  CefRefPtr<CefValue> read = CefParseJSON(request, JSON_PARSER_RFC);
  if (!read || read->GetType() != VTYPE_DICTIONARY || read->GetDictionary()->GetString("state").ToString() != "ok") {
    return;
  }
  ++instant_running_;
  instant_failed_ = false;
  RebuildTabRows();
  Relayout();
  CHECK_TRACE("instant links: planning");
  CefRefPtr<BrowserWindow> self(this);
  const std::string space = space_;
  const int shown_at_start = shown_;
  // The run ends: the row goes, or says it failed for a few seconds.
  auto end = [self](bool failed) {
    self->instant_running_ = (std::max)(0, self->instant_running_ - 1);
    if (failed) {
      self->instant_failed_ = true;
      CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self) {
        self->instant_failed_ = false;
        if (self->tab_list_) {
          self->RebuildTabRows();
          self->Relayout();
        }
      }, self), 5000);
    }
    if (self->tab_list_) {
      self->RebuildTabRows();
      self->Relayout();
    }
  };
  auto planned = [self, phrase, space, shown_at_start, end](const std::string& line) {
    std::string text;
    if (CefRefPtr<CefValue> said = CefParseJSON(line, JSON_PARSER_RFC); said && said->GetType() == VTYPE_DICTIONARY) {
      CefRefPtr<CefDictionaryValue> answer = said->GetDictionary()->Copy(false);
      if (answer->GetString("status").ToString() == "complete") text = answer->GetString("text").ToString();
    }
    // Without the model's answer the phrase is searched as typed, as the Mac falls back.
    CefRefPtr<CefValue> plan_value = CefParseJSON(core::InstantLinksPlan(text, phrase), JSON_PARSER_RFC);
    CefRefPtr<CefDictionaryValue> plan = plan_value && plan_value->GetType() == VTYPE_DICTIONARY
                                             ? plan_value->GetDictionary()->Copy(false)
                                             : nullptr;
    if (!plan || plan->GetString("state").ToString() != "ok" || !self->tab_list_) {
      CHECK_TRACE_OF(self, "instant links: no plan");
      end(true);
      return;
    }
    const std::string format = plan->GetString("format").ToString();
    const std::string title = plan->GetString("title").ToString();
    CefRefPtr<CefListValue> searches = plan->GetList("searches");
    const size_t count = searches ? searches->GetSize() : 0;
    CHECK_TRACE_OF(self, "instant links: " << format << " of " << count << " searches"
                                            << (plan->GetBool("fellBack") ? ", the phrase as typed" : ""));
    if (count == 0) {
      end(true);
      return;
    }
    // Each search's pages, kept in the plan's order.
    auto found = std::make_shared<std::vector<std::vector<std::string>>>(count);
    auto left = std::make_shared<size_t>(count);
    auto finish = [self, found, format, title, space, shown_at_start, end]() {
      std::vector<std::string> urls;
      std::set<std::string> seen;
      for (const auto& pages : *found) {
        for (const std::string& url : pages) {
          if (seen.insert(url).second) urls.push_back(url);
        }
      }
      // The space was left meanwhile: its results would land in another.
      if (urls.empty() || self->space_ != space || !self->tab_list_) {
        CHECK_TRACE_OF(self, "instant links: opened nothing");
        end(true);
        return;
      }
      end(false);
      self->OpenInstantLinks(urls, format, title, self->shown_ == shown_at_start);
    };
    const char* test_page = self->checking_ ? std::getenv("ARGO_INSTANT_LINKS_SEARCH") : nullptr;
    for (size_t i = 0; i < count; ++i) {
      CefRefPtr<CefDictionaryValue> search = searches->GetDictionary(i);
      const std::string query = search->GetString("query").ToString();
      const int wanted = (std::max)(1, search->GetInt("count"));
      // Arc reads Google's results only; another engine, or an incognito window, opens its own results page.
      const std::string engine_page = core::NavigationForTyped(query);
      std::string page;
      if (test_page && std::string(test_page).find("{searchTerms}") != std::string::npos) {
        page = test_page;
        CefString encoded = CefURIEncode(query, true);
        page.replace(page.find("{searchTerms}"), 13, encoded.ToString());
      } else if (!self->incognito_ && engine_page.rfind("https://www.google.com/", 0) == 0) {
        page = core::InstantLinksPage(query);
      }
      if (page.empty()) {
        (*found)[i] = {engine_page};
        if (--*left == 0) finish();
        continue;
      }
      const std::string fallback = page;
      SearchPage::Read(self->content_, page, core::InstantLinksScript(wanted), self->SpaceContext(), 10000,
                       [self, found, left, finish, i, wanted, fallback](const std::string& answer) {
                         CefRefPtr<CefValue> results =
                             CefParseJSON(core::InstantLinksResults(answer, wanted), JSON_PARSER_RFC);
                         std::vector<std::string> pages;
                         if (results && results->GetType() == VTYPE_DICTIONARY) {
                           CefRefPtr<CefListValue> links = results->GetDictionary()->GetList("links");
                           for (size_t j = 0; links && j < links->GetSize(); ++j) {
                             pages.push_back(links->GetString(j).ToString());
                           }
                         }
                         CHECK_TRACE_OF(self, "instant links: a search read " << pages.size() << " links");
                         // A page that couldn't be read (a captcha, nothing in time) opens as it is.
                         (*found)[i] = pages.empty() ? std::vector<std::string>{fallback} : pages;
                         if (--*left == 0) finish();
                       });
    }
  };
  if (checking_ && FakeModel()) {
    planned(std::string());
    return;
  }
  ModelBridge::Ask(request, planned);
}

void BrowserWindow::OpenInstantLinks(const std::vector<std::string>& urls, const std::string& format,
                                     const std::string& title, bool show) {
  std::vector<int> ids;
  for (const std::string& url : urls) {
    CefBrowserSettings settings;
    CefRefPtr<CefBrowserView> view =
        CefBrowserView::CreateBrowserView(this, FirstLoad(url), settings, nullptr, SpaceContext(), this);
    const int id = AddTab(view);
    FindTab(id)->url = url;
    ids.push_back(id);
  }
  if (ids.empty()) return;
  int first = ids.front();
  if (format == "split" && ids.size() > 1 && !own_space_) {
    // One split of the results, as many panes as a split takes.
    SplitView split;
    split.id = next_split_++;
    split.saved_id = NewItemId();
    split.row = CefPanel::CreatePanel(nullptr);
    split.label = MakeButton("Split View", "Show split view", false);
    split.label->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_LEFT);
    TurnHighlightOff(split.label);
    split.row->AddChildView(split.label);
    split.focus = first;
    const size_t panes = (std::min)(ids.size(), static_cast<size_t>((std::max)(2, core::SplitPaneLimit())));
    for (size_t i = 0; i < panes; ++i) FindTab(ids[i])->split = split.id;
    splits_.push_back(std::move(split));
  } else if (format == "folder" && !own_space_ && core::ArgoCoreLoaded()) {
    // A pinned folder named for the results, as the Mac makes it.
    const std::string folder = AddFolder(std::string(), title.empty() ? std::string("Untitled") : title, "pinned",
                                         std::string());
    SetFolderOpen(*FindFolder(folder), true);
    for (int id : ids) MoveToSection(id, "pinned", folder);
  }
  RebuildTabRows();
  Relayout();
  if (show) ShowTab(first);
  SaveTabs();
  CHECK_TRACE("instant links: opened " << ids.size() << " tabs as " << format);
}

BrowserWindow::TodayGroup* BrowserWindow::FindGroup(int id) {
  if (!id) return nullptr;
  for (TodayGroup& group : groups_) {
    if (group.id == id) return &group;
  }
  return nullptr;
}

int BrowserWindow::AddTodayGroup(const std::string& saved_id, const std::string& name) {
  TodayGroup group;
  group.id = next_group_++;
  group.saved_id = saved_id.empty() ? NewItemId() : saved_id;
  group.name = name;
  group.row = CefPanel::CreatePanel(nullptr);
  group.label = MakeButton(name, "Open or close the group", false);
  group.label->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_LEFT);
  TurnHighlightOff(group.label);
  group.row->AddChildView(group.label);
  const int id = group.id;
  groups_.push_back(std::move(group));
  return id;
}

void BrowserWindow::RefreshGroupRow(const TodayGroup& group) {
  // Its arrow, then the name, as a folder shows.
  group.label->SetImage(CEF_BUTTON_STATE_NORMAL,
                        RowIcon(group.open ? core::RowGlyph::kOpen : core::RowGlyph::kClosed, Secondary()));
  group.label->SetText(group.name.empty() ? std::string("Untitled") : group.name);
  group.label->SetEnabledTextColors(Secondary());
  PaintPlainRow(group.row);
}

std::vector<std::string> BrowserWindow::LooseTodayKeys() const {
  std::vector<std::string> keys;
  for (const Tab& tab : tabs_) {
    if (tab.section == "today" && !tab.group && !tab.split) keys.push_back("t" + std::to_string(tab.id));
  }
  return keys;
}

bool BrowserWindow::TidyTabsOffered() {
  if (own_space_ || !core::ArgoCoreLoaded()) return false;
  if (!(checking_ && FakeModel()) && !core::ModelReady(ModelBridge::State())) return false;
  if (tidying_) return true;
  const int today = static_cast<int>(
      std::count_if(tabs_.begin(), tabs_.end(), [](const Tab& tab) { return tab.section == "today"; }));
  const auto tidied = tidied_.find(space_);
  return core::TidyTabsOffers(today, LooseTodayKeys(),
                              tidied == tidied_.end() ? std::nullopt : std::make_optional(tidied->second));
}

void BrowserWindow::TidyTabs() {
  if (tidying_ || own_space_ || !core::ArgoCoreLoaded()) return;
  const bool fake = checking_ && FakeModel();
  if (!fake && !core::ModelReady(ModelBridge::State())) {
    CHECK_TRACE("tidy tabs: the model isn't ready");
    return;
  }
  // Today's loose tabs with pages, and Today's groups, each by a key of this window's.
  std::vector<std::string> lines;
  for (const Tab& tab : tabs_) {
    if (tab.section != "today" || tab.group || tab.split || tab.url.empty() || core::IsBuiltInPage(tab.url)) continue;
    std::string title = tab.name.empty() ? core::Trim(tab.title) : tab.name;
    std::replace(title.begin(), title.end(), '\t', ' ');
    std::replace(title.begin(), title.end(), '\n', ' ');
    lines.push_back("t" + std::to_string(tab.id) + "\t" + (title.empty() ? tab.url : title) + "\t" + tab.url);
  }
  std::vector<std::string> groups;
  for (const TodayGroup& group : groups_) {
    std::string name = group.name;
    std::replace(name.begin(), name.end(), '\n', ' ');
    groups.push_back("g" + std::to_string(group.id) + "\t" + name);
  }
  const auto seen = tidied_.find(space_);
  const std::string request = core::TidyTabsRequest(
      lines, groups, seen == tidied_.end() ? std::nullopt : std::make_optional(seen->second));
  CefRefPtr<CefValue> read = CefParseJSON(request, JSON_PARSER_RFC);
  if (!read || read->GetType() != VTYPE_DICTIONARY) return;
  CefRefPtr<CefDictionaryValue> object = read->GetDictionary()->Copy(false);
  const std::string state = object->GetString("state").ToString();
  if (state != "ok") {
    CHECK_TRACE("tidy tabs: not asked (" << state << ")");
    return;
  }
  tidied_[space_] = LooseTodayKeys();
  tidying_ = true;
  RebuildTabRows();
  Relayout();
  CHECK_TRACE("tidy tabs: asking about " << lines.size() << " tabs");
  CefRefPtr<BrowserWindow> self(this);
  const std::string space = space_;
  auto answered = [self, request, space](const std::string& line) {
    self->tidying_ = false;
    std::string status;
    std::string text;
    if (CefRefPtr<CefValue> said = CefParseJSON(line, JSON_PARSER_RFC); said && said->GetType() == VTYPE_DICTIONARY) {
      CefRefPtr<CefDictionaryValue> answer = said->GetDictionary()->Copy(false);
      status = answer->GetString("status").ToString();
      text = answer->GetString("text").ToString();
    }
    if (status != "complete" || self->space_ != space || !self->tab_list_) {
      CHECK_TRACE_OF(self, "tidy tabs: nothing tidied (" << (status.empty() ? "no answer" : status) << ")");
      self->RebuildTabRows();
      self->Relayout();
      return;
    }
    self->ApplyTidyPlan(core::TidyTabsPlan(request, text));
  };
  if (fake) {
    // The check's stand-in for the model: each tab in a group named by its title's first word.
    CefRefPtr<CefListValue> assignments = CefListValue::Create();
    CefRefPtr<CefListValue> keys = object->GetList("keys");
    for (size_t i = 0; keys && i < keys->GetSize(); ++i) {
      const std::string key = keys->GetString(i).ToString();
      const Tab* tab = key.size() > 1 ? FindTab(std::atoi(key.c_str() + 1)) : nullptr;
      const std::string title = tab ? core::Trim(tab->title) : std::string();
      CefRefPtr<CefDictionaryValue> one = CefDictionaryValue::Create();
      one->SetInt("tab", static_cast<int>(i));
      one->SetString("group", title.substr(0, title.find_first_of(" |-:")));
      assignments->SetDictionary(assignments->GetSize(), one);
    }
    CefRefPtr<CefDictionaryValue> output = CefDictionaryValue::Create();
    output->SetList("assignments", assignments);
    CefRefPtr<CefValue> text = CefValue::Create();
    text->SetDictionary(output);
    CefRefPtr<CefDictionaryValue> line = CefDictionaryValue::Create();
    line->SetBool("ok", true);
    line->SetString("status", "complete");
    line->SetString("text", CefWriteJSON(text, JSON_WRITER_DEFAULT));
    CefRefPtr<CefValue> said = CefValue::Create();
    said->SetDictionary(line);
    answered(CefWriteJSON(said, JSON_WRITER_DEFAULT).ToString());
    return;
  }
  ModelBridge::Ask(request, answered);
}

void BrowserWindow::ApplyTidyPlan(const std::string& plan) {
  CefRefPtr<CefValue> read = CefParseJSON(plan, JSON_PARSER_RFC);
  CefRefPtr<CefDictionaryValue> object =
      read && read->GetType() == VTYPE_DICTIONARY ? read->GetDictionary()->Copy(false) : nullptr;
  if (!object || object->GetString("state").ToString() != "ok") {
    CHECK_TRACE("tidy tabs: the answer made no plan");
    RebuildTabRows();
    Relayout();
    return;
  }
  // A tab still loose in Today, by its key.
  auto loose = [this](const std::string& key) -> Tab* {
    Tab* tab = key.size() > 1 && key[0] == 't' ? FindTab(std::atoi(key.c_str() + 1)) : nullptr;
    return tab && tab->section == "today" && !tab->group && !tab->split ? tab : nullptr;
  };
  int made = 0;
  int joined = 0;
  // Tabs joining a group Today has go after its last tab.
  CefRefPtr<CefListValue> joins = object->GetList("joins");
  for (size_t i = 0; joins && i < joins->GetSize(); ++i) {
    CefRefPtr<CefDictionaryValue> join = joins->GetDictionary(i);
    const std::string key = join->GetString("group").ToString();
    TodayGroup* group = key.size() > 1 ? FindGroup(std::atoi(key.c_str() + 1)) : nullptr;
    CefRefPtr<CefListValue> keys = join->GetList("tabs");
    for (size_t j = 0; group && keys && j < keys->GetSize(); ++j) {
      Tab* tab = loose(keys->GetString(j).ToString());
      if (!tab) continue;
      int last = 0;
      for (const Tab& t : tabs_) {
        if (t.group == group->id) last = t.id;
      }
      const int id = tab->id;
      tab->group = group->id;
      PlaceTabAfter(id, last);
      ++joined;
    }
  }
  // New groups go after the loose tabs, in the plan's order.
  CefRefPtr<CefListValue> made_groups = object->GetList("newGroups");
  for (size_t i = 0; made_groups && i < made_groups->GetSize(); ++i) {
    CefRefPtr<CefDictionaryValue> made_group = made_groups->GetDictionary(i);
    CefRefPtr<CefListValue> keys = made_group->GetList("tabs");
    std::vector<int> members;
    for (size_t j = 0; keys && j < keys->GetSize(); ++j) {
      if (Tab* tab = loose(keys->GetString(j).ToString())) members.push_back(tab->id);
    }
    if (members.empty()) continue;
    const int group = AddTodayGroup(std::string(), made_group->GetString("name").ToString());
    for (int id : members) {
      auto at = std::find_if(tabs_.begin(), tabs_.end(), [&](const Tab& t) { return t.id == id; });
      Tab tab = *at;
      tab.group = group;
      tabs_.erase(at);
      tabs_.push_back(tab);
    }
    ++made;
    CHECK_TRACE("tidy tabs: group " << groups_.back().name << " with " << members.size() << " tabs");
  }
  tidied_[space_] = LooseTodayKeys();
  RebuildTabRows();
  Relayout();
  SaveTabs();
  CHECK_TRACE("tidy tabs: " << made << " new groups, " << joined << " tabs joined");
}

BrowserWindow::Folder* BrowserWindow::FindFolder(const std::string& id) {
  if (id.empty()) return nullptr;
  for (Folder& folder : folders_) {
    if (folder.id == id) return &folder;
  }
  return nullptr;
}

std::string BrowserWindow::AddFolder(const std::string& id, const std::string& name, const std::string& section,
                                     const std::string& parent) {
  Folder folder;
  folder.id = id.empty() ? NewItemId() : id;
  folder.name = name;
  folder.section = section;
  folder.parent = FindFolder(parent) ? parent : std::string();
  folder.row = CefPanel::CreatePanel(nullptr);
  folder.label = MakeButton(name, "Open or close folder", false);
  folder.label->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_LEFT);
  TurnHighlightOff(folder.label);
  folder.row->AddChildView(folder.label);
  folder.more = MakeButton("\xE2\x8B\xAF", "Live folder", false);  // ⋯
  TurnHighlightOff(folder.more);
  folder.more->SetVisible(false);
  folder.row->AddChildView(folder.more);
  folders_.push_back(folder);
  PlaceEntry("f" + folder.id, section, folder.parent);
  return folder.id;
}

void BrowserWindow::SetFolderOpen(Folder& folder, bool open) {
  folder.open = open;
  if (open) {
    expanded_.insert(folder.id);
  } else {
    expanded_.erase(folder.id);
  }
  if (core::SaveExpandedFolders(expanded_)) CHECK_TRACE("folder " << folder.name << (open ? " open" : " closed"));
}

void BrowserWindow::SetAllFoldersOpen(bool open) {
  int changed = 0;
  for (Folder& folder : folders_) {
    if (folder.section == "favorite" || folder.open == open) continue;
    folder.open = open;
    if (open) {
      expanded_.insert(folder.id);
    } else {
      expanded_.erase(folder.id);
    }
    ++changed;
  }
  if (changed && !core::SaveExpandedFolders(expanded_)) LOG(WARNING) << "folders: windows.json not saved";
  CHECK_TRACE("folders " << (open ? "expanded" : "collapsed") << ": " << changed);
  if (!changed) return;
  RebuildTabRows();
  Relayout();
}

void BrowserWindow::RefreshFolderRow(const Folder& folder) {
  // Its arrow, its icon where it has one, then the name.
  folder.label->SetImage(CEF_BUTTON_STATE_NORMAL,
                         RowIcon(folder.open ? core::RowGlyph::kOpen : core::RowGlyph::kClosed, Secondary()));
  const auto icon = KeptFolderIcons().find(folder.id);
  folder.label->SetText((icon == KeptFolderIcons().end() ? std::string() : icon->second.emoji + "  ") +
                        (folder.name.empty() ? std::string("Untitled") : folder.name) +
                        (folder.warning.empty() ? "" : "  \xE2\x9A\xA0"));  // ⚠
  folder.label->SetTooltipText(folder.warning);
  if (folder.more) {
    folder.more->SetVisible(folder.live);
    folder.more->SetEnabledTextColors(Secondary());
  }
  folder.label->SetEnabledTextColors(Secondary());
  PaintPlainRow(folder.row);
}

void BrowserWindow::NewFolder() {
  if (!core::ArgoCoreLoaded() || own_space_) return;
  const std::string id = AddFolder(std::string(), "Untitled", "pinned", std::string());
  SetFolderOpen(*FindFolder(id), true);
  RebuildTabRows();
  Relayout();
  SaveTabs();
  CHECK_TRACE("new folder");
  OpenFolderEditor(id);
}

void BrowserWindow::OpenFolderEditor(const std::string& id) {
  const Folder* folder = FindFolder(id);
  if (!space_panel_ || !folder) return;
  editing_folder_ = id;
  space_panel_mode_ = SpacePanel::kFolder;
  space_heading_->SetText("Rename folder");
  space_name_->SetText(folder->name);
  space_name_->SetVisible(true);
  space_icon_->SetVisible(false);
  space_swatches_->SetVisible(false);
  space_profile_->SetVisible(false);
  space_profile_name_->SetVisible(false);
  space_symbols_->SetVisible(false);
  space_picture_->SetVisible(false);
  space_note_->SetVisible(false);
  space_note_more_->SetVisible(false);
  space_confirm_->SetText("Save");
  space_cancel_->SetVisible(true);
  PeekSidebar();
  space_panel_->SetVisible(true);
  Relayout();
  space_name_->RequestFocus();
  space_name_->SelectAll(false);
  CHECK_TRACE("folder editor open");
}

void BrowserWindow::OpenTabEditor(int id) {
  const Tab* tab = FindTab(id);
  if (!space_panel_ || !tab) return;
  editing_tab_ = id;
  space_panel_mode_ = SpacePanel::kTab;
  space_heading_->SetText("Rename tab");
  // What the row shows now, to change: its name, else the page's title.
  space_name_->SetText(tab->name.empty() ? core::Trim(tab->title) : tab->name);
  space_name_->SetVisible(true);
  space_icon_->SetVisible(false);
  space_swatches_->SetVisible(false);
  space_profile_->SetVisible(false);
  space_profile_name_->SetVisible(false);
  space_symbols_->SetVisible(false);
  space_picture_->SetVisible(false);
  space_note_->SetVisible(false);
  space_note_more_->SetVisible(false);
  space_confirm_->SetText("Save");
  space_cancel_->SetVisible(true);
  PeekSidebar();
  space_panel_->SetVisible(true);
  Relayout();
  space_name_->RequestFocus();
  space_name_->SelectAll(false);
  CHECK_TRACE("tab editor open");
}

void BrowserWindow::OpenPinnedPageEditor(int id) {
  SaveTabs();  // its item in sidebar.json, as it is now
  const Tab* tab = FindTab(id);
  const std::optional<core::PinnedHomePage> home = tab && !own_space_ ? core::PinnedHome(tab->saved_id) : std::nullopt;
  if (!space_panel_ || !home) return;
  editing_tab_ = id;
  space_panel_mode_ = SpacePanel::kPinnedPage;
  space_heading_->SetText("Edit pinned URL");
  space_name_->SetText(home->url);
  space_name_->SetVisible(true);
  space_icon_->SetVisible(false);
  space_swatches_->SetVisible(false);
  space_profile_->SetVisible(false);
  space_profile_name_->SetVisible(false);
  space_symbols_->SetVisible(false);
  space_picture_->SetVisible(false);
  space_note_->SetText("What opens first when you click this tab.");
  space_note_->SetVisible(true);
  space_note_more_->SetVisible(false);
  space_confirm_->SetText("Save");
  space_cancel_->SetVisible(true);
  PeekSidebar();
  space_panel_->SetVisible(true);
  Relayout();
  space_name_->RequestFocus();
  space_name_->SelectAll(false);
  CHECK_TRACE("pinned page editor open: " << home->url.substr(0, 80));
}

void BrowserWindow::SavePinnedPage() {
  Tab* tab = FindTab(editing_tab_);
  const std::optional<core::PinnedHomePage> before = tab ? core::PinnedHome(tab->saved_id) : std::nullopt;
  const std::string typed = space_name_ ? space_name_->GetText().ToString() : std::string();
  if (before && !core::SetPinnedHome(tab->saved_id, &typed)) {
    // Words or a script can't be the pinned page: the panel stays for another try.
    space_note_->SetText("Type a web address, such as example.com.");
    CHECK_TRACE("pinned page not an address");
    return;
  }
  const std::optional<core::PinnedHomePage> home = before ? core::PinnedHome(tab->saved_id) : std::nullopt;
  if (home) {
    // A tab on its old page goes to the new one; one that went elsewhere stays there.
    if (tab->url == before->url && home->url != before->url) {
      tab->title.clear();
      ResetToHome(*tab, *home);
    }
    RefreshToolbar();
    SaveTabs();
    CHECK_TRACE("pinned page now " << home->url.substr(0, 80));
  }
  editing_tab_ = 0;
  CloseSpacePanel();
}

void BrowserWindow::ReplacePinnedPage(int id) {
  SaveTabs();  // the page it is on is the one sidebar.json has
  const Tab* tab = FindTab(id);
  if (!tab || own_space_ || !core::SetPinnedHome(tab->saved_id, nullptr)) return;
  CHECK_TRACE("pinned page now " << tab->url.substr(0, 80));
}

void BrowserWindow::OpenTabIconEditor(int id) {
  if (!space_panel_ || !FindTab(id) || !core::ArgoCoreLoaded()) return;
  editing_tab_ = id;
  space_panel_mode_ = SpacePanel::kTabIcon;
  space_heading_->SetText("Change icon");
  SetIconText(std::string());
  space_icon_->SetVisible(true);
  space_name_->SetVisible(false);
  space_swatches_->SetVisible(false);
  space_profile_->SetVisible(false);
  space_profile_name_->SetVisible(false);
  chosen_symbol_.clear();
  chosen_picture_.clear();
  RefreshSymbols();
  space_symbols_->SetVisible(!symbol_buttons_.empty());
  space_picture_->SetText("Choose picture\xE2\x80\xA6");
  space_picture_->SetVisible(true);
  space_note_->SetText("Leave it empty for the site\xE2\x80\x99s icon.");
  space_note_->SetVisible(true);
  space_note_more_->SetVisible(false);
  space_confirm_->SetText("Save");
  space_cancel_->SetVisible(true);
  PeekSidebar();
  space_panel_->SetVisible(true);
  Relayout();
  space_icon_->RequestFocus();
  CHECK_TRACE("tab icon editor open");
}

void BrowserWindow::SaveTabIcon() {
  Tab* tab = FindTab(editing_tab_);
  if (!tab || !space_icon_) {
    CloseSpacePanel();
    return;
  }
  // What the box has, typed or picked, else the picture.
  const std::string emoji = space_icon_->GetText().ToString();
  std::string picture;
  if (!chosen_picture_.empty()) {
    if (CefRefPtr<CefBinaryValue> bytes = CefBase64Decode(chosen_picture_); bytes && bytes->GetSize()) {
      picture.resize(bytes->GetSize());
      bytes->GetData(picture.data(), picture.size(), 0);
    }
  }
  const core::TabIconPick pick = core::PickTabIcon(emoji, !picture.empty());
  if (!pick.key.empty() && !MakeTabIcon(pick.key, pick.emoji, picture, !own_space_)) {
    space_note_->SetText("Argo can\xE2\x80\x99t use that picture.");
    CHECK_TRACE("tab icon not drawn");
    return;
  }
  SetTabIcon(*tab, pick.key);
  editing_tab_ = 0;
  CloseSpacePanel();
}

void BrowserWindow::SetTabIcon(Tab& tab, const std::string& key) {
  const std::string before = tab.own_icon;
  tab.own_icon = key;
  RefreshTabRow(tab);
  SaveTabs();
  if (!before.empty() && before != key) RemoveTabIcon(before);
  CHECK_TRACE("tab icon: " << (key.empty() ? std::string("the site's") : DescribeTabIcon(key)));
}

namespace {

// The profile's intl.accept_languages, as Chromium keeps it ("en-US,en").
std::string AcceptLanguages(CefRefPtr<CefRequestContext> context) {
  if (!context) return std::string();
  CefRefPtr<CefValue> value = context->GetPreference("intl.accept_languages");
  return value && value->GetType() == VTYPE_STRING ? value->GetString().ToString() : std::string();
}

}  // namespace

void BrowserWindow::OpenLanguages() {
  if (!space_panel_ || !core::ArgoCoreLoaded()) return;
  CefRefPtr<CefRequestContext> context = SpaceContext();
  if (!context) context = CefRequestContext::GetGlobalContext();
  const std::string codes = AcceptLanguages(context);
  space_panel_mode_ = SpacePanel::kLanguages;
  space_heading_->SetText("Website languages");
  space_name_->SetText(codes);
  space_name_->SetVisible(true);
  space_icon_->SetVisible(false);
  space_swatches_->SetVisible(false);
  space_profile_->SetVisible(false);
  space_profile_name_->SetVisible(false);
  space_symbols_->SetVisible(false);
  space_picture_->SetVisible(false);
  space_note_->SetText("Codes, most wanted first: " + core::LanguagesSummary(codes));
  space_note_more_->SetText("Pages in this space\xE2\x80\x99s profile ask for these.");
  space_note_->SetVisible(true);
  space_note_more_->SetVisible(true);
  space_confirm_->SetText("Save");
  space_cancel_->SetVisible(true);
  PeekSidebar();
  space_panel_->SetVisible(true);
  Relayout();
  space_name_->RequestFocus();
  space_name_->SelectAll(false);
  CHECK_TRACE("languages open: " << codes);
}

void BrowserWindow::SaveLanguages() {
  const std::string codes = core::CleanLanguages(space_name_ ? space_name_->GetText().ToString() : std::string());
  CefRefPtr<CefRequestContext> context = SpaceContext();
  if (!context) context = CefRequestContext::GetGlobalContext();
  CloseSpacePanel();
  if (codes.empty() || !context) {
    CHECK_TRACE("languages: nothing to keep");
    ShowNotice("Type a language code, such as en or fr-CA");
    return;
  }
  CefRefPtr<CefValue> value = CefValue::Create();
  value->SetString(codes);
  CefString error;
  const bool set = context->SetPreference("intl.accept_languages", value, error);
  const std::string summary = core::LanguagesSummary(codes);
  CHECK_TRACE("languages: " << (set ? "set " : "not set ") << AcceptLanguages(context) << " (" << summary << ")"
                            << (set ? std::string() : ", " + error.ToString()));
  ShowNotice(set ? "Websites now get " + summary : std::string("Couldn\xE2\x80\x99t change the languages"));
}

void BrowserWindow::SetMuted(Tab& tab, bool muted) {
  tab.muted = muted;
  if (CefRefPtr<CefBrowser> browser = tab.view ? tab.view->GetBrowser() : nullptr) {
    browser->GetHost()->SetAudioMuted(muted);
  }
  RefreshTabRow(tab);
  SaveTabs();
  CHECK_TRACE("tab " << (muted ? "muted" : "unmuted") << ", engine says "
                     << (tab.view && tab.view->GetBrowser() && tab.view->GetBrowser()->GetHost()->IsAudioMuted()
                             ? "muted" : "not muted"));
}

void BrowserWindow::PlaceEntry(const std::string& key, const std::string& section, const std::string& parent) {
  std::erase(order_, key);
  size_t at = order_.size();
  const auto holder = std::find(order_.begin(), order_.end(), "f" + parent);
  if (!parent.empty() && holder != order_.end()) {
    // The end of what the folder holds.
    at = static_cast<size_t>(holder - order_.begin()) + 1;
    while (at < order_.size() && Within(order_[at], parent)) ++at;
  } else if (section == "favorite") {
    // Favorites come before the pinned tabs.
    at = 0;
    for (size_t i = 0; i < order_.size(); ++i) {
      if (EntrySection(order_[i]) == "favorite") at = i + 1;
    }
  }
  order_.insert(order_.begin() + static_cast<std::ptrdiff_t>(at), key);
}

std::string BrowserWindow::EntryParent(const std::string& key) {
  if (key.size() < 2) return std::string();
  if (key[0] == 't') {
    const Tab* tab = FindTab(std::stoi(key.substr(1)));
    return tab ? tab->parent : std::string();
  }
  const Folder* folder = FindFolder(key.substr(1));
  return folder ? folder->parent : std::string();
}

std::string BrowserWindow::EntrySection(const std::string& key) {
  if (key.size() < 2) return std::string();
  if (key[0] == 't') {
    const Tab* tab = FindTab(std::stoi(key.substr(1)));
    return tab ? tab->section : std::string();
  }
  const Folder* folder = FindFolder(key.substr(1));
  return folder ? folder->section : std::string();
}

bool BrowserWindow::Within(const std::string& key, const std::string& folder) {
  int guard = 0;
  for (std::string up = EntryParent(key); !up.empty() && guard < 64; up = EntryParent("f" + up), ++guard) {
    if (up == folder) return true;
  }
  return false;
}

void BrowserWindow::DuplicateTab(int id) {
  const Tab* original = FindTab(id);
  if (!original) return;
  // Copied out: adding a tab moves the tabs.
  const std::string url = original->url, title = original->title, section = original->section,
                    parent = original->parent;
  const int split = original->split;
  const core::DuplicatePlace place = core::DuplicatePlaceFor(section, split != 0);
  int copy = 0;
  if (place == core::DuplicatePlace::kAfter && section == "pinned") {
    // A pinned tab's copy is pinned, right below it, and loads when it's first shown.
    copy = AddTab(nullptr, "pinned");
    Tab* made = FindTab(copy);
    made->url = url;
    made->title = title;
    made->parent = parent;
    const std::string key = "t" + std::to_string(copy);
    std::erase(order_, key);
    const auto at = std::find(order_.begin(), order_.end(), "t" + std::to_string(id));
    order_.insert(at == order_.end() ? order_.end() : at + 1, key);
  } else {
    CefBrowserSettings settings;
    copy = AddTab(CefBrowserView::CreateBrowserView(this, FirstLoad(url), settings, nullptr, SpaceContext(), this));
    Tab* made = FindTab(copy);
    made->url = url;
    made->title = title;
    if (place != core::DuplicatePlace::kTodayEnd) {
      // Right after the tab, or after the split's last pane.
      Tab moved = std::move(*made);
      tabs_.erase(tabs_.begin() + (made - tabs_.data()));
      size_t after = 0;
      for (size_t i = 0; i < tabs_.size(); ++i) {
        if (tabs_[i].id == id || (split && tabs_[i].split == split)) after = i + 1;
      }
      tabs_.insert(tabs_.begin() + static_cast<std::ptrdiff_t>(after), std::move(moved));
    }
  }
  CHECK_TRACE("duplicated the " << section << " tab " << url.substr(0, 80) << " as a "
                                << FindTab(copy)->section << " tab, in the background");
  RebuildTabRows();
  RefreshTabRow(*FindTab(copy));
  Relayout();
  SaveTabs();
}

void BrowserWindow::RevealShownTab() {
  Tab* tab = ShownTab();
  if (!tab) return;
  // The folders it sits in open, as the Mac's revealInSidebar.
  int opened = 0;
  for (std::string up = tab->parent; !up.empty();) {
    Folder* folder = FindFolder(up);
    if (!folder) break;
    if (!folder->open) {
      SetFolderOpen(*folder, true);
      ++opened;
    }
    up = folder->parent;
  }
  // A collapsed pinned section opens for a pinned tab (the Mac's revealInSidebar).
  if (tab->section == "pinned" && CollapsedPinned().count(space_)) {
    TogglePinnedCollapsed();
    tab = ShownTab();
    if (!tab) return;
  }
  // The sidebar comes out, as the Mac's toggleSidebar does for it.
  if (sidebar_ && !sidebar_shown_) ToggleSidebar();
  if (opened) RebuildTabRows();
  Relayout();
  // Focus scrolls the tab list to the row: the split's for a pane.
  CefRefPtr<CefLabelButton> row = tab->label;
  if (const SplitView* split = tab->split ? FindSplit(tab->split) : nullptr) row = split->label;
  if (row) row->RequestFocus();
  CHECK_TRACE("revealed the shown tab, " << opened << " folders opened, sidebar " << (sidebar_shown_ ? "shown" : "hidden"));
}

std::set<std::string>& BrowserWindow::CollapsedPinned() {
  static std::set<std::string> collapsed = core::LoadCollapsedPinned();
  return collapsed;
}

std::string BrowserWindow::PinnedRowOf(int id) {
  const Tab* tab = FindTab(id);
  if (!tab || tab->section != "pinned") return std::string();
  std::string root = "t" + std::to_string(id);
  for (std::string up = tab->parent; !up.empty();) {
    const Folder* folder = FindFolder(up);
    if (!folder) break;
    root = "f" + up;
    up = folder->parent;
  }
  return root;
}

void BrowserWindow::TogglePinnedCollapsed() {
  if (own_space_ || space_.empty()) return;
  std::set<std::string>& collapsed = CollapsedPinned();
  const bool collapsing = !collapsed.count(space_);
  if (collapsing) {
    collapsed.insert(space_);
    // Collapsing keeps only the open tab's row in sight, as a closed folder does (PinnedPeek.collapsing).
    pinned_peek_[space_] = PinnedRowOf(shown_);
  } else {
    collapsed.erase(space_);
  }
  if (!core::SaveCollapsedPinned(collapsed)) LOG(WARNING) << "pinned: windows.json not saved";
  int listed = 0, pinned = 0;
  for (BrowserWindow* window : OpenWindows()) {
    window->RefreshSpaceLabel();
    window->RebuildTabRows();
    window->Relayout();
  }
  for (const std::string& key : order_) {
    if (EntryParent(key).empty() && EntrySection(key) == "pinned") ++pinned;
  }
  if (tab_list_) {
    for (const std::string& key : order_) {
      if (!EntryParent(key).empty() || EntrySection(key) != "pinned") continue;
      CefRefPtr<CefPanel> row;
      if (key[0] == 't') {
        if (const Tab* t = FindTab(std::stoi(key.substr(1)))) row = t->row;
      } else if (const Folder* f = FindFolder(key.substr(1))) {
        row = f->row;
      }
      if (row && row->GetParentView()) ++listed;
    }
  }
  CHECK_TRACE("pinned tabs " << (collapsing ? "collapsed" : "expanded") << ": " << listed << " of " << pinned << " listed");
}

bool BrowserWindow::ResetToHome(Tab& tab, const core::PinnedHomePage& home) {
  // Back to its page, with the page's name (TabData.returnHome).
  if (tab.url == home.url) return false;
  tab.url = home.url;
  if (!home.title.empty()) tab.title = home.title;
  if (tab.view) {
    if (CefRefPtr<CefBrowser> browser = tab.view->GetBrowser()) browser->GetMainFrame()->LoadURL(home.url);
  }
  RefreshTabRow(tab);
  return true;
}

void BrowserWindow::CopySplitReferences() {
  const Tab* shown = ShownTab();
  if (!shown || !shown->split || own_space_) {
    CHECK_TRACE("copy split: no split shown");
    return;
  }
  std::vector<core::SplitPane> panes;
  for (int id : PanesOf(shown->split)) {
    if (const Tab* pane = FindTab(id)) panes.push_back({pane->name, pane->title, pane->url});
  }
  const auto refs = core::SplitReferences(panes);
  if (!refs) {
    CHECK_TRACE("copy split: nothing to copy of " << panes.size() << " panes");
    return;
  }
  const bool copied = CopyToClipboard(refs->second);
  CHECK_TRACE("copy split: " << refs->first << (copied ? "" : ", not copied") << ": "
                             << refs->second.substr(0, 200));
  ShowNotice(copied ? refs->first : "Couldn\xE2\x80\x99t Copy the Split");
}

void BrowserWindow::CapturePage(bool portrait) {
  CefRefPtr<CefBrowser> browser = ShownBrowser();
  if (!browser) return;
  ShowNotice(core::kCaptureInProgress);
  CefRefPtr<BrowserWindow> self(this);
  auto parsed = [](const std::string& json) {
    CefRefPtr<CefValue> value = CefParseJSON(json, JSON_PARSER_RFC);
    return value && value->GetType() == VTYPE_DICTIONARY ? value->GetDictionary()->Copy(false) : CefDictionaryValue::Create();
  };
  if (!portrait) {
    SendDevTools(browser, "Page.getLayoutMetrics", nullptr, [self, browser, parsed](CefRefPtr<CefDictionaryValue> metrics) {
      CefRefPtr<CefDictionaryValue> size = metrics ? metrics->GetDictionary("cssContentSize") : nullptr;
      if (!size && metrics) size = metrics->GetDictionary("contentSize");
      if (!size) {
        self->FinishCapture(nullptr, "full page");
        return;
      }
      // DevTools sends whole sizes as JSON integers, and GetDouble reads an integer as 0.
      auto number = [&size](const char* key) {
        return size->GetType(key) == VTYPE_INT ? static_cast<double>(size->GetInt(key)) : size->GetDouble(key);
      };
      self->SendDevTools(browser, "Page.captureScreenshot",
                         parsed(core::FullPageCaptureParams(number("width"), number("height"))),
                         [self](CefRefPtr<CefDictionaryValue> shot) { self->FinishCapture(shot, "full page"); });
    });
    return;
  }
  CefRefPtr<CefDictionaryValue> metrics = CefDictionaryValue::Create();
  metrics->SetInt("width", core::kPortraitWidth);
  metrics->SetInt("height", core::kPortraitHeight);
  metrics->SetDouble("deviceScaleFactor", core::kPortraitScale);
  metrics->SetBool("mobile", true);
  SendDevTools(browser, "Emulation.setDeviceMetricsOverride", metrics, [self, browser, parsed](CefRefPtr<CefDictionaryValue> set) {
    if (!set) {
      self->FinishCapture(nullptr, "portrait");
      return;
    }
    // A layout pass and a paint at the new width before the shot, as the Mac waits.
    CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, CefRefPtr<CefBrowser> browser,
                                                 CefRefPtr<CefDictionaryValue> params) {
      self->SendDevTools(browser, "Page.captureScreenshot", params, [self, browser](CefRefPtr<CefDictionaryValue> shot) {
        self->SendDevTools(browser, "Emulation.clearDeviceMetricsOverride", nullptr, [](CefRefPtr<CefDictionaryValue>) {});
        self->FinishCapture(shot, "portrait");
      });
    }, self, browser, parsed("{\"format\":\"png\"}")), 600);
  });
}

void BrowserWindow::CaptureArea() {
  Tab* tab = ShownTab();
  CefRefPtr<CefBrowser> browser = ShownBrowser();
  // One at a time: the page being picked from already has the cover.
  if (!tab || !tab->view || !browser || capturing_area_ == browser->GetIdentifier()) return;
  capturing_area_ = browser->GetIdentifier();
  tab->view->RequestFocus();  // Escape is the page's to hear
  CefRefPtr<BrowserWindow> self(this);
  auto refused = [self]() {
    self->capturing_area_ = 0;
    self->FinishCapture(nullptr, "area");
  };
  SendDevTools(browser, "Page.getFrameTree", CefDictionaryValue::Create(), [self, browser, refused](CefRefPtr<CefDictionaryValue> tree) {
    CefRefPtr<CefDictionaryValue> frame_tree = tree ? tree->GetDictionary("frameTree") : nullptr;
    CefRefPtr<CefDictionaryValue> frame = frame_tree ? frame_tree->GetDictionary("frame") : nullptr;
    if (!frame) return refused();
    CefRefPtr<CefDictionaryValue> world = CefDictionaryValue::Create();
    world->SetString("frameId", frame->GetString("id"));
    world->SetString("worldName", "argo-capture");
    self->SendDevTools(browser, "Page.createIsolatedWorld", world, [self, browser, refused](CefRefPtr<CefDictionaryValue> made) {
      if (!made || made->GetType("executionContextId") != VTYPE_INT) return refused();
      CefRefPtr<CefDictionaryValue> params = CefDictionaryValue::Create();
      params->SetString("expression", core::kCaptureAreaScript);
      params->SetInt("contextId", made->GetInt("executionContextId"));
      params->SetBool("returnByValue", true);
      params->SetBool("awaitPromise", true);
      CHECK_TRACE_OF(self, "capture area: picking");
      self->SendDevTools(browser, "Runtime.evaluate", params, [self, browser](CefRefPtr<CefDictionaryValue> answer) {
        self->capturing_area_ = 0;
        CefRefPtr<CefDictionaryValue> inner = answer ? answer->GetDictionary("result") : nullptr;
        CefRefPtr<CefDictionaryValue> area = inner && inner->GetType("value") == VTYPE_DICTIONARY ? inner->GetDictionary("value") : nullptr;
        if (!area) {
          // Escape, or the page went.
          CHECK_TRACE_OF(self, "capture area: called off");
          return;
        }
        const auto number = [&area](const char* key) {
          return area->GetType(key) == VTYPE_INT ? static_cast<double>(area->GetInt(key)) : area->GetDouble(key);
        };
        CefRefPtr<CefValue> shot = CefParseJSON(core::AreaCaptureParams(number("x"), number("y"), number("width"), number("height")),
                                                JSON_PARSER_RFC);
        if (!shot || shot->GetType() != VTYPE_DICTIONARY) return;
        self->SendDevTools(browser, "Page.captureScreenshot", shot->GetDictionary()->Copy(false),
                           [self](CefRefPtr<CefDictionaryValue> png) { self->FinishCapture(png, "area"); });
      });
    });
  });
}

void BrowserWindow::FinishCapture(CefRefPtr<CefDictionaryValue> shot, const std::string& kind) {
  CefRefPtr<CefBinaryValue> png = shot && shot->HasKey("data") ? CefBase64Decode(shot->GetString("data")) : nullptr;
  std::vector<unsigned char> bytes;
  int width = 0, height = 0;
  std::vector<std::uint8_t> dib;
  if (png && png->GetSize() > 0) {
    bytes.resize(png->GetSize());
    png->GetData(bytes.data(), bytes.size(), 0);
    CefRefPtr<CefImage> image = CefImage::CreateImage();
    if (image->AddPNG(1.0f, bytes.data(), bytes.size())) {
      if (CefRefPtr<CefBinaryValue> pixels =
              image->GetAsBitmap(1.0f, CEF_COLOR_TYPE_BGRA_8888, CEF_ALPHA_TYPE_POSTMULTIPLIED, width, height)) {
        std::vector<std::uint8_t> bgra(pixels->GetSize());
        pixels->GetData(bgra.data(), bgra.size(), 0);
        dib = core::DibFromBgra(width, height, bgra);
      }
    }
  }
  const bool copied = !dib.empty() && CopyImageToClipboard(bytes, dib);
  CHECK_TRACE("capture " << kind << " " << width << "x" << height << (copied ? ", copied" : ", failed"));
  ShowNotice(copied ? core::kCaptureCopied : core::kCaptureFailed);
}

bool BrowserWindow::CanPin(const Tab& tab) {
  if (own_space_ || tab.url.empty() || core::IsBuiltInPage(tab.url)) return false;
  // A live folder's tabs are its service's.
  const Folder* folder = FindFolder(tab.parent);
  return !(folder && folder->live);
}

void BrowserWindow::ResetPinnedTab(int id) {
  Tab* tab = FindTab(id);
  if (!tab || tab->section == "today" || own_space_) {
    CHECK_TRACE("reset pinned tab: not a pinned tab");
    return;
  }
  SaveTabs();  // its item in sidebar.json, as it is now
  tab = FindTab(id);
  const std::optional<core::PinnedHomePage> home = tab ? core::PinnedHome(tab->saved_id) : std::nullopt;
  if (!home) {
    CHECK_TRACE("reset pinned tab: no home");
    return;
  }
  const bool away = ResetToHome(*tab, *home);
  if (away) {
    RefreshToolbar();
    SaveTabs();
  }
  CHECK_TRACE("reset pinned tab " << (away ? "to " : "already at ") << home->url.substr(0, 80));
}

void BrowserWindow::ResetSpaceTabs() {
  // The Mac's resetAllPinnedTabs: the space's pinned tabs away from their page, in
  // folders too; favorites stay where they are.
  if (own_space_) return;
  SaveTabs();
  int reset = 0;
  for (Tab& tab : tabs_) {
    if (tab.section != "pinned") continue;
    if (const std::optional<core::PinnedHomePage> home = core::PinnedHome(tab.saved_id); home && ResetToHome(tab, *home)) {
      ++reset;
    }
  }
  if (reset) {
    RefreshToolbar();
    SaveTabs();
  }
  CHECK_TRACE("reset all tabs in this space: " << reset);
}

void BrowserWindow::CycleSplitPane(int step) {
  // The Mac's cycleSplitPane: the next pane of the shown split, round to the first.
  const Tab* shown = ShownTab();
  const std::vector<int> panes = shown ? PanesOf(shown->split) : std::vector<int>();
  const auto at = std::find(panes.begin(), panes.end(), shown ? shown->id : 0);
  if (panes.size() < 2 || at == panes.end()) {
    CHECK_TRACE("split pane: no other pane");
    return;
  }
  const int n = static_cast<int>(panes.size());
  const int i = static_cast<int>(at - panes.begin());
  const int next = panes[((i + step) % n + n) % n];
  CHECK_TRACE("split pane " << (((i + step) % n + n) % n + 1) << " of " << n);
  ShowTab(next);
}

void BrowserWindow::NewTab(const std::string& address) {
  std::string url = core::NavigationForTyped(address);
  if (url.empty()) url = NewStartPage();
  OpenTab(url);
}

void BrowserWindow::OpenTab(const std::string& url) {
  CefBrowserSettings settings;
  CefRefPtr<CefBrowserView> view =
      CefBrowserView::CreateBrowserView(this, FirstLoad(url), settings, nullptr, SpaceContext(), this);
  const int id = AddTab(view);
  FindTab(id)->url = url;
  ShowTab(id);
  SaveTabs();
  if (core::IsStartPage(url) && address_) {
    BringOutAddress();
    address_->RequestFocus();
  }
}

void BrowserWindow::ReloadFavorites(bool show_another) { ReloadPlace("favorite", show_another); }

void BrowserWindow::ReloadPlace(const std::string& place, bool show_another) {
  if (!core::ArgoCoreLoaded()) return;
  const std::vector<core::SavedTab> saved = core::LoadSidebarTabs(space_);
  // The place's tabs (favorites, or pinned ones) come out; the ones the file still lists go back in its
  // order with their pages, and new ones wait unloaded, as at launch.
  std::map<std::string, Tab> kept;
  std::vector<Tab> gone;
  for (auto it = tabs_.begin(); it != tabs_.end();) {
    if (it->section != place) {
      ++it;
      continue;
    }
    std::erase(order_, "t" + std::to_string(it->id));
    if (!it->saved_id.empty() && !kept.count(it->saved_id)) {
      kept[it->saved_id] = *it;
    } else {
      gone.push_back(*it);
    }
    it = tabs_.erase(it);
  }
  for (auto it = folders_.begin(); it != folders_.end();) {
    if (it->section != place) {
      ++it;
      continue;
    }
    std::erase(order_, "f" + it->id);
    it = folders_.erase(it);
  }
  auto rank = [](const std::string& section) { return section == "favorite" ? 0 : section == "pinned" ? 1 : 2; };
  int count = 0;
  for (const core::SavedTab& s : saved) {
    if (s.section != place) continue;
    if (s.folder) {
      FindFolder(AddFolder(s.id, s.title, place, s.parent))->open = expanded_.count(s.id) > 0;
      FindFolder(s.id)->live = s.live;
      continue;
    }
    int id = 0;
    if (auto found = kept.find(s.id); found != kept.end()) {
      Tab tab = found->second;
      kept.erase(found);
      tab.parent.clear();
      if (!tab.view) tab.title = s.title;
      id = tab.id;
      tabs_.insert(std::find_if(tabs_.begin(), tabs_.end(), [&](const Tab& t) { return rank(t.section) > rank(place); }), tab);
    } else {
      id = AddTab(nullptr, place);
      Tab* tab = FindTab(id);
      tab->url = s.url;
      tab->title = s.title;
      tab->name = s.name;
      tab->muted = s.muted;
      tab->own_icon = s.icon;
      tab->saved_id = s.id;
      tab->last_active = s.last_active;
    }
    Tab* tab = FindTab(id);
    if (FindFolder(s.parent)) tab->parent = s.parent;
    PlaceEntry("t" + std::to_string(id), place, tab->parent);
    RefreshTabRow(*tab);
    ++count;
  }
  for (auto& [saved_id, tab] : kept) gone.push_back(tab);
  // Pages of favorites the list no longer has close.
  for (Tab& tab : gone) {
    if (!tab.view) continue;
    tab.view->SetVisible(false);
    if (CefRefPtr<CefBrowser> browser = tab.view->GetBrowser()) {
      retiring_.emplace_back(browser->GetIdentifier(), tab.view);
      browser->GetHost()->CloseBrowser(true);
    } else {
      content_->RemoveChildView(tab.view);
    }
  }
  RebuildTabRows();
  CHECK_TRACE((place == "favorite" ? "favorites" : "pinned tabs") << " reloaded: " << count << " listed, " << gone.size() << " gone");
  if (show_another && !FindTab(shown_)) {
    shown_ = 0;
    const auto today = std::find_if(tabs_.begin(), tabs_.end(), [](const Tab& t) { return t.section == "today"; });
    if (today != tabs_.end()) {
      ShowTab(today->id);
    } else if (!tabs_.empty()) {
      ShowTab(tabs_.front().id);
    } else {
      NewTab(std::string());
    }
  }
  Relayout();
}

std::optional<int> BrowserWindow::RestoreTabs(std::map<std::string, Tab>* kept) {
  // Today's first tabs load at launch; the rest of a long list, such as another computer's, load when they're shown.
  constexpr int kLoadAtLaunch = 10;
  int loading = 0;
  auto rank = [](const std::string& place) { return place == "favorite" ? 0 : place == "pinned" ? 1 : 2; };
  std::optional<int> first;
  std::map<std::string, std::pair<int, int>> splits;  // saved id: the split here, its focused pane's place
  std::map<int, std::vector<double>> split_widths;  // the split here: its panes' widths, in pane order
  std::map<std::string, int> today_groups;           // saved id: Today's group here
  for (const core::SavedTab& saved : core::LoadSidebarTabs(space_)) {
    if (saved.split) {
      SplitView split;
      split.id = next_split_++;
      split.saved_id = saved.id;
      split.name = saved.name;
      split.vertical = saved.vertical;
      split.row = CefPanel::CreatePanel(nullptr);
      split.label = MakeButton("Split View", "Show split view", false);
      split.label->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_LEFT);
      TurnHighlightOff(split.label);
      split.row->AddChildView(split.label);
      splits.emplace(saved.id, std::make_pair(split.id, saved.focus));
      split_widths[split.id] = saved.widths;
      splits_.push_back(std::move(split));
      continue;
    }
    if (saved.folder && saved.section == "today") {
      // One of Today's groups; its tabs follow, naming it.
      today_groups.emplace(saved.id, AddTodayGroup(saved.id, saved.title));
      continue;
    }
    if (saved.folder) {
      // Open only if windows.json lists it, as on the Mac.
      FindFolder(AddFolder(saved.id, saved.title, saved.section, saved.parent))->open = expanded_.count(saved.id) > 0;
      FindFolder(saved.id)->live = saved.live;
      CHECK_TRACE("restored the folder " << saved.title << (expanded_.count(saved.id) ? ", open" : ", closed"));
      continue;
    }
    // Favorites and pinned tabs wait until they're shown; Today tabs open.
    CefRefPtr<CefBrowserView> view;
    int id = 0;
    if (auto had = kept ? kept->find(saved.id) : std::map<std::string, Tab>::iterator(); kept && had != kept->end()) {
      Tab tab = had->second;
      kept->erase(had);
      id = tab.id;
      view = tab.view;
      tab.section = saved.section;
      if (tab.muted != saved.muted) {
        if (CefRefPtr<CefBrowser> page = view ? view->GetBrowser() : nullptr) page->GetHost()->SetAudioMuted(saved.muted);
      }
      if (!view) {
        // A page that isn't open goes by the other computer's address; an open one stays where it is.
        if (tab.url != saved.url) {
          tab.wake_url.clear();
          tab.wake_scroll = 0;
          tab.earlier.clear();
        }
        tab.url = saved.url;
        tab.title = saved.title;
        tab.asleep = saved.section == "today";
      }
      tab.last_active = (std::max)(tab.last_active, saved.last_active);
      tabs_.insert(std::find_if(tabs_.begin(), tabs_.end(),
                                [&](const Tab& t) { return rank(t.section) > rank(saved.section); }), tab);
      if (saved.section != "today") PlaceEntry("t" + std::to_string(id), saved.section, std::string());
    } else {
      const bool today = saved.section == "today";
      if (today && !kept && loading < kLoadAtLaunch) {
        ++loading;
        CefBrowserSettings settings;
        view = CefBrowserView::CreateBrowserView(this, FirstLoad(saved.url), settings, nullptr, SpaceContext(), this);
      }
      id = AddTab(view, saved.section);
      Tab* added = FindTab(id);
      added->url = saved.url;
      added->title = saved.title;
      added->last_active = saved.last_active;
      added->asleep = today && !view;
    }
    Tab* tab = FindTab(id);
    tab->name = saved.name;
    tab->muted = saved.muted;
    tab->own_icon = saved.icon;
    tab->saved_id = saved.id;
    if (saved.section != "today" && FindFolder(saved.parent)) {
      tab->parent = saved.parent;
      PlaceEntry("t" + std::to_string(id), saved.section, saved.parent);
    }
    if (auto split = splits.find(saved.parent); saved.section == "today" && split != splits.end()) {
      tab->split = split->second.first;
    }
    if (auto group = today_groups.find(saved.parent); saved.section == "today" && group != today_groups.end()) {
      tab->group = group->second;
      if (const TodayGroup* held = FindGroup(group->second)) {
        CHECK_TRACE("restored a tab in the group " << held->name);
      }
    }
    RefreshTabRow(*tab);
    if (!tab->own_icon.empty()) CHECK_TRACE("restored a tab's icon: " << DescribeTabIcon(tab->own_icon));
    if (!view) CHECK_TRACE("restored the " << saved.section << " tab " << saved.url.substr(0, 80) << ", not loaded");
    if (!first && view) first = id;
  }
  // Each split's pane with the keys, as it was left.
  for (const auto& [saved_id, split] : splits) {
    const std::vector<int> panes = PanesOf(split.first);
    if (SplitView* view = FindSplit(split.first); view && !panes.empty()) {
      view->focus = panes[(std::min<size_t>)((std::max)(0, split.second), panes.size() - 1)];
      const std::vector<double>& widths = split_widths[split.first];
      for (size_t i = 0; i < panes.size() && i < widths.size(); ++i) {
        if (widths[i] >= 0) view->widths[panes[i]] = widths[i];
      }
      CHECK_TRACE("restored a split of " << panes.size() << " panes" << (view->vertical ? ", stacked" : ""));
    }
  }
  DissolveLoneSplits();
  if (first) {
    if (const Tab* tab = FindTab(*first); tab && tab->split) first = FindSplit(tab->split)->focus;
  }
  RebuildTabRows();
  return first;
}

void BrowserWindow::ReloadSpaceTabs() {
  // The tabs come out; the ones sidebar.json still lists go back in its order with their pages.
  auto saved = [](const Tab& t) {
    return !t.saved_id.empty() && !t.url.empty() && t.url != "about:blank" && !core::IsBuiltInPage(t.url);
  };
  std::map<std::string, Tab> kept;
  std::vector<Tab> own;   // a new tab, or a page of Argo's own: in no file, so nothing took them away
  for (Tab& tab : tabs_) {
    tab.split = 0;
    tab.group = 0;
    tab.parent.clear();
    if (saved(tab) && !kept.count(tab.saved_id)) {
      kept.emplace(tab.saved_id, tab);
    } else {
      tab.section = "today";
      own.push_back(tab);
    }
  }
  tabs_.clear();
  splits_.clear();
  groups_.clear();
  folders_.clear();
  order_.clear();
  RestoreTabs(&kept);
  for (const Tab& tab : own) tabs_.push_back(tab);
  // Closed on the other computer: their pages go here too.
  for (auto& [saved_id, tab] : kept) {
    if (!tab.view) continue;
    ClosePeek(tab.id);
    tab.view->SetVisible(false);
    if (CefRefPtr<CefBrowser> browser = tab.view->GetBrowser()) {
      retiring_.emplace_back(browser->GetIdentifier(), tab.view);
      browser->GetHost()->CloseBrowser(true);
    } else {
      content_->RemoveChildView(tab.view);
    }
  }
  if (previous_ && !FindTab(*previous_)) previous_.reset();
  CHECK_TRACE("synced tabs: " << tabs_.size() << " listed, " << kept.size() << " gone");
}

void BrowserWindow::ShowSyncedSpace() {
  std::set<std::string> there;
  for (const core::SpaceInfo& space : spaces_) there.insert(space.id);
  std::vector<std::string> gone;
  for (auto& [space, parked] : parked_) {
    if (space.rfind("released:", 0) == 0) continue;
    parked.stale = true;
    if (!there.count(space)) gone.push_back(space);
  }
  for (const std::string& space : gone) ReleaseParked(space);
  if (!there.count(space_)) {
    // Its space was deleted on the other computer: the first space no window shows, else a new one.
    const std::string left = space_;
    std::string next;
    for (const core::SpaceInfo& space : spaces_) {
      if (next.empty() && !HolderOf(space.id, true)) next = space.id;
    }
    if (next.empty()) {
      next = core::AddSpace();
      spaces_ = core::LoadSpaces();
    }
    if (next.empty()) return;
    SwitchSpace(next);
    ReleaseParked(left);
    return;
  }
  CefRefPtr<CefTextfield> typing = FocusedField();
  ReloadSpaceTabs();
  RebuildTabRows();
  RefreshSpaceLabel();
  int show = shown_;
  if (!FindTab(show)) {
    shown_ = 0;
    show = 0;
    for (const Tab& tab : tabs_) {
      if (tab.view && (!show || tab.section == "today")) show = tab.id;
    }
    if (!show && !tabs_.empty()) show = tabs_.back().id;
  }
  if (show) {
    ShowTab(show);
  } else {
    NewTab(std::string());
  }
  // Someone typing in the address bar goes on typing.
  if (typing) typing->RequestFocus();
  Relayout();
}

// static
void BrowserWindow::SaveEveryWindow() {
  for (BrowserWindow* window : OpenWindows()) {
    if (window->window_) window->SaveTabs();
  }
}

// static
void BrowserWindow::ShowSynced(bool settings) {
  CEF_REQUIRE_UI_THREAD();
  std::vector<CefRefPtr<BrowserWindow>> windows;
  for (BrowserWindow* window : OpenWindows()) {
    if (window->window_ && !window->window_closing_ && !window->own_space_) windows.push_back(window);
  }
  folder_icons_.reset();
  // No window saves the tabs it had over the new file until all of them show it.
  for (const auto& window : windows) window->showing_synced_ = true;
  for (const auto& window : windows) {
    window->spaces_ = core::LoadSpaces();
    window->ShowSyncedSpace();
  }
  for (const auto& window : windows) window->showing_synced_ = false;
  for (const auto& window : windows) {
    window->SaveTabs();
    window->SaveWindows();
  }
  if (!settings) return;
  ApplyHttpsOnlyEverywhere();
  ApplyWebsiteAppearanceEverywhere();
  for (BrowserWindow* window : OpenWindows()) window->PlaceSidebar();
  ToolbarSettingChanged();
  BlockListsChanged();
}

namespace {

// The folder picked for syncing, exporting or importing.
class FolderDialog : public CefRunFileDialogCallback {
 public:
  explicit FolderDialog(std::function<void(const std::string&)> picked) : picked_(std::move(picked)) {}
  void OnFileDialogDismissed(const std::vector<CefString>& paths) override {
    if (!paths.empty()) picked_(paths.front().ToString());
  }

 private:
  std::function<void(const std::string&)> picked_;
  IMPLEMENT_REFCOUNTING(FolderDialog);
};

}  // namespace

void BrowserWindow::PickDownloadFolder() {
  CefRefPtr<CefBrowser> browser = ShownBrowser();
  if (!browser) return;
  browser->GetHost()->RunFileDialog(
      FILE_DIALOG_OPEN_FOLDER, "Choose where downloads are saved", core::DownloadPlaceOf(SpaceProfile()).folder, {},
      new FolderDialog([profile = SpaceProfile()](const std::string& folder) {
        core::ChangeSetting("downloadFolder", profile + "|" + folder);
        RefreshSettingsPages();
      }));
}

void BrowserWindow::SyncSetting(const std::string& key) {
  if (key == "syncStop") return SyncStop();
  if (key == "syncUseRemote") return SyncUse(true);
  if (key == "syncUseLocal") return SyncUse(false);
  if (key == "syncImportUse") return SyncImport(true);
  if (key == "syncImportCancel") return SyncImport(false);
  CefRefPtr<CefBrowser> browser = ShownBrowser();
  if (!browser) return;
  auto say = [self = CefRefPtr<BrowserWindow>(this)](const std::string& notice) {
    if (self->window_ && !notice.empty()) self->ShowNotice(notice);
  };
  std::string title;
  std::function<void(const std::string&)> picked;
  if (key == "syncFolder") {
    title = "Choose a folder your computers share";
    picked = [say](const std::string& folder) { SyncWith(folder, say); };
  } else if (key == "syncExport") {
    title = "Choose where to save an \xE2\x80\x9C" "Argo\xE2\x80\x9D folder with your settings";
    picked = [say](const std::string& folder) { SyncExport(folder, say); };
  } else if (key == "syncImport") {
    title = "Choose the folder with the exported \xE2\x80\x9C" "Argo\xE2\x80\x9D folder";
    picked = [say](const std::string& folder) { SyncFind(folder, say); };
  } else {
    return;
  }
  browser->GetHost()->RunFileDialog(FILE_DIALOG_OPEN_FOLDER, title, CefString(), {}, new FolderDialog(picked));
}

void BrowserWindow::SaveTabs() {
  if (own_space_) return;  // an incognito or Blank Window's tabs are kept nowhere
  if (showing_synced_) return;
  // Closing the window closes every tab; the file keeps them for next time.
  if (window_closing_ || !core::ArgoCoreLoaded()) {
    CHECK_TRACE("not saving: " << (window_closing_ ? "window closing" : "no ArgoCore"));
    return;
  }
  std::vector<core::SavedTab> saved;
  std::vector<Tab*> kept;  // a tab for each saved line, null for a folder
  auto savable = [](const Tab& tab) {
    return !(tab.url.empty() || tab.url == "about:blank" || core::IsBuiltInPage(tab.url));
  };
  auto save_tab = [&](Tab& tab, const std::string& parent) {
    if (!savable(tab)) return;
    saved.push_back({tab.saved_id, tab.url, tab.title, tab.section, false, parent, tab.last_active, tab.name,
                     tab.muted});
    saved.back().icon = tab.own_icon;
    kept.push_back(&tab);
  };
  // Favorites and pinned tabs with their folders, in the sidebar's order, then Today.
  for (const std::string& key : order_) {
    if (key[0] == 'f') {
      if (const Folder* folder = FindFolder(key.substr(1))) {
        saved.push_back({folder->id, std::string(), folder->name, folder->section, true, folder->parent});
        kept.push_back(nullptr);
      }
    } else if (Tab* tab = FindTab(std::stoi(key.substr(1)))) {
      save_tab(*tab, tab->parent);
    }
  }
  // Today; a split goes before its panes while two of them have pages to keep.
  // A group goes before its tabs while one of them has a page to keep.
  int split_line = 0;
  std::string split_parent;
  int group_line = 0;
  std::string group_parent;
  for (Tab& tab : tabs_) {
    if (tab.section != "today") continue;
    if (tab.group != group_line) {
      group_line = tab.group;
      group_parent.clear();
      if (const TodayGroup* group = FindGroup(tab.group)) {
        if (std::any_of(tabs_.begin(), tabs_.end(),
                        [&](const Tab& t) { return t.group == group->id && !t.split && savable(t); })) {
          saved.push_back({group->saved_id, std::string(), group->name, "today", true, std::string()});
          kept.push_back(nullptr);
          group_parent = group->saved_id;
        }
      }
    }
    if (tab.group && !tab.split) {
      save_tab(tab, group_parent);
      continue;
    }
    if (tab.split != split_line) {
      split_line = tab.split;
      split_parent.clear();
      if (const SplitView* split = FindSplit(tab.split)) {
        std::vector<int> kept_panes;
        for (const Tab& pane : tabs_) {
          if (pane.split == split->id && savable(pane)) kept_panes.push_back(pane.id);
        }
        if (kept_panes.size() >= 2) {
          core::SavedTab line;
          line.id = split->saved_id;
          line.section = "today";
          line.split = true;
          line.name = split->name;
          line.vertical = split->vertical;
          if (!split->widths.empty()) {
            for (int pane : kept_panes) {
              const auto width = split->widths.find(pane);
              line.widths.push_back(width == split->widths.end() ? -1 : width->second);
            }
          }
          const auto focus = std::find(kept_panes.begin(), kept_panes.end(), split->focus);
          line.focus = focus == kept_panes.end() ? 0 : static_cast<int>(focus - kept_panes.begin());
          saved.push_back(line);
          kept.push_back(nullptr);
          split_parent = split->saved_id;
        }
      }
    }
    save_tab(tab, split_parent);
  }
  CHECK_TRACE("saving " << saved.size() << " tabs");
  if (!core::SaveSidebarTabs(saved, space_)) {
    LOG(WARNING) << "argocore: couldn't save the tabs to sidebar.json: " << core::ArgoCoreLastSave();
    return;
  }
  CHECK_TRACE("saved " << saved.size() << " tabs: " << core::ArgoCoreLastSave());
  for (size_t i = 0; i < kept.size(); ++i) {
    if (kept[i]) kept[i]->saved_id = saved[i].id;
  }
  // Shared favorites: the other windows show the list as this one saved it, so
  // none of them saves an older one over it.
  static bool reloading = false;
  if (!reloading && OpenWindows().size() > 1 && core::SharedFavoritesOn()) {
    reloading = true;
    for (BrowserWindow* window : OpenWindows()) {
      if (window != this && window->window_ && !window->window_closing_) window->ReloadFavorites(false);
    }
    reloading = false;
  }
}

void BrowserWindow::ArchiveUnusedTabs(bool at_launch) {
  if (!core::ArgoCoreLoaded() || window_closing_ || own_space_) return;
  // The file first has what the window knows (at launch it is all there is).
  if (!at_launch) SaveTabs();
  std::vector<std::string> selected;
  if (const Tab* shown = ShownTab(); shown && !shown->saved_id.empty()) selected.push_back(shown->saved_id);
  std::vector<std::string> gone;  // tabs no window holds: out of the file here
  int archived = 0;
  for (const core::DueTab& due : core::AutoArchiveDue(selected)) {
    if (due.space != space_ && HolderOf(due.space, false)) continue;  // another window's to archive
    if (due.space == space_) {
      auto it = std::find_if(tabs_.begin(), tabs_.end(),
                             [&](const Tab& t) { return t.saved_id == due.id && t.section == "today"; });
      if (it != tabs_.end()) {
        const int id = it->id;  // NewTab can move tabs_
        if (tabs_.size() == 1) NewTab(std::string());  // the window keeps a tab
        CloseTab(id, "auto");
        ++archived;
        continue;
      }
    } else if (auto parked = parked_.find(due.space); parked != parked_.end()) {
      auto& held = parked->second.tabs;
      auto it = std::find_if(held.begin(), held.end(), [&](const Tab& t) { return t.saved_id == due.id; });
      if (it != held.end()) {
        if (CefRefPtr<CefBrowser> browser = it->view ? it->view->GetBrowser() : nullptr) {
          browser->GetHost()->CloseBrowser(true);  // OnBeforeClose takes it off the parked list
        } else {
          held.erase(it);
        }
      }
    }
    core::ArchiveTab(due.url, due.title, due.id, due.space, "auto");
    gone.push_back(due.id);
    ++archived;
  }
  core::RemoveFromSidebar(gone);
  if (archived) CHECK_TRACE("auto archived " << archived << " tabs" << (at_launch ? " at launch" : ""));
  archived_pending_ += archived;
  ShowArchiveNotice();
}

void BrowserWindow::ArchiveUnusedTabsLater() {
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self) {
    if (!self->window_) return;
    self->ArchiveUnusedTabs(false);
    self->ArchiveUnusedTabsLater();
  }, CefRefPtr<BrowserWindow>(this)), 10 * 60 * 1000);
}

void BrowserWindow::ShowTab(int id) {
  ClosePreview();
  CloseFolderPreview(false);
  CloseAppMenu(false);
  if (lens_ && lens_->tab != id) ClosePageLens(false);
  if (id != shown_) LeavePageFullScreen(true);
  Tab* tab = FindTab(id);
  if (!tab) return;
  // A favorite or pinned tab loads when it's first shown, and a sleeping tab when it's shown again, with the rest of
  // its split.
  bool place_panes = showing_synced_;
  for (Tab& t : tabs_) {
    if (t.view || (t.id != id && (!tab->split || t.split != tab->split))) continue;
    if (t.asleep) CHECK_TRACE("tab wakes: " << t.url.substr(0, 80));
    t.asleep = false;
    CefBrowserSettings settings;
    t.view = CefBrowserView::CreateBrowserView(this, FirstLoad(t.url), settings, nullptr, SpaceContext(), this);
    t.view->SetVisible(false);
    content_->AddChildView(t.view);
    if (CefRefPtr<CefBrowser> browser = t.view->GetBrowser()) t.browser_id = browser->GetIdentifier();
    CHECK_TRACE("loading the " << t.section << " tab " << t.url.substr(0, 60));
    place_panes = true;
  }
  // The panes lie in the sidebar's order, whichever loaded first.
  if (tab->split && place_panes) {
    for (const Tab& t : tabs_) {
      if (t.split == tab->split && t.view) content_->ReorderChildView(t.view, -1);
    }
  }
  const auto now = std::chrono::steady_clock::now();
  if (const Tab* leaving = shown_ != id ? FindTab(shown_) : nullptr) {
    // Every page this takes off the screen, a split's panes too. Asked before it's hidden.
    const int was = leaving->id, was_split = leaving->split, next_split = tab->split;
    for (Tab& t : tabs_) {
      const bool on_screen = t.id == was || (was_split && t.split == was_split);
      const bool stays = t.id == id || (next_split && t.split == next_split);
      if (on_screen && !stays) LeaveVideoTab(t);
    }
  }
  const bool switched = shown_ != id;
  if (switched) {
    if (Tab* hidden = FindTab(shown_)) hidden->last_shown = now;
    if (shown_) previous_ = shown_;
    shown_ = id;
    // The bar counts how often a tab was switched to lately.
    if (!own_space_) core::RecordShown(tab->saved_id);
  }
  tab->last_shown = now;
  tab->last_active = static_cast<long long>(std::time(nullptr));
  // The pinned row last open, which a collapsed pinned section keeps in sight (PinnedPeek.showing).
  const bool collapsed_pinned = !own_space_ && CollapsedPinned().count(space_);
  const std::string pinned_row = PinnedRowOf(id);
  if (!pinned_row.empty()) pinned_peek_[space_] = pinned_row;
  // A pane shows with the rest of its split, and has the keys.
  const int split = tab->split;
  if (SplitView* shown_split = FindSplit(split)) shown_split->focus = id;
  for (Tab& t : tabs_) {
    const bool on_screen = t.id == id || (split && t.split == split);
    if (t.view) t.view->SetVisible(on_screen);
    if (on_screen) VideoComesHome(t);
    RefreshTabRow(t);
  }
  for (const SplitView& s : splits_) RefreshSplitRow(s);
  AskPlaying();  // a tab left while it plays gets its card, one come back to loses it
  LayoutContent();
  // A closed folder, or a collapsed pinned section, keeps only the shown tab in sight.
  if (collapsed_pinned || std::any_of(folders_.begin(), folders_.end(), [](const Folder& f) { return !f.open; }) ||
      std::any_of(groups_.begin(), groups_.end(), [](const TodayGroup& g) { return !g.open; })) {
    RebuildTabRows();
  }
  // The field may still have the keys, with the last tab's address or what was typed there.
  if (switched) ShowAddress(tab->url);
  RefreshToolbar();
  RefreshWindowTitle();
  Relayout();
  if (switched) KeepShownTabInSight();
  if (!core::IsStartPage(tab->url)) tab->view->RequestFocus();
  // The find bar stays and finds its text on the page now in front.
  if (find_visible_) FindOnShownPage(true);
  // Its page's questions come up, and the last tab's wait there.
  if (asks_) asks_->TabShown();
  PlacePeeks();
}

// ---- Split View ------------------------------------------------------------

BrowserWindow::SplitView* BrowserWindow::FindSplit(int id) {
  if (!id) return nullptr;
  for (SplitView& split : splits_) {
    if (split.id == id) return &split;
  }
  return nullptr;
}

std::vector<int> BrowserWindow::PanesOf(int split) const {
  std::vector<int> panes;
  for (const Tab& tab : tabs_) {
    if (split && tab.split == split) panes.push_back(tab.id);
  }
  return panes;
}

void BrowserWindow::PlaceTabAfter(int id, int after) {
  auto from = std::find_if(tabs_.begin(), tabs_.end(), [&](const Tab& t) { return t.id == id; });
  if (from == tabs_.end() || id == after) return;
  Tab tab = *from;
  tabs_.erase(from);
  auto to = std::find_if(tabs_.begin(), tabs_.end(), [&](const Tab& t) { return t.id == after; });
  tabs_.insert(to == tabs_.end() ? to : to + 1, tab);
}

int BrowserWindow::PaneOf(int id) {
  Tab* tab = FindTab(id);
  if (!tab) return 0;
  if (tab->section == "today") {
    tab->group = 0;
    return id;
  }
  // A favorite or pinned tab stays where it is: its page goes into the split as a Today copy, as the Mac's createSplit
  // does. It loads once the split shows.
  const std::string url = tab->url;
  const std::string title = tab->title;
  const int copy = AddTab(nullptr);
  FindTab(copy)->url = url;
  FindTab(copy)->title = title;
  return copy;
}

int BrowserWindow::StartSplit(int id) {
  const int anchor = PaneOf(id);
  if (!anchor) return 0;
  if (anchor != id) {
    // The copy comes first in Today.
    const auto from = std::find_if(tabs_.begin(), tabs_.end(), [&](const Tab& t) { return t.id == anchor; });
    const Tab moved = *from;
    tabs_.erase(from);
    tabs_.insert(std::find_if(tabs_.begin(), tabs_.end(), [](const Tab& t) { return t.section == "today"; }), moved);
  }
  SplitView split;
  split.id = next_split_++;
  split.saved_id = NewItemId();
  split.focus = anchor;
  split.row = CefPanel::CreatePanel(nullptr);
  split.label = MakeButton("Split View", "Show split view", false);
  split.label->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_LEFT);
  TurnHighlightOff(split.label);
  split.row->AddChildView(split.label);
  FindTab(anchor)->split = split.id;
  splits_.push_back(std::move(split));
  return anchor;
}

void BrowserWindow::SplitTabs(const std::vector<int>& ids) {
  const bool nested = std::any_of(ids.begin(), ids.end(), [this](int id) {
    const Tab* tab = FindTab(id);
    return !tab || tab->split;
  });
  if (own_space_ || nested || ids.size() < 2 || static_cast<int>(ids.size()) > core::SplitPaneLimit()) {
    AlertSound();
    return;
  }
  const int anchor = StartSplit(ids.front());
  const int split = FindTab(anchor)->split;
  int last = anchor;
  for (size_t i = 1; i < ids.size(); ++i) {
    const int pane = PaneOf(ids[i]);
    FindTab(pane)->split = split;
    PlaceTabAfter(pane, last);
    last = pane;
  }
  // The pages already open lie in the sidebar's order; ShowTab places them again if one has to load.
  for (const int pane : PanesOf(split)) {
    if (const Tab* tab = FindTab(pane); tab->view) content_->ReorderChildView(tab->view, -1);
  }
  RebuildTabRows();
  ShowTab(anchor);
  Relayout();
  SaveTabs();
  CHECK_TRACE("split view: " << PanesOf(split).size() << " picked tabs side by side");
}

void BrowserWindow::AddSplitView(const std::string& link) {
  const Tab* shown = ShownTab();
  if (!shown || !shown->view || own_space_) return;
  int anchor = shown->id;
  if (shown->split) {
    if (static_cast<int>(PanesOf(shown->split).size()) >= core::SplitPaneLimit()) {
      // Arc's four panes, or eight with "More than four panes in a split".
      CHECK_TRACE("split view: no room for another pane");
      AlertSound();
      return;
    }
  } else {
    anchor = StartSplit(anchor);
  }
  const int split = FindTab(anchor)->split;
  // The new pane opens on the start page, after the one in front, with the cursor
  // in the address field (Arc's empty pane, "Search or Enter URL…"), or on the link opened in it.
  const std::string url = link.empty() ? NewStartPage() : link;
  CefBrowserSettings settings;
  const int pane = AddTab(CefBrowserView::CreateBrowserView(this, FirstLoad(url), settings, nullptr, SpaceContext(), this));
  FindTab(pane)->url = url;
  FindTab(pane)->split = split;
  PlaceTabAfter(pane, anchor);
  RebuildTabRows();
  ShowTab(pane);
  SaveTabs();
  CHECK_TRACE("split view: " << PanesOf(split).size() << " panes");
  if (address_ && link.empty()) {
    BringOutAddress();
    address_->RequestFocus();
  }
}

void BrowserWindow::CloseSplitPane() {
  const Tab* shown = ShownTab();
  if (!shown || !shown->split) {
    AlertSound();
    return;
  }
  CHECK_TRACE("split view: closing a pane");
  CloseTab(shown->id);
}

void BrowserWindow::SeparateFromSplit(int id, bool show) {
  Tab* tab = FindTab(id);
  if (!tab || !tab->split) {
    if (show) AlertSound();
    return;
  }
  const std::vector<int> panes = PanesOf(tab->split);
  tab->split = 0;
  // Right after the split, as the Mac's separateFromSplit puts it.
  if (panes.back() != id) PlaceTabAfter(id, panes.back());
  DissolveLoneSplits();
  RebuildTabRows();
  CHECK_TRACE("split view: a pane separated");
  if (show) {
    ShowTab(id);
    Relayout();
  }
  SaveTabs();
}

void BrowserWindow::FlipSplitOrientation() {
  const Tab* shown = ShownTab();
  SplitView* split = shown ? FindSplit(shown->split) : nullptr;
  if (!split) {
    AlertSound();
    return;
  }
  split->vertical = !split->vertical;
  CHECK_TRACE("split view: " << (split->vertical ? "stacked" : "side by side"));
  RefreshSplitRow(*split);
  LayoutContent();
  SaveTabs();
}

void BrowserWindow::ExpandSplitPane() {
  const Tab* shown = ShownTab();
  SplitView* split = shown ? FindSplit(shown->split) : nullptr;
  if (!split) {
    AlertSound();
    return;
  }
  const std::vector<int> panes = PanesOf(split->id);
  std::vector<double> widths;
  for (int pane : panes) {
    const auto width = split->widths.find(pane);
    widths.push_back(width == split->widths.end() ? -1 : width->second);
  }
  const size_t at = static_cast<size_t>(std::find(panes.begin(), panes.end(), shown->id) - panes.begin());
  const std::vector<double> expanded = core::ExpandedSplitWidths(widths, panes.size(), at);
  split->widths.clear();
  for (size_t i = 0; i < panes.size() && i < expanded.size(); ++i) {
    if (expanded[i] >= 0) split->widths[panes[i]] = expanded[i];
  }
  CHECK_TRACE("split view: " << (split->widths.empty() ? "equal shares" : "pane " + std::to_string(at + 1) + " expanded"));
  LayoutContent();
  SaveTabs();
}

void BrowserWindow::DissolveLoneSplits() {
  for (auto it = splits_.begin(); it != splits_.end();) {
    const std::vector<int> panes = PanesOf(it->id);
    if (panes.size() >= 2) {
      ++it;
      continue;
    }
    for (int pane : panes) FindTab(pane)->split = 0;
    it = splits_.erase(it);
  }
}

void BrowserWindow::RefreshSplitRow(const SplitView& split) {
  const Tab* shown = ShownTab();
  const bool in_front = shown && shown->split == split.id;
  // ◫ side by side, ⊟ stacked (U+25EB, U+229F), then its name.
  split.label->SetText(std::string(split.vertical ? "\xE2\x8A\x9F  " : "\xE2\x97\xAB  ") +
                       (split.name.empty() ? std::string("Split View") : split.name));
  split.label->SetEnabledTextColors(in_front ? Ink() : Secondary());
  PaintPlainRow(split.row);
}

void BrowserWindow::LayoutContent() {
  if (!content_) return;
  const Tab* shown = ShownTab();
  const SplitView* split = shown ? FindSplit(shown->split) : nullptr;
  // Hidden pages take no room; a split's panes share it, with the Mac's 10 pt gap.
  CefBoxLayoutSettings settings;
  settings.horizontal = !(split && split->vertical);
  settings.between_child_spacing = split ? 10 : 0;
  CefRefPtr<CefBoxLayout> layout = content_->SetToBoxLayout(settings);
  // Shares the Mac's width factors give, with its minimum (Expand Current Split): each page's
  // flex is its length, so the room left after their one-pixel preferred size goes by length.
  std::vector<int> flex;
  if (split && !split->widths.empty()) {
    const CefRect bounds = content_->GetBounds();
    content_length_ = split->vertical ? bounds.height : bounds.width;
    std::vector<double> widths;
    size_t panes = 0;
    for (const Tab& tab : tabs_) {
      if (tab.split != split->id || !tab.view || !tab.view->IsVisible()) continue;
      const auto width = split->widths.find(tab.id);
      widths.push_back(width == split->widths.end() ? -1 : width->second);
      ++panes;
    }
    for (double length : core::SplitPaneLengths(widths, panes, content_length_, split->vertical)) {
      flex.push_back((std::max)(1, static_cast<int>(length + 0.5)));
    }
  }
  size_t pane = 0;
  for (const Tab& tab : tabs_) {
    if (!tab.view || !tab.view->IsVisible()) continue;
    layout->SetFlexForView(tab.view, pane < flex.size() ? flex[pane] : 1);
    ++pane;
  }
  if (checking_ && !flex.empty()) {
    std::string lengths;
    for (int f : flex) lengths += (lengths.empty() ? "" : ", ") + std::to_string(f);
    CHECK_TRACE("split view: pane lengths " << lengths << " of " << content_length_);
  }
  content_->SetBackgroundColor(SidebarColor());
  content_->Layout();
  // A split keeps the toolbar in sight, and a page that fills the screen has none.
  ShowToolbarPlace();
  if (WantedToolbarPlace() != toolbar_place_) PlaceToolbarSoon();
}

void BrowserWindow::OnGotFocus(CefRefPtr<CefBrowser> browser) {
  // A click in another pane of the split in front: that pane is the tab shown now.
  const Tab* tab = FindTab(browser);
  const Tab* shown = ShownTab();
  if (!tab || !shown || tab->id == shown_ || !tab->split || tab->split != shown->split) return;
  CHECK_TRACE("split view: pane " << tab->id << " has the keys");
  ShowTab(tab->id);
}

void BrowserWindow::GoToTab(int number) {
  // The tabs as the sidebar lists them: favorites and pinned tabs (a folder's,
  // open or closed, where it sits), then Today.
  std::vector<int> rows;
  for (const std::string& key : order_) {
    if (key[0] == 't' && FindTab(std::stoi(key.substr(1)))) rows.push_back(std::stoi(key.substr(1)));
  }
  for (const Tab& tab : tabs_) {
    if (tab.section == "today") rows.push_back(tab.id);
  }
  const std::optional<size_t> place = core::NumberedTabIndex(number, rows.size());
  if (!place) return;
  CHECK_TRACE("go to tab " << number << ", " << FindTab(rows[*place])->url.substr(0, 60));
  ShowTab(rows[*place]);
}

void BrowserWindow::GoToSpace(int number) {
  const std::optional<size_t> place = core::NumberedSpaceIndex(number, spaces_.size());
  if (!place) return;
  CHECK_TRACE("go to space " << number << ", " << spaces_[*place].title);
  SwitchSpace(spaces_[*place].id);
}

void BrowserWindow::MoveTabToSpace(int number) {
  const std::optional<size_t> place = core::NumberedSpaceIndex(number, spaces_.size());
  const Tab* tab = ShownTab();
  if (!place || !tab || spaces_[*place].id == space_) return;
  const std::string space = spaces_[*place].id, url = tab->url;
  if (!MoveShownTab(space)) {
    CHECK_TRACE("move tab to space " << number << ": not moved");
    return;
  }
  CHECK_TRACE("move tab to space " << number << ", " << spaces_[*place].title);
  // The window follows the tab, as the Mac's does, and shows it there. A space another window shows came
  // forward with the tab already; from a Blank Window, a window opens on the space.
  if (HolderOf(space, true)) return;
  if (blank_) {
    Open(std::string(), std::string(), space);
    return;
  }
  SwitchSpace(space);
  for (auto it = tabs_.rbegin(); it != tabs_.rend(); ++it) {
    if (it->url != url) continue;
    ShowTab(it->id);
    CHECK_TRACE("moved tab shown in " << spaces_[*place].title << ": " << url.substr(0, 80));
    break;
  }
}

void BrowserWindow::StepSpace(int step) {
  for (size_t i = 0; i < spaces_.size(); ++i) {
    if (spaces_[i].id != space_) continue;
    const std::optional<size_t> place = core::SteppedSpaceIndex(step, i, spaces_.size());
    if (!place) return;
    CHECK_TRACE((step > 0 ? "next" : "previous") << " space, " << spaces_[*place].title);
    SwitchSpace(spaces_[*place].id);
    return;
  }
}

void BrowserWindow::ShowNeighbourTab(int step) {
  if (tabs_.size() < 2) return;
  const int count = static_cast<int>(tabs_.size());
  for (int i = 0; i < count; ++i) {
    if (tabs_[i].id == shown_) {
      ShowTab(tabs_[((i + step) % count + count) % count].id);
      return;
    }
  }
}

void BrowserWindow::ShowRecentTab(int step) {
  // Ctrl held: the switcher's cards, and letting go switches (a quick tap before the panel shows does the same).
  if (SwitcherPress(step)) return;
  // The Mac's switcher order (RecentTabOrder): the tab on screen, then the others
  // by when each was last shown.
  std::vector<core::RecentTab> tabs;
  size_t current = tabs_.size();
  const auto now = std::chrono::steady_clock::now();
  for (size_t i = 0; i < tabs_.size(); ++i) {
    const Tab& tab = tabs_[i];
    if (tab.id == shown_) current = i;
    const double age = tab.last_shown ? std::chrono::duration<double>(now - *tab.last_shown).count() : -1.0;
    tabs.push_back({age, tab.split, tab.section != "today", IsOpen(tab)});
  }
  const std::optional<size_t> target = core::RecentTabIndex(tabs, current, step);
  if (!target) {
    CHECK_TRACE("recent tab: none");
    return;
  }
  CHECK_TRACE((step < 0 ? "previous" : "next") << " recent tab, " << tabs_[*target].url.substr(0, 80));
  ShowTab(tabs_[*target].id);
}

// The keys the open switcher watches.
constexpr int kSwitcherKeys[] = {kKeyEscape, kKeyReturn, kKeyLeft, kKeyRight};

bool BrowserWindow::SwitcherPress(int step) {
  if (switcher_) {
    MoveSwitcher(step);
    return true;
  }
  // From the bar or a key already let go, nothing holds it open: Next Recent Tab switches at once.
  if (!KeyHeld(kKeyControl)) return false;
  std::vector<core::RecentTab> tabs;
  size_t current = tabs_.size();
  const auto now = std::chrono::steady_clock::now();
  for (size_t i = 0; i < tabs_.size(); ++i) {
    const Tab& tab = tabs_[i];
    if (tab.id == shown_) current = i;
    const double age = tab.last_shown ? std::chrono::duration<double>(now - *tab.last_shown).count() : -1.0;
    tabs.push_back({age, tab.split, tab.section != "today", IsOpen(tab)});
  }
  const std::vector<size_t> cards = core::SwitcherCards(tabs, current);
  if (cards.empty()) return false;
  Switcher opened;
  for (size_t at : cards) opened.ids.push_back(tabs_[at].id);
  const int count = static_cast<int>(opened.ids.size());
  opened.picked = count <= 1 ? 0 : step < 0 ? count - 1 : 1;
  opened.step = step;
  opened.serial = ++switcher_serial_;
  opened.opened = now;
  // Presses from before the switcher opened aren't for it.
  for (int key : kSwitcherKeys) KeyPressed(key);
  switcher_ = std::move(opened);
  CHECK_TRACE("tab switcher: " << count << " cards, on " << switcher_->picked + 1);
  const int serial = switcher_->serial;
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, int serial) {
    self->WatchSwitcher(serial);
  }, CefRefPtr<BrowserWindow>(this), serial), 30);
  return true;
}

void BrowserWindow::MoveSwitcher(int delta) {
  if (!switcher_ || delta == 0 || switcher_->ids.empty()) return;
  const int count = static_cast<int>(switcher_->ids.size());
  switcher_->picked = ((switcher_->picked + delta) % count + count) % count;
  CHECK_TRACE("tab switcher on " << switcher_->picked + 1 << "/" << count);
  if (!switcher_->shown || !switcher_->panel) return;
  for (int i = 0; i < count; ++i) {
    CefRefPtr<CefView> view = switcher_->panel->GetChildViewAt(i);
    CefRefPtr<CefButton> button = view ? view->AsButton() : nullptr;
    CefRefPtr<CefLabelButton> card = button ? button->AsLabelButton() : nullptr;
    if (!card) continue;
    const bool picked = i == switcher_->picked;
    card->SetBackgroundColor(picked ? kSwitcherPicked : kSwitcherCard);
    card->SetEnabledTextColors(picked ? kSwitcherPickedInk : kSwitcherInk);
  }
}

void BrowserWindow::CommitSwitcher() {
  if (!switcher_) return;
  const int count = static_cast<int>(switcher_->ids.size());
  const int picked = switcher_->picked;
  const int id = picked >= 0 && picked < count ? switcher_->ids[picked] : 0;
  const int step = switcher_->step;
  const bool shown = switcher_->shown;
  if (switcher_->overlay) switcher_->overlay->Destroy();
  switcher_.reset();
  const Tab* tab = FindTab(id);
  if (!tab) return;
  CHECK_TRACE("tab switcher picked " << picked + 1 << "/" << count << (shown ? "" : " without the panel"));
  CHECK_TRACE((step < 0 ? "previous" : "next") << " recent tab, " << tab->url.substr(0, 80));
  if (id != shown_) ShowTab(id);
}

void BrowserWindow::CancelSwitcher() {
  if (!switcher_) return;
  if (switcher_->overlay) switcher_->overlay->Destroy();
  switcher_.reset();
  CHECK_TRACE("tab switcher cancelled");
}

void BrowserWindow::ShowSwitcherPanel() {
  if (!switcher_ || switcher_->shown || !window_) return;
  CefRefPtr<CefPanel> panel = CefPanel::CreatePanel(nullptr);
  CefBoxLayoutSettings row;
  row.horizontal = true;
  row.inside_border_insets = {12, 12, 12, 12};
  row.between_child_spacing = 4;
  panel->SetToBoxLayout(row);
  std::string titles;
  for (size_t i = 0; i < switcher_->ids.size(); ++i) {
    const Tab* tab = FindTab(switcher_->ids[i]);
    std::string title = tab ? (!tab->name.empty() ? tab->name : !tab->title.empty() ? tab->title : tab->url) : std::string();
    title = ShortTitle(title, 26);
    const bool picked = static_cast<int>(i) == switcher_->picked;
    CefRefPtr<CefLabelButton> card = CefLabelButton::CreateLabelButton(this, title.empty() ? std::string(" ") : title);
    card->SetID(kSwitcherCardId + static_cast<int>(i));
    card->SetFontList("Segoe UI, Semi-Bold 13px");
    card->SetHorizontalAlignment(CEF_HORIZONTAL_ALIGNMENT_CENTER);
    card->SetMinimumSize(CefSize(168, 64));
    card->SetMaximumSize(CefSize(168, 64));
    card->SetEnabledTextColors(picked ? kSwitcherPickedInk : kSwitcherInk);
    card->SetFocusable(false);
    card->SetAccessibleName(title);
    panel->AddChildView(card);
    titles += (titles.empty() ? "" : " | ") + title;
  }
  switcher_->panel = panel;
  switcher_->overlay = window_->AddOverlayView(panel, CEF_DOCKING_MODE_CUSTOM, false);
  panel->SetBackgroundColor(kSwitcherPlate);
  for (size_t i = 0; i < panel->GetChildViewCount(); ++i) {
    panel->GetChildViewAt(static_cast<int>(i))
        ->SetBackgroundColor(static_cast<int>(i) == switcher_->picked ? kSwitcherPicked : kSwitcherCard);
  }
  const CefSize size = panel->GetPreferredSize();
  const CefRect area = window_->GetBounds();
  switcher_->overlay->SetBounds(CefRect((std::max)(0, (area.width - size.width) / 2),
                                        (std::max)(0, (area.height - size.height) / 2), size.width, size.height));
  switcher_->overlay->SetVisible(true);
  switcher_->shown = true;
  WatchOverlayPaint("tab switcher", panel, kSwitcherPlate);
  CHECK_TRACE("tab switcher shown: " << switcher_->ids.size() << " cards, on " << switcher_->picked + 1 << ": " << titles);
}

void BrowserWindow::WatchSwitcher(int serial) {
  if (!switcher_ || switcher_->serial != serial) return;
  const bool shift = KeyHeld(kKeyShift);
  std::vector<int> down;
  for (int key : kSwitcherKeys) {
    if (KeyPressed(key)) down.push_back(key);
  }
  const std::vector<int> before = switcher_->held;
  switcher_->held = down;
  for (int key : down) {
    if (std::find(before.begin(), before.end(), key) != before.end()) continue;
    const int act = core::SwitcherKey(key, shift);
    if (act == 2) {
      CommitSwitcher();
      return;
    }
    if (act == 3) {
      CancelSwitcher();
      return;
    }
    MoveSwitcher(act);
  }
  // After the keys: a tap and letting go of Ctrl can both come while the window is busy.
  if (!KeyHeld(kKeyControl)) {
    CommitSwitcher();
    return;
  }
  if (!switcher_->shown && std::chrono::steady_clock::now() - switcher_->opened >=
                               std::chrono::milliseconds(core::kSwitcherShowDelayMs)) {
    ShowSwitcherPanel();
  }
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, int serial) {
    self->WatchSwitcher(serial);
  }, CefRefPtr<BrowserWindow>(this), serial), 30);
}

void BrowserWindow::ShowRecentTabAllSpaces(int step) {
  // While the switcher is open, Ctrl+` steps back through its cards, as ` does on the Mac.
  if (switcher_) {
    MoveSwitcher(core::SwitcherKey(kKeyBacktick, step < 0));
    return;
  }
  // Every space's tabs in the spaces' order, each in sidebar order: the shown space's
  // here, the others' as this window keeps them parked. A space never shown this
  // launch has no tab shown since it opened, which the order leaves out anyway.
  struct Place {
    std::string space;
    const Tab* tab;
  };
  std::vector<Place> places;
  auto add = [&](const std::string& space, const std::vector<Tab>& tabs) {
    for (const Tab& tab : tabs) places.push_back({space, &tab});
  };
  for (const core::SpaceInfo& info : spaces_) {
    if (info.id == space_) {
      add(space_, tabs_);
    } else if (auto it = parked_.find(info.id); it != parked_.end()) {
      add(info.id, it->second.tabs);
    }
  }
  if (std::none_of(places.begin(), places.end(), [&](const Place& p) { return p.space == space_; })) add(space_, tabs_);
  std::vector<core::RecentTab> tabs;
  size_t current = places.size();
  const auto now = std::chrono::steady_clock::now();
  std::map<std::pair<std::string, int>, int> splits;  // split ids are a window's, kept apart by space anyway
  for (size_t i = 0; i < places.size(); ++i) {
    const Tab& tab = *places[i].tab;
    if (places[i].space == space_ && tab.id == shown_) current = i;
    const double age = tab.last_shown ? std::chrono::duration<double>(now - *tab.last_shown).count() : -1.0;
    int split = 0;
    if (tab.split) split = splits.try_emplace({places[i].space, tab.split}, static_cast<int>(splits.size()) + 1).first->second;
    tabs.push_back({age, split, tab.section != "today", IsOpen(tab)});
  }
  const std::optional<size_t> target = core::RecentTabIndex(tabs, current, step);
  if (!target) {
    CHECK_TRACE("recent tab in all spaces: none");
    return;
  }
  const Place& to = places[*target];
  const int id = to.tab->id;
  CHECK_TRACE((step < 0 ? "previous" : "next") << " recent tab in all spaces, " << to.tab->url.substr(0, 80)
                                               << (to.space == space_ ? std::string(" here") : " in space " + to.space));
  if (to.space == space_) {
    ShowTab(id);
  } else {
    SwitchSpace(to.space, id);
  }
}

// ---- Lookout ---------------------------------------------------------------

namespace {

// The attribute Argo's rules elements carry in a page, random per launch so nothing
// names Argo (the Mac's LookoutService.attribute).
const std::string& LookoutAttribute() {
  static const std::string attribute = [] {
    std::random_device random;
    std::string a = "l";
    for (int i = 0; i < 10; ++i) a += "0123456789abcdef"[random() % 16];
    return a;
  }();
  return attribute;
}

constexpr int kLookoutRestMs = 30;     // Lookout.untilScriptRestDelay
constexpr int kLookoutLeaveMs = 1000;  // Lookout.leaveGrace

}  // namespace

void BrowserWindow::OnStatusMessage(CefRefPtr<CefBrowser> browser, const CefString& value) {
  // Chromium's status text is the link under the pointer, empty when it leaves.
  const Tab* tab = FindTab(browser);
  if ((tab && tab->view && tab->view->IsVisible()) || PeekOf(browser)) hovered_link_ = value.ToString();
  if (!tab || !tab->view || !tab->view->IsVisible()) return;
  LookoutHover(browser, value.ToString());
  PreviewHover(browser, value.ToString());
}

void BrowserWindow::LookoutHover(CefRefPtr<CefBrowser> browser, const std::string& link) {
  // As the Mac's LookoutLinks.hover: a rest starts its page after a moment; a link
  // the pointer left keeps its speculation a second, in case it comes back.
  CefRefPtr<CefFrame> frame = browser->GetMainFrame();
  if (!frame) return;
  const std::string page = frame->GetURL().ToString();
  if (browser->GetIdentifier() != lookout_browser_ || page != lookout_page_) {
    // Another page: its document has none of the old one's rules elements.
    lookout_browser_ = browser->GetIdentifier();
    lookout_page_ = page;
    lookout_plan_.clear();
    lookout_hovered_.clear();
    lookout_leaves_.clear();
  }
  const int rest = ++lookout_rest_;
  const std::string left = lookout_hovered_;
  lookout_hovered_ = link;
  if (!left.empty() && left != link && lookout_plan_.find("\t" + left) != std::string::npos) {
    const int leave = ++lookout_leave_count_;
    lookout_leaves_[left] = leave;
    CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, std::string link, std::string page, int leave) {
      auto it = self->lookout_leaves_.find(link);
      if (it == self->lookout_leaves_.end() || it->second != leave || self->lookout_page_ != page) return;
      self->lookout_leaves_.erase(it);
      if (self->lookout_hovered_ == link) return;
      const std::string plan = core::LookoutPlanWith(self->lookout_plan_, std::string(), link, 2);
      if (plan == self->lookout_plan_) return;
      self->lookout_plan_ = plan;
      CHECK_TRACE_OF(self, "lookout: left " << link.substr(0, 80));
      self->ApplyLookout();
    }, CefRefPtr<BrowserWindow>(this), left, page, leave), kLookoutLeaveMs);
  }
  if (link.empty()) return;
  lookout_leaves_.erase(link);
  const PCState pc = CurrentPCState();
  const std::optional<core::LookoutStart> start =
      core::LookoutRest(page, link, core::LookoutPC{incognito_, pc.battery_saver, pc.metered, pc.memory_load});
  if (!start) return;
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, int rest, std::string link, std::string page,
                                               core::LookoutStart start) {
    if (self->lookout_rest_ != rest || self->lookout_hovered_ != link || self->lookout_page_ != page) return;
    const std::string plan = core::LookoutPlanWith(self->lookout_plan_, start.kind, link, start.limit);
    if (plan == self->lookout_plan_) return;
    self->lookout_plan_ = plan;
    CHECK_TRACE_OF(self, "lookout: " << start.kind << " " << link.substr(0, 80));
    self->ApplyLookout();
  }, CefRefPtr<BrowserWindow>(this), rest, link, page, *start), kLookoutRestMs);
}

void BrowserWindow::ApplyLookout() {
  for (const Tab& tab : tabs_) {
    if (tab.browser_id != lookout_browser_ || !tab.view) continue;
    CefRefPtr<CefBrowser> browser = tab.view->GetBrowser();
    CefRefPtr<CefFrame> frame = browser ? browser->GetMainFrame() : nullptr;
    // Only into the page the plan was made for.
    if (!frame || frame->GetURL().ToString() != lookout_page_) return;
    frame->ExecuteJavaScript(core::LookoutScript(lookout_plan_, LookoutAttribute()), lookout_page_, 0);
    return;
  }
}

void BrowserWindow::LookoutPress() {
  // As the Mac's LookoutLinks.press: the link the pointer rests on, in the page under it.
  if (lookout_hovered_.empty() || !lookout_browser_) return;
  const Tab* tab = nullptr;
  for (const Tab& t : tabs_) {
    if (t.browser_id == lookout_browser_ && t.view && t.view->IsVisible()) tab = &t;
  }
  CefRefPtr<CefBrowser> browser = tab ? tab->view->GetBrowser() : nullptr;
  CefRefPtr<CefFrame> frame = browser ? browser->GetMainFrame() : nullptr;
  if (!frame || frame->GetURL().ToString() != lookout_page_) return;
  const PCState pc = CurrentPCState();
  const std::optional<core::LookoutStart> start = core::LookoutPress(
      lookout_page_, lookout_hovered_, core::LookoutPC{incognito_, pc.battery_saver, pc.metered, pc.memory_load});
  if (!start) return;
  const std::string plan = core::LookoutPlanWith(lookout_plan_, start->kind, lookout_hovered_, start->limit);
  if (plan == lookout_plan_) return;
  lookout_plan_ = plan;
  CHECK_TRACE("lookout: press " << start->kind << " " << lookout_hovered_.substr(0, 80));
  ApplyLookout();
}

namespace {
constexpr int kAheadLifetimeMs = 30000;  // LookoutAhead.lifetime
constexpr int kAheadCloseGraceMs = 1000;  // LookoutAhead.closeGrace

// Two addresses for the same page: only the fragment, or a missing path, differs.
bool SamePage(std::string a, std::string b) {
  for (std::string* s : {&a, &b}) {
    *s = s->substr(0, s->find('#'));
    const size_t host = s->find("://");
    if (host != std::string::npos && s->find('/', host + 3) == std::string::npos) *s += '/';
  }
  return a == b;
}
}  // namespace

void BrowserWindow::LookoutTopRow() {
  // Only for a new tab, as on the Mac: an address for the page on screen loads there.
  const Tab* tab = ShownTab();
  const bool new_tab = tab && core::IsStartPage(tab->url) && !incognito_ && address_ && address_->HasFocus();
  if (!new_tab || bar_rows_.empty()) {
    LookoutAheadWant(std::string(), 0);
    return;
  }
  const core::BarRow& top = bar_rows_[0];
  const PCState pc = CurrentPCState();
  const std::optional<core::LookoutAheadPage> page = core::LookoutAhead(
      core::Trim(bar_typed_), top.kind, top.url, core::LookoutPC{incognito_, pc.battery_saver, pc.metered, pc.memory_load});
  LookoutAheadWant(page ? page->url : std::string(), page ? page->delay_ms : 0);
}

void BrowserWindow::LookoutAheadWant(const std::string& url, int delay_ms) {
  if (!url.empty() && ahead_ && SamePage(ahead_->url, url)) {
    ++ahead_serial_;  // what waited is no longer wanted
    ahead_pending_.clear();
    return;
  }
  if (!url.empty() && SamePage(ahead_pending_, url)) return;
  const int serial = ++ahead_serial_;
  ahead_pending_ = url;
  if (url.empty()) {
    // The bar closed: Enter's tab asks for the page a moment later.
    if (!ahead_) return;
    CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, int serial) {
      if (self->ahead_serial_ == serial) self->DropAhead();
    }, CefRefPtr<BrowserWindow>(this), serial), kAheadCloseGraceMs);
    return;
  }
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, int serial, std::string url) {
    if (self->ahead_serial_ != serial) return;
    self->ahead_pending_.clear();
    self->LoadAhead(url);
  }, CefRefPtr<BrowserWindow>(this), serial, url), delay_ms);
}

void BrowserWindow::LoadAhead(const std::string& url) {
  DropAhead();
  if (!content_) return;
  CefBrowserSettings settings;
  Ahead ahead;
  ahead.url = url;
  ahead.address = url;
  ahead.view = CefBrowserView::CreateBrowserView(this, FirstLoad(url), settings, nullptr, SpaceContext(), this);
  ahead.view->SetVisible(false);
  ahead_ = ahead;
  content_->AddChildView(ahead_->view);
  if (CefRefPtr<CefBrowser> browser = ahead_->view->GetBrowser()) {
    ahead_->browser_id = browser->GetIdentifier();
    browser->GetHost()->SetAudioMuted(true);
  }
  ++ahead_made_;
  CHECK_TRACE("lookout ahead: loading " << url.substr(0, 80));
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, CefRefPtr<CefBrowserView> view) {
    if (self->ahead_ && self->ahead_->view && self->ahead_->view->IsSame(view)) {
      CHECK_TRACE_OF(self, "lookout ahead: not taken in time");
      self->DropAhead();
    }
  }, CefRefPtr<BrowserWindow>(this), ahead_->view), kAheadLifetimeMs);
}

void BrowserWindow::DropAhead() {
  if (!ahead_) return;
  Ahead gone = *ahead_;
  ahead_.reset();
  CefRefPtr<CefBrowser> browser = gone.view ? gone.view->GetBrowser() : nullptr;
  if (browser) {
    // Its view goes once the engine has closed the page (OnBeforeClose).
    retiring_.emplace_back(browser->GetIdentifier(), gone.view);
    browser->GetHost()->CloseBrowser(true);
  } else if (content_ && gone.view) {
    content_->RemoveChildView(gone.view);
  }
}

bool BrowserWindow::TakeAhead(const std::string& url) {
  Tab* tab = ShownTab();
  if (!ahead_ || !ahead_->browser_id || !tab || !tab->view || !core::IsStartPage(tab->url) || tab->split ||
      !SamePage(ahead_->url, url)) {
    return false;
  }
  CefRefPtr<CefBrowser> page = ahead_->view->GetBrowser();
  CefRefPtr<CefBrowser> start = tab->view->GetBrowser();
  if (!page || !start) return false;
  Ahead taken = *ahead_;
  ahead_.reset();
  ++ahead_serial_;
  ahead_pending_.clear();
  ++ahead_taken_;
  // The start page goes as a page of a space left does; its tab keeps its place.
  tab->view->SetVisible(false);
  retiring_.emplace_back(start->GetIdentifier(), tab->view);
  tab->view = taken.view;
  tab->browser_id = taken.browser_id;
  tab->url = taken.address;
  tab->title = taken.title;
  tab->loading = taken.loading;
  page->GetHost()->SetAudioMuted(tab->muted);
  start->GetHost()->CloseBrowser(true);
  const int id = tab->id;
  CHECK_TRACE("lookout ahead: taken " << taken.address.substr(0, 80) << (taken.loading ? ", loading" : ", loaded"));
  ShowTab(id);
  RefreshTabRow(*FindTab(id));
  ShowAddress(taken.address);
  SaveTabs();
  // What its load would have done in a tab, now that it is one.
  if (!taken.loading && taken.status) {
    if (taken.status < 400) core::RecordVisit(taken.address, taken.title);
    if (!check_file_.empty() && !core::IsBuiltInPage(taken.address)) {
      FinishCheck("loaded " + std::to_string(taken.status) + " " + taken.address);
    }
  }
  return true;
}

void BrowserWindow::ToggleThirdPartiesSite() {
  const Tab* tab = ShownTab();
  if (!tab || tab->url.empty() || core::IsBuiltInPage(tab->url)) return;
  if (!core::ChangeSetting("thirdPartiesSite", tab->url)) {
    CHECK_TRACE("page first: no site");
    return;
  }
  const bool on = core::ThirdPartiesWaitOn(tab->url);
  CHECK_TRACE("page first: " << (on ? "on" : "off"));
  ShowNotice(on ? "Embeds wait on this site" : "Embeds load at once on this site");
  // As the Mac's site menu says, it takes the page loading again.
  if (CefRefPtr<CefBrowser> browser = ShownBrowser()) {
    ApplyPageFilter(browser, tab->url, true);
    browser->Reload();
  }
}

void BrowserWindow::ToggleKeepActiveSite() {
  const Tab* tab = ShownTab();
  if (!tab || tab->url.empty() || core::IsBuiltInPage(tab->url)) return;
  if (!core::ChangeSetting("keepActiveSite", tab->url)) {
    CHECK_TRACE("keep active: no site");
    return;
  }
  const bool on = core::KeepsActive(tab->url);
  CHECK_TRACE("keep active: " << (on ? "on" : "off") << " for " << core::HostOf(tab->url));
  ShowNotice(on ? "Tabs on this site stay in memory" : "Tabs on this site can sleep");
}

// ---- Sleeping tabs --------------------------------------------------------------

namespace {

constexpr char kSleepMark[] = "argo-sleep-";

// What a pinch's lines begin with: only Argo's own world knows it, so a page can't say it was pinched.
const std::string& PinchMark() {
  static const std::string mark = [] {
    std::random_device random;
    return "argo-pinch-" + std::to_string(random()) + "-" + std::to_string(random()) + ":";
  }();
  return mark;
}

// The same for a video ad's Skip button, which asks for a real press.
const std::string& SkipMark() {
  static const std::string mark = [] {
    std::random_device random;
    return "argo-skip-" + std::to_string(random()) + "-" + std::to_string(random()) + ":";
  }();
  return mark;
}

// A page's address and what Back leads to from it, oldest first.
class EntriesBefore : public CefNavigationEntryVisitor {
 public:
  explicit EntriesBefore(std::vector<std::string>* urls) : urls_(urls) {}
  bool Visit(CefRefPtr<CefNavigationEntry> entry, bool current, int index, int total) override {
    if (current) return false;
    if (entry && entry->IsValid()) urls_->push_back(entry->GetURL().ToString());
    return true;
  }

 private:
  std::vector<std::string>* urls_;  // the visits are over before GetNavigationEntries returns
  IMPLEMENT_REFCOUNTING(EntriesBefore);
};

// ARGO_TEST_TAB_SLEEP: the seconds out of sight a website check waits, below 0 for none.
double TestSleepAfter(bool checking) {
  const char* text = checking ? std::getenv("ARGO_TEST_TAB_SLEEP") : nullptr;
  return text && *text ? std::atof(text) : -1;
}

}  // namespace

// static
void BrowserWindow::SleepTabsLater(bool checking) {
  // TabSleepPolicy.passInterval; the website check looks more often.
  const int wait_ms = TestSleepAfter(checking) >= 0 ? 2000 : 60 * 1000;
  CefPostDelayedTask(TID_UI, base::BindOnce([](bool checking) {
    if (g_quitting) return;
    SleepTabs(checking);
    SleepTabsLater(checking);
  }, checking), wait_ms);
}

// static
void BrowserWindow::SleepTabs(bool checking) {
  static std::optional<std::chrono::steady_clock::time_point> last_sweep;
  const auto now = std::chrono::steady_clock::now();
  const auto seconds = [now](std::chrono::steady_clock::time_point then) {
    return std::chrono::duration<double>(now - then).count();
  };
  std::vector<core::SleepPage> pages;
  std::vector<std::pair<BrowserWindow*, int>> places;
  for (BrowserWindow* window : OpenWindows()) {
    // An incognito window's pages hold what nothing else keeps.
    if (window->incognito_ || window->window_closing_) continue;
    auto add = [&](std::vector<Tab>& tabs, bool parked) {
      for (Tab& tab : tabs) {
        CefRefPtr<CefBrowser> browser = tab.view && !tab.unloading ? tab.view->GetBrowser() : nullptr;
        if (!browser) continue;
        const bool visible = !parked && (tab.id == window->shown_ || tab.view->IsVisible());
        core::SleepPage page;
        page.url = tab.url;
        if (visible) {
          tab.hidden_since.reset();
        } else {
          if (!tab.last_shown && !tab.hidden_since) tab.hidden_since = now;
          page.hidden = seconds(tab.last_shown ? *tab.last_shown : *tab.hidden_since);
        }
        auto flag = [&page](bool on, const char* name) {
          if (on) page.flags += (page.flags.empty() ? "" : ",") + std::string(name);
        };
        flag(browser->IsLoading(), "loading");
        flag(tab.capturing, "capturing");
        flag(browser->GetHost()->HasDevTools(), "devTools");
        flag(tab.split != 0, "split");
        flag(window->PeekOver(tab.id) != nullptr, "peek");
        flag(tab.sleep_after && *tab.sleep_after > now, "waiting");
        pages.push_back(std::move(page));
        places.push_back({window, tab.id});
      }
    };
    add(window->tabs_, false);
    for (auto& [space, parked] : window->parked_) add(parked.tabs, true);
  }
  const core::SleepPass pass = core::TabSleepPass(pages, CurrentPCState().memory_load,
                                                  last_sweep ? seconds(*last_sweep) : -1, TestSleepAfter(checking));
  if (pass.swept) last_sweep = now;
  for (const core::SleepPass::Asked& asked : pass.asked) {
    places[asked.index].first->AskToSleep(places[asked.index].second, asked.reason);
  }
}

BrowserWindow::Tab* BrowserWindow::FindHeldTab(int id) {
  if (Tab* tab = FindTab(id)) return tab;
  for (auto& [space, parked] : parked_) {
    for (Tab& tab : parked.tabs) {
      if (tab.id == id) return &tab;
    }
  }
  return nullptr;
}

void BrowserWindow::AskToSleep(int id, const std::string& reason) {
  Tab* tab = FindHeldTab(id);
  CefRefPtr<CefBrowser> browser = tab && tab->view ? tab->view->GetBrowser() : nullptr;
  if (!browser) return;
  for (const auto& [mark, probe] : sleep_probes_) {
    if (probe.browser_id == browser->GetIdentifier()) return;  // still being asked
  }
  std::vector<CefString> frame_ids;
  browser->GetFrameIdentifiers(frame_ids);
  // Only the frames still there owe an answer.
  std::vector<CefRefPtr<CefFrame>> frames;
  for (const CefString& frame_id : frame_ids) {
    if (CefRefPtr<CefFrame> frame = browser->GetFrameByIdentifier(frame_id); frame && frame->IsValid()) frames.push_back(frame);
  }
  static std::mt19937_64 random{std::random_device{}()};
  const std::string mark = kSleepMark + std::to_string(random()) + ":";
  SleepProbe& probe = sleep_probes_[mark];
  probe.tab = id;
  probe.browser_id = browser->GetIdentifier();
  probe.url = tab->url;
  probe.reason = reason;
  probe.left = static_cast<int>(frames.size()) + 1;
  for (size_t n = 0; n < frames.size(); ++n) {
    frames[n]->ExecuteJavaScript(core::TabSleepProbe(mark, static_cast<int>(n)), "argo-sleep", 0);
  }
  CHECK_TRACE("tab sleep asks " << tab->url.substr(0, 80) << ": " << frames.size() << " of " << frame_ids.size()
                                << " frames");
  // A call with the camera and microphone off, which only the engine knows of.
  CefRefPtr<BrowserWindow> self(this);
  SendDevTools(browser, "Performance.enable", CefDictionaryValue::Create(), [self, browser, mark](CefRefPtr<CefDictionaryValue>) {
    self->SendDevTools(browser, "Performance.getMetrics", CefDictionaryValue::Create(),
                       [self, browser, mark](CefRefPtr<CefDictionaryValue> answer) {
      std::string json;
      if (answer) {
        CefRefPtr<CefValue> value = CefValue::Create();
        value->SetDictionary(answer);
        json = CefWriteJSON(value, JSON_WRITER_DEFAULT).ToString();
      }
      browser->GetHost()->ExecuteDevToolsMethod(0, "Performance.disable", nullptr);
      auto it = self->sleep_probes_.find(mark);
      if (it == self->sleep_probes_.end()) return;
      CHECK_TRACE_OF(self, "tab sleep: the engine answered, " << json.size() << " bytes");
      if (it->second.refusal.empty()) it->second.refusal = core::TabSleepRefusal(json);
      --it->second.left;
      self->SleepAnswered(mark);
    });
  });
  // A page that doesn't answer stays awake.
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, std::string mark) {
    auto it = self->sleep_probes_.find(mark);
    if (it == self->sleep_probes_.end()) return;
    CHECK_TRACE_OF(self, "tab sleep: " << it->second.left << " answers missing");
    if (it->second.refusal.empty()) it->second.refusal = "no reply";
    it->second.left = 0;
    self->SleepAnswered(mark);
  }, self, mark), 4000);
}

bool BrowserWindow::OnConsoleMessage(CefRefPtr<CefBrowser> browser, cef_log_severity_t level, const CefString& message,
                                     const CefString& source, int line) {
  const std::string text = message.ToString();
  if (PinchSaid(browser, text) || SkipSaid(browser, text)) return true;
  if (text.rfind(kSleepMark, 0) != 0) return false;
  const size_t colon = text.find(':');
  if (colon == std::string::npos) return false;
  const std::string mark = text.substr(0, colon + 1);
  auto it = sleep_probes_.find(mark);
  if (it == sleep_probes_.end() || it->second.browser_id != browser->GetIdentifier()) return false;
  // "0\ttyped\t240": the frame, why it stays awake, how far down it is.
  std::istringstream in(text.substr(colon + 1));
  std::string frame, why, scroll;
  std::getline(in, frame, '\t');
  std::getline(in, why, '\t');
  std::getline(in, scroll, '\t');
  if (it->second.refusal.empty()) it->second.refusal = why;
  it->second.scroll = (std::max)(it->second.scroll, std::atoi(scroll.c_str()));
  --it->second.left;
  CHECK_TRACE("tab sleep: frame " << frame << " answered '" << why << "'");
  // Outside the engine's call: the page may close now.
  CefPostTask(TID_UI, base::BindOnce(&BrowserWindow::SleepAnswered, CefRefPtr<BrowserWindow>(this), mark));
  return true;
}

bool BrowserWindow::PinchSaid(CefRefPtr<CefBrowser> browser, const std::string& text) {
  const std::string& mark = PinchMark();
  if (text.rfind(mark, 0) != 0) return false;
  const std::string what = text.substr(mark.size());
  if (what == "start") pinch_with_key_ = ControlHeld();
  if (what == "in" && !pinch_with_key_ && !ControlHeld()) {
    CefPostTask(TID_UI, base::BindOnce(&BrowserWindow::SummarizePinched, CefRefPtr<BrowserWindow>(this), browser->GetIdentifier()));
  }
  return true;
}

// A video ad's Skip button is up and takes only a real press (VideoAdSkipper): the engine gives it one, in the page alone,
// without moving the pointer.
bool BrowserWindow::SkipSaid(CefRefPtr<CefBrowser> browser, const std::string& text) {
  const std::string& mark = SkipMark();
  if (text.rfind(mark, 0) != 0) return false;
  const std::optional<std::pair<int, int>> at = core::SkipSpot(text.substr(mark.size()));
  if (!at) return true;
  CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, CefRefPtr<CefBrowser> page, int x, int y) {
    if (self->window_closing_ || !page->IsValid()) return;
    for (const char* type : {"mousePressed", "mouseReleased"}) {
      CefRefPtr<CefDictionaryValue> params = CefDictionaryValue::Create();
      params->SetString("type", type);
      params->SetInt("x", x);
      params->SetInt("y", y);
      params->SetString("button", "left");
      params->SetInt("clickCount", 1);
      page->GetHost()->ExecuteDevToolsMethod(0, "Input.dispatchMouseEvent", params);
    }
    CHECK_TRACE_OF(self, "video ad: skip pressed");
  }, CefRefPtr<BrowserWindow>(this), browser, at->first, at->second));
  return true;
}

void BrowserWindow::SummarizePinched(int browser_id) {
  const Tab* tab = FindTabByBrowser(browser_id);
  CefRefPtr<CefBrowser> browser = tab && tab->view && tab->view->IsDrawn() ? tab->view->GetBrowser() : nullptr;
  if (!window_ || window_closing_ || !window_->IsActive() || !browser || browser->IsLoading()) return;
  // Not in a page already made larger or smaller, nor over the bar or Find; and only once it is turned on, as on the Mac.
  if (std::abs(browser->GetHost()->GetZoomLevel()) >= 0.01 || find_visible_ || (bar_ && bar_->IsVisible())) return;
  const std::string url = browser->GetMainFrame()->GetURL().ToString();
  if (!core::AskCanOffer(url, incognito_) ||
      core::Ask(std::string(), url, std::nullopt, incognito_).find("\"state\":\"off\"") != std::string::npos) {
    CHECK_TRACE("pinched: nothing to do");
    return;
  }
  CHECK_TRACE("pinched: summary");
  if (tab->id != shown_) ShowTab(tab->id);  // the other pane of a split
  OpenAskPage(true);
}

void BrowserWindow::SleepAnswered(const std::string& mark) {
  auto it = sleep_probes_.find(mark);
  if (it == sleep_probes_.end() || it->second.left > 0) return;
  const SleepProbe probe = it->second;
  sleep_probes_.erase(it);
  Tab* tab = FindHeldTab(probe.tab);
  // Anything that changed since it was asked: shown again, closing, on another page.
  if (window_closing_ || !tab || !tab->view || tab->unloading || tab->browser_id != probe.browser_id ||
      tab->url != probe.url || tab->view->GetBrowser()->IsLoading() || tab->capturing || tab->split || tab->view->IsVisible()) {
    return;
  }
  if (!probe.refusal.empty()) {
    // Asked again after ten minutes (the Mac's refusalBackoff); a page too busy to answer refused nothing, so the
    // next pass asks it again.
    if (probe.refusal != "no reply") tab->sleep_after = std::chrono::steady_clock::now() + std::chrono::minutes(10);
    LOG(INFO) << "tab sleep keeps " << core::HostOf(tab->url) << " awake: " << probe.refusal;
    CHECK_TRACE("tab sleep keeps " << tab->url.substr(0, 80) << " awake: " << probe.refusal);
    return;
  }
  LOG(INFO) << "tab sleep closes " << core::HostOf(tab->url) << " (" << probe.reason << ")";
  tab->wake_url = tab->url;
  tab->wake_scroll = probe.scroll;
  PutToSleep(*tab);
}

void BrowserWindow::PutToSleep(Tab& tab) {
  CefRefPtr<CefBrowser> browser = tab.view->GetBrowser();
  if (!browser) return;
  std::vector<std::string> before;
  browser->GetHost()->GetNavigationEntries(new EntriesBefore(&before), false);
  for (const std::string& url : before) {
    if (url.rfind("http", 0) == 0) tab.earlier.push_back(url);
  }
  tab.asleep = true;
  tab.unloading = true;  // the tab stays without its page (LetClosedPageGo)
  tab.can_go_forward = false;
  CHECK_TRACE("tab sleeps: " << tab.url.substr(0, 80) << ", " << tab.earlier.size() << " pages back, "
                             << tab.wake_scroll << " down");
  browser->GetHost()->CloseBrowser(true);
}

std::optional<int> BrowserWindow::BackTarget(const Tab& tab) {
  if (!tab.referrer || tab.section != "today" || tab.split || !tab.earlier.empty() || !FindTab(tab.referrer)) return std::nullopt;
  if (CefRefPtr<CefBrowser> browser = tab.view ? tab.view->GetBrowser() : nullptr) {
    std::vector<std::string> before;
    browser->GetHost()->GetNavigationEntries(new EntriesBefore(&before), false);
    // The blank page a tab may start on (FirstLoad) is nothing to go back to.
    if (std::any_of(before.begin(), before.end(), [](const std::string& url) { return url != "about:blank"; })) return std::nullopt;
  }
  return tab.referrer;
}

void BrowserWindow::GoBack(CefRefPtr<CefBrowser> browser) {
  Tab* tab = FindTab(browser);
  if (const std::optional<int> target = tab ? BackTarget(*tab) : std::nullopt) {
    const int id = tab->id;
    CHECK_TRACE("back to the tab it came from");
    ShowTab(*target);
    CloseTab(id);
    return;
  }
  if (browser->CanGoBack() || !tab || tab->earlier.empty()) {
    browser->GoBack();
    return;
  }
  GoToEarlier(browser, 0);
}

void BrowserWindow::GoToEarlier(CefRefPtr<CefBrowser> browser, size_t index) {
  Tab* tab = FindTab(browser);
  if (!tab || index >= tab->earlier.size()) return;
  const std::string url = tab->earlier[tab->earlier.size() - 1 - index];
  if (browser->CanGoBack()) {
    // Pages since the sleep lie between: it opens after them, and Back leads through them all still.
    browser->GetMainFrame()->LoadURL(url);
    return;
  }
  // Back past where the tab slept: the page it led to takes this one's place, so the next Back goes on from there.
  tab->earlier.resize(tab->earlier.size() - 1 - index);
  CefRefPtr<CefValue> quoted = CefValue::Create();
  quoted->SetString(url);
  CHECK_TRACE("back past its sleep: " << url.substr(0, 80));
  browser->GetMainFrame()->ExecuteJavaScript("location.replace(" + CefWriteJSON(quoted, JSON_WRITER_DEFAULT).ToString() + ")",
                                             tab->url, 0);
}

void BrowserWindow::OnMediaAccessChange(CefRefPtr<CefBrowser> browser, bool has_video_access, bool has_audio_access) {
  if (Tab* tab = FindTab(browser)) {
    tab->capturing = has_video_access || has_audio_access;
    const char* what = has_video_access && has_audio_access ? "Using the camera and the microphone"
                       : has_video_access                   ? "Using the camera"
                                                            : "Using the microphone";
    tab->recording->SetTooltipText(what);
    tab->recording->SetAccessibleName(what);
    RefreshTabRow(*tab);
    return;
  }
  for (auto& [space, parked] : parked_) {
    for (Tab& tab : parked.tabs) {
      if (tab.browser_id == browser->GetIdentifier()) tab.capturing = has_video_access || has_audio_access;
    }
  }
}

// ---- Page Lens ----------------------------------------------------------------

namespace {
constexpr int kLensRefreshMs = 120;
}  // namespace

void BrowserWindow::TogglePageLens() {
  if (lens_) {
    const bool same = lens_->tab == shown_;
    ClosePageLens(true);
    if (same) return;
  }
  Tab* tab = ShownTab();
  CefRefPtr<CefBrowser> browser = ShownBrowser();
  const bool is_private = incognito_ || stronghold_;
  if (!tab || !tab->view || !browser || !window_ || tab->loading || !core::PageLensAllows(tab->url, is_private)) {
    CHECK_TRACE("page lens: unavailable");
    ShowNotice("Page Lens is unavailable on this page");
    return;
  }
  const CefRect page = tab->view->GetBounds();
  const std::optional<core::LensRect> rect = core::PageLensPlace(page.width / 2.0, page.height / 2.0, page.width, page.height);
  if (!rect || rect->width < 48 || rect->height < 36) {
    CHECK_TRACE("page lens: the page is too small");
    ShowNotice("Page Lens is unavailable on this page");
    return;
  }
  std::string mark = "argolens";
  for (char c : NewItemId()) {
    if (std::isalnum(static_cast<unsigned char>(c))) mark += c;
  }
  const int serial = ++lens_serial_;
  Lens lens;
  lens.tab = tab->id;
  lens.url = tab->url;
  lens.rect = *rect;
  lens.serial = serial;
  CefRefPtr<BrowserWindow> self(this);
  lens.page = new LensPage(
      mark, [self, serial](const std::string& line) { self->LensSaid(serial, line); },
      [self, serial]() {
        if (!self->lens_ || self->lens_->serial != serial) return;
        self->lens_->loaded = true;
        self->LensSample();
      });
  const std::string html = core::PageLensPage(static_cast<int>(rect->width), static_cast<int>(rect->height), mark);
  CefBrowserSettings settings;
  settings.background_color = CefColorSetARGB(255, 255, 255, 255);
  lens.view = CefBrowserView::CreateBrowserView(lens.page, "data:text/html;charset=utf-8," + CefURIEncode(html, false).ToString(),
                                                settings, nullptr, nullptr, lens.page);
  // Not activatable: the keys stay with the window, which hands the arrows and Escape to the lens (LensTakesKey).
  lens.overlay = window_->AddOverlayView(lens.view, CEF_DOCKING_MODE_CUSTOM, false);
  lens_ = std::move(lens);
  PlaceLens(*rect);
  lens_->overlay->SetVisible(true);
  tab->view->RequestFocus();
  // The metrics script runs in a world of Argo's own in the top frame, which the page can't see or reach.
  SendDevTools(browser, "Page.getFrameTree", CefDictionaryValue::Create(), [self, browser, serial](CefRefPtr<CefDictionaryValue> tree) {
    CefRefPtr<CefDictionaryValue> frame_tree = tree ? tree->GetDictionary("frameTree") : nullptr;
    CefRefPtr<CefDictionaryValue> frame = frame_tree ? frame_tree->GetDictionary("frame") : nullptr;
    if (!frame || !self->lens_ || self->lens_->serial != serial) return;
    CefRefPtr<CefDictionaryValue> world = CefDictionaryValue::Create();
    world->SetString("frameId", frame->GetString("id"));
    world->SetString("worldName", "argo-lens");
    self->SendDevTools(browser, "Page.createIsolatedWorld", world, [self, serial](CefRefPtr<CefDictionaryValue> made) {
      if (!self->lens_ || self->lens_->serial != serial) return;
      if (!made || made->GetType("executionContextId") != VTYPE_INT) {
        self->ClosePageLens(false);
        return;
      }
      self->lens_->world = made->GetInt("executionContextId");
      self->LensSample();
    });
  });
  CHECK_TRACE("page lens: open at " << static_cast<int>(rect->x + rect->width / 2) << ","
                                    << static_cast<int>(rect->y + rect->height / 2));
  LensTick(serial);
}

bool BrowserWindow::LensValid() {
  if (!lens_ || !window_) return false;
  const Tab* tab = ShownTab();
  return tab && tab->id == lens_->tab && tab->url == lens_->url && tab->view && tab->view->IsDrawn() &&
         (window_->IsActive() || checking_);
}

void BrowserWindow::PlaceLens(const core::LensRect& rect) {
  const Tab* tab = ShownTab();
  if (!lens_ || !tab || !tab->view) return;
  lens_->rect = rect;
  CefPoint origin(static_cast<int>(rect.x), static_cast<int>(rect.y));
  tab->view->ConvertPointToWindow(origin);
  lens_->overlay->SetBounds(CefRect(origin.x, origin.y, static_cast<int>(rect.width), static_cast<int>(rect.height)));
  LensSample();
}

void BrowserWindow::LensTick(int serial) {
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, int serial) {
    if (!self->lens_ || self->lens_->serial != serial) return;
    if (!self->LensValid()) {
      CHECK_TRACE_OF(self, "page lens: the page changed");
      self->ClosePageLens(false);
      return;
    }
    self->LensSample();
    self->LensTick(serial);
  }, CefRefPtr<BrowserWindow>(this), serial), kLensRefreshMs);
}

void BrowserWindow::LensSample() {
  if (!lens_ || !lens_->loaded || !lens_->world || lens_->in_flight) return;
  const Tab* tab = ShownTab();
  CefRefPtr<CefBrowser> browser = ShownBrowser();
  if (!tab || !tab->view || !browser || tab->id != lens_->tab) return;
  const CefRect page = tab->view->GetBounds();
  const core::LensRect rect = lens_->rect;
  const int serial = lens_->serial;
  const double backing = window_ ? window_->GetDisplay()->GetDeviceScaleFactor() : 1.0;
  lens_->in_flight = true;
  CefRefPtr<CefDictionaryValue> params = CefDictionaryValue::Create();
  params->SetString("expression", core::PageLensMetricsScript());
  params->SetInt("contextId", lens_->world);
  params->SetBool("returnByValue", true);
  CefRefPtr<BrowserWindow> self(this);
  SendDevTools(browser, "Runtime.evaluate", params,
               [self, browser, serial, rect, page, backing](CefRefPtr<CefDictionaryValue> answer) {
    if (!self->lens_ || self->lens_->serial != serial) return;
    CefRefPtr<CefDictionaryValue> inner = answer ? answer->GetDictionary("result") : nullptr;
    std::string metrics = "null";
    if (inner && inner->GetType("value") == VTYPE_LIST) {
      CefRefPtr<CefValue> value = inner->GetValue("value");
      metrics = CefWriteJSON(value, JSON_WRITER_DEFAULT).ToString();
    }
    const std::optional<core::LensCapture> capture = core::PageLensCapture(rect, page.width, page.height, metrics, backing);
    if (!capture) {
      // A password field, a focused field or a plug-in: the Mac's lens closes on them.
      CHECK_TRACE_OF(self, "page lens: the page declined");
      self->ClosePageLens(true);
      return;
    }
    CefRefPtr<CefDictionaryValue> clip = CefDictionaryValue::Create();
    clip->SetDouble("x", capture->clip.x);
    clip->SetDouble("y", capture->clip.y);
    clip->SetDouble("width", capture->clip.width);
    clip->SetDouble("height", capture->clip.height);
    clip->SetDouble("scale", capture->scale);
    CefRefPtr<CefDictionaryValue> shot = CefDictionaryValue::Create();
    shot->SetString("format", "png");
    shot->SetBool("fromSurface", true);
    shot->SetBool("captureBeyondViewport", false);
    shot->SetBool("optimizeForSpeed", true);
    shot->SetDictionary("clip", clip);
    const core::LensRect sample = capture->sample;
    self->SendDevTools(browser, "Page.captureScreenshot", shot, [self, serial, sample](CefRefPtr<CefDictionaryValue> png) {
      if (!self->lens_ || self->lens_->serial != serial) return;
      self->lens_->in_flight = false;
      if (!png || png->GetType("data") != VTYPE_STRING) return;
      const std::string data = png->GetString("data").ToString();
      if (data.empty() || data.size() > 4000000) return;
      CefRefPtr<CefBrowser> lens = self->lens_->view ? self->lens_->view->GetBrowser() : nullptr;
      if (!lens) return;
      // The lens may have moved since: the picture is placed by the rect it was taken for.
      std::ostringstream call;
      call << "argoLens('" << data << "'," << sample.x << ',' << sample.y << ',' << sample.width << ',' << sample.height
           << ',' << self->lens_->rect.x << ',' << self->lens_->rect.y << ')';
      lens->GetMainFrame()->ExecuteJavaScript(call.str(), "", 0);
    });
  });
}

void BrowserWindow::LensSaid(int serial, const std::string& line) {
  if (!lens_ || lens_->serial != serial) return;
  const Tab* tab = ShownTab();
  if (!tab || !tab->view) return;
  const CefRect page = tab->view->GetBounds();
  if (line == "drawn") {
    if (!lens_->ready) {
      lens_->ready = true;
      CHECK_TRACE("page lens: ready center " << static_cast<int>(lens_->rect.x + lens_->rect.width / 2) << ","
                                             << static_cast<int>(lens_->rect.y + lens_->rect.height / 2));
    }
  } else if (line == "close") {
    ClosePageLens(true);
  } else if (line.rfind("move ", 0) == 0) {
    double dx = 0, dy = 0;
    std::istringstream in(line.substr(5));
    if (!(in >> dx >> dy)) return;
    const core::LensRect& r = lens_->rect;
    if (const std::optional<core::LensRect> moved =
            core::PageLensPlace(r.x + r.width / 2 + dx, r.y + r.height / 2 + dy, page.width, page.height)) {
      PlaceLens(*moved);
    }
  } else if (line.rfind("key ", 0) == 0) {
    std::istringstream in(line.substr(4));
    std::string key, shift;
    in >> key >> shift;
    if (const std::optional<core::LensRect> moved = core::PageLensKey(lens_->rect, key, shift == "shift", page.width, page.height)) {
      PlaceLens(*moved);
      CHECK_TRACE("page lens: moved to " << static_cast<int>(moved->x + moved->width / 2) << ","
                                         << static_cast<int>(moved->y + moved->height / 2));
    }
  }
}

bool BrowserWindow::LensTakesKey(const CefKeyEvent& event) {
  if (!lens_ || event.type != KEYEVENT_RAWKEYDOWN) return false;
  const bool ctrl = event.modifiers & EVENTFLAG_CONTROL_DOWN;
  const bool alt = event.modifiers & EVENTFLAG_ALT_DOWN;
  if (ctrl || alt) return false;
  const int serial = lens_->serial;
  if (event.windows_key_code == 0x1B) {
    LensSaid(serial, "close");
    return true;
  }
 const std::string key = LensKeyName(event.windows_key_code);
  if (key.empty()) return false;
  CHECK_TRACE("page lens: key " << key);
  LensSaid(serial, "key " + key + ((event.modifiers & EVENTFLAG_SHIFT_DOWN) ? " shift" : ""));
  return true;
}

void BrowserWindow::ClosePageLens(bool refocus) {
  if (!lens_) return;
  Lens lens = std::move(*lens_);
  lens_.reset();
  if (lens.page) lens.page->Detach();
  if (lens.overlay) lens.overlay->Destroy();
  if (lens.view) {
    if (CefRefPtr<CefBrowser> browser = lens.view->GetBrowser()) browser->GetHost()->CloseBrowser(true);
  }
  CHECK_TRACE("page lens: closed");
  if (refocus) {
    if (const Tab* tab = ShownTab(); tab && tab->view) tab->view->RequestFocus();
  }
}

// ---- The page's menu, its links and its icon ----------------------------------

void BrowserWindow::OpenLink(const std::string& url, bool front, int source) {
  if (front) {
    OpenTab(url);
    if (Tab* tab = FindTab(shown_)) {
      tab->referrer = source;
      RefreshToolbar();
    }
    return;
  }
  CefBrowserSettings settings;
  const int id = AddTab(CefBrowserView::CreateBrowserView(this, FirstLoad(url), settings, nullptr, SpaceContext(), this));
  FindTab(id)->url = url;
  FindTab(id)->referrer = source;
  if (source && core::SettingOn("backgroundTabsBelowCurrent")) PlaceBelow(id, source);
  RefreshTabRow(*FindTab(id));
  SaveTabs();
  CHECK_TRACE("link opened behind: " << url.substr(0, 80));
  TabOpenedBehind(id);
}

void BrowserWindow::PlaceBelow(int id, int source) {
  const Tab* from = FindTab(source);
  if (!from || from->section != "today") return;
  // A split's pane: below the split, never in it.
  int after = from->split ? PanesOf(from->split).back() : source;
  const int group = from->split ? 0 : from->group;
  auto at = std::find_if(tabs_.begin(), tabs_.end(), [&](const Tab& t) { return t.id == after; });
  while (at != tabs_.end() && ++at != tabs_.end() && at->referrer == source && at->group == group && !at->split && at->id != id) {
    after = at->id;
  }
  PlaceTabAfter(id, after);
  FindTab(id)->group = group;
  RebuildTabRows();
  Relayout();
  const auto place = [&](int tab) { return std::find_if(tabs_.begin(), tabs_.end(), [&](const Tab& t) { return t.id == tab; }) - tabs_.begin(); };
  CHECK_TRACE("placed " << place(id) - place(source) << " below its page's tab");
}

void BrowserWindow::TabOpenedBehind(int id) {
  if (sidebar_shown_ || !window_) return;  // its row says it
  tab_toast_.Show(window_, "New tab created", [self = CefRefPtr<BrowserWindow>(this), id] {
    self->tab_toast_.Hide();
    if (self->window_ && self->FindTab(id)) self->ShowTab(id);
  });
  CHECK_TRACE("toast: new tab created");
}

bool BrowserWindow::LinkClicked(CefRefPtr<CefBrowser> browser, const std::string& url, int disposition, bool user_gesture) {
  // 6: with Shift; 3: the page asked for a tab.
  if (user_gesture && PeekTakesLink(browser, url, disposition == 6, disposition == 3)) return true;
  const Tab* from = FindTab(browser);
  const int panes = from && from->split ? static_cast<int>(PanesOf(from->split).size()) : 1;
  // A window of its own space has no splits: its links go as any other's.
  const std::string place = !user_gesture || own_space_ ? std::string()
      : core::LinkPlace(url, disposition, ControlHeld() && AltHeld(), panes, MiddleClickAge());
  if (!place.empty() && from && !IsAhead(browser)) {
    MiddleClickTaken();
    CHECK_TRACE("link with keys: " << place);
    if (place == "little") {
      LittleWindow::Open(url, space_, checking_);
      return true;
    }
    // Outside the engine's call, beside the page it was clicked in.
    CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, int source_tab, std::string link) {
      if (!self->window_ || self->window_closing_ || !self->FindTab(source_tab)) return;
      if (self->shown_ != source_tab) self->ShowTab(source_tab);
      self->AddSplitView(link);
    }, CefRefPtr<BrowserWindow>(this), from->id, url));
    return true;
  }
  const std::string where = core::LinkClick(disposition, user_gesture, own_space_);
  if (where == "page") return false;
  if (where == "nothing" || IsAhead(browser)) return true;
  if (asks_ && asks_->TakesAppLink(browser, url, user_gesture)) return true;
  const Tab* tab = FindTab(browser);
  const int source = tab ? tab->id : 0;
  if (where == "save") {
    browser->GetHost()->StartDownload(url);
  } else if (where == "little") {
    LittleWindow::Open(url, space_, checking_);
  } else {
    // Outside the engine's call: a new tab changes the window under it.
    CefPostTask(TID_UI, base::BindOnce(&BrowserWindow::OpenLink, CefRefPtr<BrowserWindow>(this), url, where == "front", source));
  }
  return true;
}

void BrowserWindow::OnBeforeContextMenu(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                                        CefRefPtr<CefContextMenuParams> params, CefRefPtr<CefMenuModel> model) {
  const Tab* tab = FindTab(browser);
  if (AgentHoldsMenu(browser->GetIdentifier())) {
    model->Clear();
    return;
  }
  core::PageMenuPlace place;
  if (tab) {
    place.shown_tab = tab->id == shown_;
    place.pins = CanPin(*tab);
    place.pinned = tab->section == "pinned";
    place.favorite = tab->section == "favorite";
  }
  FillPageMenu(browser, params, model, own_space_, checking_, tab && (!tab->earlier.empty() || BackTarget(*tab)), place);
}

bool BrowserWindow::OnContextMenuCommand(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                                         CefRefPtr<CefContextMenuParams> params, int command_id, EventFlags event_flags) {
  const std::string item = PageMenuItem(command_id);
  if (item.empty()) return false;
  if (item == "back") {
    GoBack(browser);
    return true;
  }
  if (RunPageMenuItem(item, browser, frame, params, checking_)) return true;
  const std::string link = params->GetLinkUrl().ToString();
  const Tab* from = FindTab(browser);
  const int source = from ? from->id : 0;
  if (item == "linkTab") {
    OpenLink(link, core::LinksOpenInFront(), source);
  } else if (item == "linkSplit") {
    AddSplitView(link);
  } else if (item == "linkLittle") {
    LittleWindow::Open(link, space_, checking_);
  } else if (item == "linkIncognito") {
    OpenIncognito(checking_, link);
  } else if (item == "sourceTab") {
    OpenLink(params->GetSourceUrl().ToString(), core::LinksOpenInFront(), source);
  } else if (item == "imageCopy") {
    CefRefPtr<BrowserWindow> self(this);
    CopyPageImage(browser, params->GetSourceUrl().ToString(), [self](bool copied) {
      CHECK_TRACE_OF(self, "image " << (copied ? "copied" : "not copied"));
      if (self->window_) self->ShowNotice(copied ? "Image copied" : "The image couldn\xE2\x80\x99t be copied");
    });
  } else if (item == "search") {
    OpenLink(core::SearchFor(params->GetSelectionText().ToString()), true, source);
  } else if (item == "savePageAs") {
    SavePageAs();
  } else if (item == "viewSource") {
    OpenLink("view-source:" + params->GetPageUrl().ToString(), true, source);
  } else if (item == "inspect") {
    RunDevTools(browser, DevToolsCommand::kToggle, checking_);
  } else if (source && source == shown_) {
    // One of the window's commands, for the tab on screen: once the menu has gone.
    CefPostTask(TID_UI, base::BindOnce(&BrowserWindow::RunCommand, CefRefPtr<BrowserWindow>(this), item));
  }
  return true;
}

void BrowserWindow::OnFaviconURLChange(CefRefPtr<CefBrowser> browser, const std::vector<CefString>& icon_urls) {
  const Tab* tab = FindTab(browser);
  if (!tab || IsAhead(browser)) return;
  const int id = tab->id;
  const std::string file = core::SiteIconFile(browser->GetMainFrame()->GetURL().ToString());
  if (file.empty()) return;
  CefRefPtr<BrowserWindow> self(this);
  FetchSiteIcon(browser, icon_urls, file, !incognito_, [self, id, file](CefRefPtr<CefImage> icon) {
    const Tab* row = self->FindTab(id);
    // The tab may have gone on to another site since.
    if (!row || core::SiteIconFile(row->url) != file) return;
    row->icon = icon;
    row->icon_file = file;
    self->RefreshTabRow(*row);
    CHECK_TRACE_OF(self, "site icon " << file);
  });
}

// ---- Pop-up blocker ----------------------------------------------------------

bool BrowserWindow::PopupsAllowed(CefRefPtr<CefBrowser> browser, const std::string& page) {
  // settings.json's sites: the engine's own setting allows every pop-up, so they all reach OnBeforePopup.
  return browser && page.rfind("http", 0) == 0 && core::PopupsAllowed(page);
}

bool BrowserWindow::OnBeforePopup(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int popup_id,
                                  const CefString& target_url, const CefString& target_frame_name,
                                  CefLifeSpanHandler::WindowOpenDisposition target_disposition, bool user_gesture,
                                  const CefPopupFeatures& popupFeatures, CefWindowInfo& windowInfo,
                                  CefRefPtr<CefClient>& client, CefBrowserSettings& settings,
                                  CefRefPtr<CefDictionaryValue>& extra_info, bool* no_javascript_access) {
  const std::string url = target_url.ToString();
  // A page loaded ahead of Enter isn't a tab yet: it opens nothing.
  if (IsAhead(browser)) return true;
  const int asked = static_cast<int>(target_disposition);
  if (user_gesture && PeekTakesLink(browser, url, asked == 6, asked == 3)) return true;
  Tab* tab = FindTab(browser);
  // A Peek has no row to hold pop-ups: those without a click stay shut.
  if (!tab) return PeekOf(browser) && !user_gesture;
  const std::string page = browser->GetMainFrame() ? browser->GetMainFrame()->GetURL().ToString() : tab->url;
  if (!core::PopupBlocked(user_gesture, static_cast<int>(target_disposition), PopupsAllowed(browser, page))) {
    // Opened with a click: a pop-up of the same address held back earlier is no longer offered.
    if (core::PopupOpened(tab->popups, url) && tab->id == shown_) RefreshPopupsButton();
    if (!user_gesture) CHECK_TRACE("pop-up let through " << url.substr(0, 80));
    // A link to another app opens no tab for itself.
    return asks_ && asks_->TakesAppLink(browser, url, user_gesture);
  }
  // Only addresses a tab can open are listed (a javascript: or data: pop-up is held back and dropped).
  if (url.rfind("http://", 0) == 0 || url.rfind("https://", 0) == 0) {
    tab->popups.push_back({++next_popup_, url});
  }
  CHECK_TRACE("pop-up blocked " << url.substr(0, 80));
  if (tab->id == shown_) RefreshPopupsButton();
  return true;
}

void BrowserWindow::RefreshPopupsButton() {
  if (!popups_) return;
  const Tab* tab = ShownTab();
  const core::PopupMenu menu = tab ? core::PopupsMenu(tab->popups, tab->url) : core::PopupMenu();
  const bool show = !menu.rows.empty();
  if (show) {
    popups_->SetAccessibleName(menu.button);
    popups_->SetTooltipText(menu.button);
  }
  if (popups_->IsVisible() != show) {
    popups_->SetVisible(show);
    if (sidebar_) sidebar_->Layout();
    if (nav_) nav_->Layout();
  }
}

void BrowserWindow::ShowPopupsMenu() {
  const Tab* tab = ShownTab();
  if (!tab || !window_) return;
  const core::PopupMenu menu = core::PopupsMenu(tab->popups, tab->url);
  CefRefPtr<CefMenuModel> model = CefMenuModel::CreateMenuModel(this);
  popup_menu_.clear();
  // Commands: 1 on for each pop-up, then Open All and Always Allow at the end, as the Mac's menu.
  constexpr int kOpenAll = 1000, kAllow = 1001;
  if (!menu.heading.empty()) {
    model->AddItem(999, menu.heading);
    model->SetEnabled(999, false);
    model->AddSeparator();
  }
  for (const auto& [id, title] : menu.rows) {
    popup_menu_.push_back(id);
    model->AddItem(static_cast<int>(popup_menu_.size()), title);
  }
  if (!menu.open_all.empty()) model->AddItem(kOpenAll, menu.open_all);
  // Always Allow shows for a page with a site even with nothing held back, ticked once it is allowed.
  const std::string allow = menu.allow;
  if (!allow.empty()) {
    model->AddSeparator();
    model->AddCheckItem(kAllow, allow);
    model->SetChecked(kAllow, PopupsAllowed(ShownBrowser(), tab->url));
  }
  if (model->GetCount() == 0) return;
  CefRect bounds = popups_ && popups_->IsVisible() ? popups_->GetBoundsInScreen()
                   : address_                       ? address_->GetBoundsInScreen()
                                                    : CefRect();
  BringOutToolbar();
  CHECK_TRACE("pop-ups menu: " << menu.rows.size() << " to open");
  window_->ShowMenu(model, CefPoint(bounds.x, bounds.y + bounds.height), CEF_MENU_ANCHOR_TOPLEFT);
}

void BrowserWindow::ReadHistory(
    bool forward, std::function<void(CefRefPtr<CefBrowser>, std::vector<core::PageBehind>)> read) {
  const Tab* tab = ShownTab();
  CefRefPtr<CefBrowser> browser = tab && tab->view ? tab->view->GetBrowser() : nullptr;
  if (!browser) return;
  const std::vector<std::string> earlier = tab->earlier;
  SendDevTools(browser, "Page.getNavigationHistory", CefDictionaryValue::Create(),
               [browser, forward, earlier, read](CefRefPtr<CefDictionaryValue> answer) {
                 if (!answer) {
                   LOG(WARNING) << "history menu: the page's history didn't come";
                   return;
                 }
                 CefRefPtr<CefValue> value = CefValue::Create();
                 value->SetDictionary(answer);
                 read(browser, core::PagesBehind(CefWriteJSON(value, JSON_WRITER_DEFAULT).ToString(), forward, earlier));
               });
}

void BrowserWindow::ShowHistoryMenu(bool forward) {
  CefRefPtr<BrowserWindow> self(this);
  ReadHistory(forward, [self, forward](CefRefPtr<CefBrowser> browser, std::vector<core::PageBehind> rows) {
    const CefRefPtr<CefLabelButton> button = forward ? self->forward_ : self->back_;
    if (!self->window_ || !button || self->window_closing_ || rows.empty()) return;
    CefRefPtr<CefMenuModel> model = CefMenuModel::CreateMenuModel(self);
    for (size_t i = 0; i < rows.size(); ++i) {
      // The menu reads "&" as the letter to press for a row; twice is the character.
      std::string title;
      for (const char c : rows[i].title) title += c == '&' ? std::string("&&") : std::string(1, c);
      model->AddItem(kHistoryCommand + static_cast<int>(i), title);
    }
    if (self->checking_) LOG(WARNING) << "check: history menu: " << rows.size() << " pages, " << rows.front().title;
    self->history_menu_ = std::move(rows);
    self->history_browser_ = browser->GetIdentifier();
    const CefRect at = button->GetBoundsInScreen();
    self->window_->ShowMenu(model, CefPoint(at.x, at.y + at.height), CEF_MENU_ANCHOR_TOPLEFT);
  });
}

void BrowserWindow::GoToHistory(const core::PageBehind& row) {
  const Tab* tab = ShownTab();
  CefRefPtr<CefBrowser> browser = tab && tab->view ? tab->view->GetBrowser() : nullptr;
  if (!browser || browser->GetIdentifier() != history_browser_) return;
  CHECK_TRACE("history menu goes to " << row.url.substr(0, 80));
  if (row.id < 0) {
    GoToEarlier(browser, static_cast<size_t>(-1 - row.id));
    return;
  }
  CefRefPtr<CefDictionaryValue> params = CefDictionaryValue::Create();
  params->SetInt("entryId", row.id);
  SendDevTools(browser, "Page.navigateToHistoryEntry", params, [](CefRefPtr<CefDictionaryValue>) {});
}

void BrowserWindow::OpenHistoryPage(bool forward) {
  CefRefPtr<BrowserWindow> self(this);
  ReadHistory(forward, [self](CefRefPtr<CefBrowser>, std::vector<core::PageBehind> rows) {
    if (!self->window_ || self->window_closing_ || rows.empty()) return;
    if (self->checking_) LOG(WARNING) << "check: history page in a new tab: " << rows.front().url.substr(0, 80);
    self->OpenLink(rows.front().url, true, 0);
  });
}

void BrowserWindow::OnButtonStateChanged(CefRefPtr<CefButton> button) {
  if (RepaintRowOf(button)) return;
  const bool toolbar = (back_ && button->IsSame(back_)) || (menu_ && button->IsSame(menu_));
  LetHighlightGo(button, toolbar ? menu_ && button->IsSame(menu_) ? "menu button" : "back button" : "", SidebarColor());
  if (space_panel_ && space_panel_->IsVisible()) {
    for (size_t i = 0; i < symbol_buttons_.size() && i < symbols_.size(); ++i) {
      if (button->IsSame(symbol_buttons_[i])) return PaintChoice(symbol_buttons_[i], symbols_[i].second == icon_text_);
    }
    for (size_t i = 0; i < swatch_buttons_.size(); ++i) {
      if (button->IsSame(swatch_buttons_[i])) return PaintChoice(swatch_buttons_[i], static_cast<int>(i) == chosen_swatch_);
    }
  }
  const bool forward = forward_ && button->IsSame(forward_);
  if (!forward && !(back_ && button->IsSame(back_))) return;
  const int press = ++nav_press_;
  if (button->GetState() != CEF_BUTTON_STATE_PRESSED) return;
  nav_held_ = false;
  // Held as long as Chromium's own Back button waits for its menu.
  constexpr int64_t kHold = 500;
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, bool forward_button, int serial) {
                       if (self->nav_press_ != serial || !self->window_ || self->window_closing_) return;
                       self->nav_held_ = true;
                       self->ShowHistoryMenu(forward_button);
                     }, CefRefPtr<BrowserWindow>(this), forward, press), kHold);
}

void BrowserWindow::ExecuteCommand(CefRefPtr<CefMenuModel> menu_model, int command_id, cef_event_flags_t event_flags) {
  if (SidebarMenuPicked(command_id)) return;
  if (command_id >= kHistoryCommand && command_id < kHistoryCommand + static_cast<int>(history_menu_.size())) {
    GoToHistory(history_menu_[command_id - kHistoryCommand]);
  } else if (command_id == 1000) {
    OpenBlockedPopups(shown_, std::nullopt);
  } else if (command_id == 1001) {
    TogglePopupsSite();
  } else if (command_id >= 1 && command_id <= static_cast<int>(popup_menu_.size())) {
    OpenBlockedPopups(shown_, popup_menu_[command_id - 1]);
  }
}

void BrowserWindow::MenuWillShow(CefRefPtr<CefMenuModel> menu_model) {
  CHECK_TRACE((menu_model->IsSubMenu() ? "submenu" : "menu") << " shows, " << menu_model->GetCount() << " rows");
  if (!menu_model->IsSubMenu()) native_menu_open_ = true;
}

void BrowserWindow::MenuClosed(CefRefPtr<CefMenuModel> menu_model) {
  CHECK_TRACE((menu_model->IsSubMenu() ? "submenu" : "menu") << " closed");
  if (!menu_model->IsSubMenu()) native_menu_open_ = false;
  // popup_menu_ stays: the engine can report the pick after the menu has closed.
}

void BrowserWindow::OpenBlockedPopups(int tab_id, std::optional<int> popup) {
  Tab* tab = FindTab(tab_id);
  if (!tab || tab->popups.empty()) {
    CHECK_TRACE("pop-ups: none to open");
    AlertSound();
    return;
  }
  // Copied out: adding tabs moves the tabs.
  const std::vector<std::string> urls = core::OpenPopups(tab->popups, popup);
  RefreshPopupsButton();
  // Each opens as a tab, as a link from the page opens; the first one is shown.
  std::optional<int> first;
  for (const std::string& url : urls) {
    CefBrowserSettings settings;
    const int id = AddTab(CefBrowserView::CreateBrowserView(this, FirstLoad(url), settings, nullptr, SpaceContext(), this));
    FindTab(id)->url = url;
    if (!first) first = id;
  }
  CHECK_TRACE("pop-ups: opened " << urls.size());
  if (first) ShowTab(*first);
  SaveTabs();
}

void BrowserWindow::TogglePopupsSite() {
  const Tab* tab = ShownTab();
  if (!tab || tab->url.rfind("http", 0) != 0 || core::IsBuiltInPage(tab->url) ||
      !core::ChangeSetting("popupsSite", tab->url)) {
    CHECK_TRACE("pop-ups: not a website");
    AlertSound();
    return;
  }
  const bool allowed = core::PopupsAllowed(tab->url);
  CHECK_TRACE("pop-ups " << (allowed ? "always allowed on " : "blocked again on ") << core::OriginOf(tab->url));
  ShowNotice(allowed ? "Pop-ups always allowed on this site" : "Pop-ups blocked on this site again");
}

void BrowserWindow::ToggleDeveloperMode() {
  const Tab* tab = ShownTab();
  if (!tab || !core::ChangeSetting("developerSite", tab->url)) {
    CHECK_TRACE("developer mode: not a website");
    AlertSound();
    return;
  }
  const std::string subtitle = core::DeveloperSubtitle(tab->url);
  CHECK_TRACE("developer mode " << (subtitle.empty() ? "off" : "on: " + subtitle));
  ShowNotice(subtitle.empty() ? "Developer Mode off for this site" : "Developer Mode on for this site");
  // Every tab on the site, in every window, shows the line or loses it.
  for (BrowserWindow* window : OpenWindows()) {
    for (const Tab& t : window->tabs_) window->RefreshTabRow(t);
  }
}

void BrowserWindow::JoinMeeting() {
  std::vector<core::MeetingCalendar> calendars = core::MeetingCalendars(incognito_ ? std::string() : space_);
  // The website check's calendar: a page of its own server with a stand-in for Google's signed-in client.
  if (checking_) {
    if (const char* test = std::getenv("ARGO_TEST_CALENDAR"); test && *test) calendars = {{space_, test}};
  }
  if (calendars.empty()) {
    CHECK_TRACE("join meeting: no calendar");
    ShowNotice("Pin Google Calendar to join its meetings");
    return;
  }
  CHECK_TRACE("join meeting: reading " << calendars.size() << " calendars");
  ReadMeetingCalendar(std::move(calendars), 0, std::string());
}

void BrowserWindow::ReadMeetingCalendar(std::vector<core::MeetingCalendar> calendars, size_t at, std::string first) {
  if (at >= calendars.size() || !content_) {
    CHECK_TRACE("join meeting: " << (first.empty() ? "failed" : first));
    ShowNotice(first == "none"        ? "No meeting to join today"
               : first == "signedOut" ? "Sign in to Google Calendar to join its meetings"
                                      : "Couldn\xE2\x80\x99t read Google Calendar");
    return;
  }
  // In the calendar's own space's profile, where its sign-in is.
  std::string profile;
  for (const core::SpaceInfo& space : spaces_) {
    if (space.id == calendars[at].space) profile = space.profile;
  }
  const std::string embed = calendars[at].embed;
  SearchPage::Read(content_, embed, core::MeetingScript(), ProfileContext(profile), 25000,
                   [self = CefRefPtr<BrowserWindow>(this), calendars, at, first](const std::string& answer) {
                     const core::MeetingAnswer decided = core::MeetingFrom(answer);
                     if (decided.state == "join" && !decided.url.empty()) {
                       CHECK_TRACE_OF(self, "join meeting: " << decided.title << " " << decided.url);
                       self->OpenTab(decided.url);
                       return;
                     }
                     self->ReadMeetingCalendar(calendars, at + 1, first.empty() ? decided.state : first);
                   });
}

void BrowserWindow::OpenSiteControls() {
  const Tab* shown = ShownTab();
  if (!shown || shown->url.empty() || !window_) {
    CHECK_TRACE("site controls: no page");
    AlertSound();
    return;
  }
  SiteControlsActions actions;
  CefRefPtr<BrowserWindow> self(this);
  const int tab = shown_;
  // The page the sheet was opened for, as it is now (a reload or a toggle changes it).
  auto page = [self, tab]() -> std::string {
    const Tab* t = self->FindTab(tab);
    return t ? t->url : std::string();
  };
  actions.view = [page]() { return core::SiteControlsFor(page()); };
  actions.run = [self, tab](const std::string& id) {
    // The command acts on the shown tab: the one the sheet was for, unless it has gone.
    if (self->FindTab(tab) && self->shown_ != tab) self->ShowTab(tab);
    self->RunCommand(id);
  };
  actions.toggle = [self, tab, page](const std::string& key) {
    if (self->shown_ != tab) return;
    if (key == "developerSite") {
      self->ToggleDeveloperMode();
    } else if (key == "filtersSite") {
      self->ToggleFiltersSite();
    } else if (key == "autoPictureInPictureSite") {
      self->ToggleAutoPictureInPictureSite();
    } else if (key == "lookoutSite") {
      self->ToggleLookoutSite();
    } else if (key == "thirdPartiesSite") {
      self->ToggleThirdPartiesSite();
    } else if (key == "siteShieldSite") {
      if (CefRefPtr<CefBrowser> browser = self->ShownBrowser()) self->ToggleSiteShield(browser, page());
    }
  };
  actions.toggle_boost = [self](const core::BoostRow& boost) {
    self->BoostChanged(boost.id, boost.host, "enabled", boost.enabled ? "0" : "1");
  };
  actions.edit_boost = [self](const std::string& id) { self->OpenBoostEditor(id); };
  CHECK_TRACE("site controls opened for " << core::HostOf(shown->url));
  SiteControls::Open(window_, std::move(actions), checking_);
}

void BrowserWindow::ToggleFiltersSite() {
  const Tab* tab = ShownTab();
  if (!tab || !core::ToggleFiltersOnSite(tab->url)) {
    CHECK_TRACE("ad blocking: not a website");
    AlertSound();
    return;
  }
  const bool on = core::FiltersOnSite(tab->url);
  CHECK_TRACE("ad blocking " << (on ? "on" : "off") << " for " << core::HostOf(tab->url));
  // As the Mac's row says, the page takes it when it loads again; its hiding rules and cookie banners go with it.
  ShowNotice(on ? "Ad blocking on for this site" : "Ad blocking off for this site");
}

void BrowserWindow::ToggleLookoutSite() {
  const Tab* tab = ShownTab();
  if (!tab || tab->url.empty() || core::IsBuiltInPage(tab->url)) return;
  if (!core::ChangeSetting("lookoutSite", tab->url)) {
    CHECK_TRACE("lookout site: no site");
    return;
  }
  const bool on = core::LookoutOn(tab->url);
  CHECK_TRACE("lookout site: " << (on ? "on" : "off"));
  ShowNotice(on ? "Loading pages early on this site" : "Not loading pages early on this site");
  if (!on && lookout_page_ == tab->url) {
    lookout_plan_.clear();
    ApplyLookout();
  }
}

void BrowserWindow::ToggleSiteShield(CefRefPtr<CefBrowser> browser, const std::string& url) {
  // The Mac's site menu row: the site goes into or out of siteShieldOffSites.
  if (!core::ChangeSetting("siteShieldSite", url)) {
    CHECK_TRACE("site shield: no site");
    return;
  }
  const core::ShieldDecision decision = core::ShieldFor(url);
  CHECK_TRACE("site shield " << (decision.shielded ? "on" : "off") << " for " << decision.site);
  // Its settings change now; its pages take them when they next load.
  ShieldNavigation(browser->GetHost()->GetRequestContext(), url, checking_);
  ShowNotice(decision.shielded ? "Extra protection on for this site"
             : decision.reason == "siteOff" ? "Extra protection off for this site"
                                            : "This site doesn\xE2\x80\x99t need extra protection");
}

void BrowserWindow::CloseTab(int id, const char* archive) {
  Tab* tab = FindTab(id);
  if (!tab) return;
  if (tab->section != "today") {
    // A favorite or pinned tab stays in the sidebar: its page closes, and it
    // loads again when it's next shown (the Mac's closed pinned tab).
    tab->asleep = false;
    if (!tab->view) return;
    tab->unloading = true;
    if (shown_ == id) {
      const std::optional<int> next = SuccessorOf(id);
      if (next) {
        ShowTab(*next);
      } else {
        NewTab(std::string());
      }
    }
    tab = FindTab(id);
    if (CefRefPtr<CefBrowser> browser = tab ? tab->view->GetBrowser() : nullptr) {
      browser->GetHost()->CloseBrowser(false);
    }
    CHECK_TRACE("unloading the " << (tab ? tab->section : std::string()) << " tab");
    return;
  }
  const bool others = std::any_of(tabs_.begin(), tabs_.end(), [id](const Tab& t) { return t.id != id && IsOpen(t); });
  if (!window_closing_ && core::CloseKeepsTab(core::IsStartPage(tab->url), others)) {
    CHECK_TRACE("the only new tab stays");
    if (address_) {
      BringOutAddress();
      address_->RequestFocus();
    }
    return;
  }
  if (archive && !incognito_ && !tab->url.empty() && !core::IsBuiltInPage(tab->url)) {
    core::ArchiveTab(tab->url, tab->title, tab->saved_id, space_, archive);
    CHECK_TRACE("archived " << tab->url.substr(0, 80));
  }
  // The tab stays until its browser has gone (OnBeforeClose), so a page that
  // asks "leave this page?" is still on screen to ask.
  if (CefRefPtr<CefBrowser> browser = tab->view ? tab->view->GetBrowser() : nullptr) {
    browser->GetHost()->CloseBrowser(false);
  } else {
    RemoveTab(id);
  }
}

std::optional<int> BrowserWindow::SuccessorOf(int id) {
  // A pane closing leaves the keys to the pane after it, else the one before.
  if (const Tab* closing = FindTab(id); closing && closing->split) {
    std::vector<int> panes;
    for (const Tab& t : tabs_) {
      if (t.split == closing->split && (t.id == id || IsOpen(t))) panes.push_back(t.id);
    }
    const auto at = std::find(panes.begin(), panes.end(), id);
    if (at != panes.end() && panes.size() > 1) return at + 1 != panes.end() ? *(at + 1) : *(at - 1);
  }
  // ArgoCore's CloseSuccessor decides, on the loaded tabs' places in the sidebar.
  std::vector<int> loaded;
  std::optional<size_t> closing, previous;
  for (const Tab& t : tabs_) {
    if (t.id != id && !IsOpen(t)) continue;
    if (t.id == id) closing = loaded.size();
    if (previous_ && t.id == *previous_) previous = loaded.size();
    loaded.push_back(t.id);
  }
  if (!closing) return std::nullopt;
  const std::optional<size_t> index = core::CloseSuccessorIndex(*closing, previous, loaded.size());
  if (!index) return std::nullopt;
  return loaded[*index];
}

void BrowserWindow::RemoveTab(int id) {
  Tab* tab = FindTab(id);
  if (!tab) return;
  if (window_going_) {
    // Nothing is left to show the next tab in: showing it ended Argo before a kept update could install.
    tabs_.erase(tabs_.begin() + (tab - tabs_.data()));
    if (shown_ == id) shown_ = 0;
    return;
  }

  ClosePeek(id);
  std::optional<int> next;
  if (shown_ == id) next = SuccessorOf(id);

  if (content_ && tab->view) content_->RemoveChildView(tab->view);
  std::erase(order_, "t" + std::to_string(id));
  tabs_.erase(tabs_.begin() + (tab - tabs_.data()));
  if (previous_ == id) previous_.reset();
  picks_.erase(id);
  DissolveLoneSplits();
  RebuildTabRows();

  if (shown_ == id) {
    shown_ = 0;
    if (next) {
      ShowTab(*next);
      previous_.reset();
    }
  }
  Relayout();
  SaveTabs();
  if (const Tab* now = ShownTab()) CHECK_TRACE("closed tab, " << tabs_.size() << " left, showing " << now->url);

  // The last page leaves a new tab, unless the window waited for it to close.
  const bool pages_left = std::any_of(tabs_.begin(), tabs_.end(), [](const Tab& t) { return t.view || t.asleep; });
  if (!window_) return;
  switch (core::AfterPageGone(pages_left, window_closing_)) {
    case core::AfterPage::kNothing: break;
    case core::AfterPage::kCloseWindow: window_->Close(); break;
    case core::AfterPage::kNewTab:
      NewTab(std::string());
      CHECK_TRACE("the last page closed: a new tab, " << tabs_.size() << " listed");
      break;
  }
}

void BrowserWindow::Navigate(const std::string& typed) {
  const std::string url = core::NavigationForTyped(typed);
  if (url.empty()) return;
  HideBar();
  const bool address = core::LooksLikeUrl(core::Trim(typed));
  if (address && !incognito_) core::RecordTyped(url);
  if (address && RouteTyped(url)) return;
  OpenInShownTab(url);
}

bool BrowserWindow::RouteTyped(const std::string& url) {
  // An address typed over a page stays in its tab, and so does a pane's.
  const Tab* tab = ShownTab();
  if (own_space_ || !tab || !core::IsStartPage(tab->url) || tab->split) return false;
  const std::string space = core::TypedSpaceFor(url);
  if (space.empty() || space == space_) return false;
  CHECK_TRACE("typed address goes to space " << space << ": " << url.substr(0, 80));
  // Once this keystroke is done: the window changes under the field.
  CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, std::string address, std::string to, int start) {
    if (!self->window_ || self->window_closing_) return;
    // The start page it was typed in made way for it, unless it is the space's only tab.
    if (self->tabs_.size() > 1 && self->FindTab(start)) self->CloseTab(start);
    if (self->HolderOf(to, true)) {
      OpenInSpace(address, to, self->checking_);
      return;
    }
    self->SwitchSpace(to);
    self->NewTab(address);
  }, CefRefPtr<BrowserWindow>(this), url, space, tab->id));
  return true;
}

void BrowserWindow::OpenInShownTab(const std::string& url) {
  if (TakeAhead(url)) return;
  Tab* tab = ShownTab();
  CefRefPtr<CefBrowser> browser = ShownBrowser();
  if (!tab || !browser) {
    NewTab(url);
    return;
  }
  tab->url = url;
  tab->title.clear();  // the new page names itself, or shows its host
  RefreshTabRow(*tab);
  RefreshWindowTitle();
  browser->GetMainFrame()->LoadURL(url);
  tab->view->RequestFocus();
  ShowAddress(url);
}

BrowserWindow::Tab* BrowserWindow::FindTab(int id) {
  for (Tab& tab : tabs_) {
    if (tab.id == id) return &tab;
  }
  return nullptr;
}

BrowserWindow::Tab* BrowserWindow::FindTab(CefRefPtr<CefBrowser> browser) {
  return FindTabByBrowser(browser->GetIdentifier());
}

BrowserWindow::Tab* BrowserWindow::FindTabByBrowser(int browser_id) {
  if (browser_id == 0) return nullptr;
  for (Tab& tab : tabs_) {
    if (tab.browser_id == browser_id) return &tab;
  }
  return nullptr;
}

CefRefPtr<CefBrowser> BrowserWindow::ShownBrowser() {
  Tab* tab = ShownTab();
  return tab && tab->view ? tab->view->GetBrowser() : nullptr;
}

cef_color_t BrowserWindow::ThumbColor() const { return Blend(SidebarColor(), Ink(), 40); }

cef_color_t BrowserWindow::PointedColor() const {
  return Blend(SidebarColor(), dark_look_ ? kShownRow : kInk, dark_look_ ? 7 : 5);
}

void BrowserWindow::PaintPlainRow(CefRefPtr<CefPanel> row) {
  if (row) PaintRow(row, RowPointed(row) ? PointedColor() : SidebarColor(), SidebarColor());
}

void BrowserWindow::PaintTabRow(const Tab& tab) {
  const bool pointed = RowPointed(tab.row);
  const core::RowFill fill = core::FillOfRow(tab.id == shown_ || picks_.count(tab.id) > 0, pointed);
  PaintRow(tab.row, fill == core::RowFill::kShown ? ShownColor() : fill == core::RowFill::kPointed ? PointedColor() : SidebarColor(),
           SidebarColor());
  // Its × only where it can be meant; its room stays, so the title doesn't move.
  const bool offers = core::RowOffersClose(tab.id == shown_, pointed, tab.close->HasFocus());
  const bool on_close = tab.close->GetState() == CEF_BUTTON_STATE_HOVERED || tab.close->GetState() == CEF_BUTTON_STATE_PRESSED;
  tab.close->SetEnabledTextColors(!offers ? CefColorSetARGB(0, 0, 0, 0) : on_close ? Ink() : Secondary());
}

bool BrowserWindow::RepaintRowOf(CefRefPtr<CefView> button) {
  if (!tab_list_ || window_closing_) return false;
  CefRefPtr<CefView> row = button->GetParentView();
  if (!row) return false;
  const auto lit = [this](const CefRefPtr<CefPanel>& painted) {
    if (RowPointed(painted)) CHECK_TRACE("pointer on a row, lit " << (PaintedWhole(painted) ? "whole" : "in parts"));
    return true;
  };
  for (const Tab& tab : tabs_) {
    if (!row->IsSame(tab.row)) continue;
    PaintTabRow(tab);
    return lit(tab.row);
  }
  std::vector<CefRefPtr<CefPanel>> plain = {space_row_, new_tab_row_, tidy_row_, instant_row_};
  for (const Folder& folder : folders_) plain.push_back(folder.row);
  for (const SplitView& split : splits_) plain.push_back(split.row);
  for (const TodayGroup& group : groups_) plain.push_back(group.row);
  for (const CefRefPtr<CefPanel>& other : plain) {
    if (!other || !row->IsSame(other)) continue;
    PaintPlainRow(other);
    return lit(other);
  }
  return false;
}

void BrowserWindow::RefreshTabRow(const Tab& tab) {
  const bool shown = tab.id == shown_;
  PaintTabRow(tab);
  // Its site's icon: the one kept, until the page gives its own.
  if (const std::string file = core::SiteIconFile(tab.url); file != tab.icon_file || (!tab.icon && !file.empty())) {
    if (file != tab.icon_file) tab.icon = nullptr;
    tab.icon_file = file;
    if (!tab.icon) tab.icon = KeptSiteIcon(file);
  }
  // The tab's own from Change Icon… wins, wherever it goes.
  CefRefPtr<CefImage> icon = KeptTabIcon(tab.own_icon);
  if (!icon) icon = tab.icon ? tab.icon : RowIcon(core::RowGlyph::kRing, Secondary());
  if (icon != tab.icon_drawn) {
    tab.label->SetImage(CEF_BUTTON_STATE_NORMAL, icon);
    tab.icon_drawn = icon;
  }
  // A tab's own name wins over the page's title, as the Mac's displayTitle.
  tab.label->SetText(core::TabLabel(tab.name.empty() ? tab.title : tab.name, tab.url));
  if (tab.mute && tab.mute->IsVisible() != tab.muted) {
    tab.mute->SetVisible(tab.muted);
    tab.row->Layout();
  }
  if (tab.recording && tab.recording->IsVisible() != tab.capturing) {
    tab.recording->SetVisible(tab.capturing);
    tab.row->Layout();
    CHECK_TRACE("recording mark " << (tab.capturing ? "on" : "off"));
  }
  if (tab.developer) {
    std::string subtitle = core::DeveloperSubtitle(tab.url);
    const bool counting = subtitle.empty();
    if (counting) subtitle = tab.countdown;
    if (tab.developer->GetText().ToString() != subtitle || tab.developer->IsVisible() == subtitle.empty()) {
      tab.developer->SetText(subtitle);
      tab.developer->SetTooltipText(counting ? "Next meeting" : "Developer Mode");
      tab.developer->SetAccessibleName((counting ? "Next meeting: " : "Developer Mode: ") + subtitle);
      tab.developer->SetVisible(!subtitle.empty());
      tab.row->Layout();
    }
  }
  tab.label->SetEnabledTextColors(shown ? Ink() : Secondary());
  // Spaces differ, and a tab can move between them.
  tab.mute->SetEnabledTextColors(Secondary());
  tab.developer->SetEnabledTextColors(Secondary());
}

void BrowserWindow::RefreshToolbar() {
  const Tab* tab = ShownTab();
  if (!tab || !address_) return;
  back_->SetEnabled(tab->can_go_back || BackTarget(*tab));
  forward_->SetEnabled(tab->can_go_forward);
  reload_->SetText(tab->loading ? StopIcon() : ReloadIcon());
  reload_->SetAccessibleName(tab->loading ? "Stop" : "Reload");
  reload_->SetTooltipText(tab->loading ? "Stop" : "Reload");
  if (!address_->HasFocus()) ShowAddress(tab->url);
  RefreshPopupsButton();
}

void BrowserWindow::RefreshWindowTitle() {
  const Tab* tab = ShownTab();
  if (!tab || !window_) return;
  // The page's whole title, or just "Argo" for a new tab.
  const std::string title = core::Trim(tab->title);
  const std::string blank = incognito_ ? WindowLook().title : std::string("Argo");
  window_->SetTitle(title.empty() || core::IsStartPage(tab->url) ? blank : incognito_ ? title + " \xC2\xB7 " + blank : title);
}

// ---- Browsers --------------------------------------------------------------

void BrowserWindow::OnBrowserCreated(CefRefPtr<CefBrowserView> browser_view,
                                     CefRefPtr<CefBrowser> browser) {
  CHECK_TRACE("browser created " << browser->GetIdentifier());
  // "Block cookie banners": the Mac's stylesheet, adopted at the start of every
  // document from Argo's own isolated world, never the page's. runImmediately
  // covers the document already loading.
  const std::string banners = core::CookieBannerScript();
  std::string first_load;
  if (!banners.empty() && !first_loads_.empty()) {
    first_load = first_loads_.front();
    first_loads_.pop_front();
  }
  if (!banners.empty()) {
    CefRefPtr<CefDictionaryValue> params = CefDictionaryValue::Create();
    params->SetString("source", banners);
    params->SetString("worldName", "argo");
    params->SetBool("runImmediately", true);
    // The page itself loads only once the engine has the script: a page that was
    // already loading could run its own scripts before Argo's stylesheet.
    CefRefPtr<ScriptAdded> added = first_load.empty() ? nullptr : new ScriptAdded(first_load);
    if (added) script_observers_[browser->GetIdentifier()] = browser->GetHost()->AddDevToolsMessageObserver(added);
    // Scripts for new documents run only while the Page domain is on.
    browser->GetHost()->ExecuteDevToolsMethod(0, "Page.enable", nullptr);
    const int sent = browser->GetHost()->ExecuteDevToolsMethod(0, "Page.addScriptToEvaluateOnNewDocument", params);
    CHECK_TRACE("cookie banners " << (sent ? "hidden" : "not hidden: the engine refused"));
    if (added) {
      if (sent) {
        added->Await(sent);
      } else {
        browser->GetMainFrame()->LoadURL(first_load);
      }
    }
  }
  if (ahead_ && ahead_->view && ahead_->view->IsSame(browser_view)) {
    ahead_->browser_id = browser->GetIdentifier();
    browser->GetHost()->SetAudioMuted(true);
  }
  for (Tab& tab : tabs_) {
    if (tab.view && tab.view->IsSame(browser_view)) {
      tab.browser_id = browser->GetIdentifier();
      // A muted tab's page starts muted, whenever it loads.
      if (tab.muted) browser->GetHost()->SetAudioMuted(true);
    }
  }
}

bool BrowserWindow::OnPopupBrowserViewCreated(CefRefPtr<CefBrowserView> browser_view,
                                              CefRefPtr<CefBrowserView> popup_browser_view,
                                              bool is_devtools) {
  if (is_devtools || !window_) return false;  // DevTools gets its own window
  // GUESS: every popup, even a small sign-in window, opens as a tab for now. It
  // keeps window.opener, so sign-in flows that post back to the opener work.
  const Tab* opener = FindTab(browser_view->GetBrowser());
  const int source = opener ? opener->id : 0;
  const int id = AddTab(popup_browser_view);
  FindTab(id)->referrer = source;
  ShowTab(id);
  return true;
}

std::string BrowserWindow::FirstLoad(const std::string& url) {
  // With the banner script, a new browser starts blank and OnBrowserCreated
  // loads `url` once the script is in. Browsers are created in order.
  if (core::CookieBannerScript().empty()) return url;
  first_loads_.push_back(url);
  return "about:blank";
}

void BrowserWindow::OnAddressChange(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                                    const CefString& url) {
  if (!frame->IsMain()) return;
  if (IsAhead(browser)) {
    if (url.ToString() != "about:blank") ahead_->address = url.ToString();
    return;
  }
  // The blank start of a page that loads after the banner script.
  if (url.ToString() == "about:blank" && !core::CookieBannerScript().empty()) return;
  AgentPageAddress(browser->GetIdentifier(), url.ToString());
  CHECK_TRACE("address " << url.ToString().substr(0, 80));
  if (Peek* peek = PeekOf(browser)) {
    peek->url = url.ToString();
    peek->title.clear();
    RefreshPeek(*peek);
    return;
  }
  Tab* tab = FindTab(browser);
  if (!tab) return;
  // A new page brings its own title, if it has one; until then the tab shows
  // the host rather than the previous page's title.
  if (tab->url != url.ToString()) tab->title.clear();
  // A change on the settings page, which it gives as its own fragment.
  if (core::IsSettingsPage(url.ToString())) {
    if (auto change = core::SettingsPageChange(url.ToString(), settings_token_)) {
      ApplySetting(change->first, change->second);
    }
  }
  // End Process on the task manager page: the engine ends the task's process (the page that used it shows it ended).
  if (const std::optional<long long> task = core::TaskManagerEnd(url.ToString(), tasks_token_)) {
    CefRefPtr<CefTaskManager> manager = CefTaskManager::GetTaskManager();
    const bool ended = manager && manager->KillTask(*task);
    LOG(WARNING) << "task manager: end process " << (ended ? "done" : "refused");
  }
  // Something pressed on the library page, which it gives as its own fragment.
  if (core::IsLibraryPage(url.ToString())) {
    if (auto action = core::LibraryPageAction(url.ToString(), library_token_)) {
      LibraryAction(browser, action->first, action->second);
    }
  }
  // A tab picked on the archive page or the library's archived tabs comes back out of the archive, as the
  // Mac's Library restores it.
  if ((core::IsArchivePage(tab->url) || core::IsLibraryPage(tab->url)) && core::OriginOf(url.ToString()).size() &&
      core::RestoreArchived(url.ToString())) {
    CHECK_TRACE("restored from the archive page");
  }
  tab->url = url.ToString();
  RefreshTabRow(*tab);
  if (tab->id == shown_) RefreshToolbar();
  SaveTabs();
}

void BrowserWindow::OnTitleChange(CefRefPtr<CefBrowser> browser, const CefString& title) {
  if (IsAhead(browser)) {
    ahead_->title = title.ToString();
    return;
  }
  CHECK_TRACE("title " << title.ToString().substr(0, 80));
  if (Peek* peek = PeekOf(browser)) {
    peek->title = title.ToString();
    if (!incognito_) core::RecordTitle(peek->url, peek->title);
    RefreshPeek(*peek);
    return;
  }
  Tab* tab = FindTab(browser);
  if (!tab) return;
  if (tab->title == title.ToString()) return;
  tab->title = title.ToString();
  if (!incognito_) core::RecordTitle(tab->url, tab->title);
  RefreshTabRow(*tab);
  if (tab->id == shown_) RefreshWindowTitle();
  SaveTabs();
}

void BrowserWindow::OnLoadingStateChange(CefRefPtr<CefBrowser> browser, bool is_loading,
                                         bool can_go_back, bool can_go_forward) {
  if (IsAhead(browser)) {
    ahead_->loading = is_loading;
    return;
  }
  CHECK_TRACE("loading " << is_loading);
  Tab* tab = FindTab(browser);
  if (!tab) return;
  tab->loading = is_loading;
  tab->can_go_back = can_go_back || !tab->earlier.empty();
  tab->can_go_forward = can_go_forward;
  if (tab->id == shown_) RefreshToolbar();
  if (checking_ && !is_loading && tab->can_go_back && tab->id == shown_ && back_) {
    const CefRect at = back_->GetBoundsInScreen();
    CHECK_TRACE("back is at " << at.x + at.width / 2 << " " << at.y + at.height / 2);
  }
  if (checking_ && !is_loading && tab->id == shown_ && address_) {
    const CefRect at = address_->GetBoundsInScreen();
    CHECK_TRACE("address field is at " << at.x + at.width / 2 << " " << at.y + at.height / 2);
    CHECK_TRACE("address field says '" << address_->GetText().ToString().substr(0, 80) << "', cursor at "
                                       << address_->GetCursorPosition());
    // The sidebar's own line says it too, but not while the sidebar is hidden and the button is in the toolbar.
    if (ToolbarOverPage()) {
      const CefRect menu = menu_->GetBoundsInScreen();
      CHECK_TRACE("menu button is at " << menu.x + menu.width / 2 << " " << menu.y + menu.height / 2);
    }
  }
}

// ---- The lists on the page ----------------------------------------------------

// static
void BrowserWindow::BlockerReloaded() {
  CEF_REQUIRE_UI_THREAD();
  LOG(WARNING) << "blocker: the lists' hiding rules go to the open pages of " << OpenWindows().size()
               << (OpenWindows().size() == 1 ? " window" : " windows");
  for (BrowserWindow* window : OpenWindows()) window->ApplyPageFilters();
}

void BrowserWindow::ApplyPageFilters() {
  for (const Tab& tab : tabs_) {
    if (!tab.view) continue;
    if (CefRefPtr<CefBrowser> browser = tab.view->GetBrowser()) {
      ApplyPageFilter(browser, browser->GetMainFrame()->GetURL().ToString(), true);
    }
  }
  for (const auto& [space, parked] : parked_) {
    for (const Tab& tab : parked.tabs) {
      if (!tab.view) continue;
      if (CefRefPtr<CefBrowser> browser = tab.view->GetBrowser()) {
        ApplyPageFilter(browser, browser->GetMainFrame()->GetURL().ToString(), true);
      }
    }
  }
}

void BrowserWindow::ApplyPageFilter(CefRefPtr<CefBrowser> browser, const std::string& url, bool again,
                                    bool boost_changed) {
  std::string script = core::PageFilterScript(url);
  if (checking_ && std::getenv("ARGO_TEST_VIDEO_ADS") && url.rfind("http://127.0.0.1", 0) == 0) {
    // The website check can't make YouTube show an ad: its own page with a player gets YouTube's script.
    script = core::PageFilterScript("https://www.youtube.com/watch");
    const std::string host = "www.youtube.com";
    if (const size_t at = script.find(host); at != std::string::npos) script.replace(at, host.size(), "127.0.0.1");
  }
  if (script.find("argoSkipMark") != std::string::npos) script = "globalThis.argoSkipMark='" + SkipMark() + "';\n" + script;
  // The site's boost: its stylesheet, adopted from Argo's own world (the script in the page's comes at load end). A
  // changed boost clears what the one before put on the page.
  const std::optional<core::BoostPage> boost = core::BoostsForPage(url);
  if ((boost && !boost->css.empty()) || boost_changed) {
    script += (script.empty() ? "" : "\n") + core::BoostSheetScript(boost ? boost->css : std::string());
  }
  if (core::ThirdPartiesWaitOn(url)) {
    // "Load the page first": the box for embeds the request filter holds. Frames already in the page when it comes
    // late are set again, so the box finds them; at a document's start there are none.
    const std::string box = core::ThirdPartiesScript();
    if (!box.empty()) {
      script += "\n" + box +
                "\nfor (const f of document.querySelectorAll('iframe')) { const s = f.getAttribute('src');"
                " if (s) f.setAttribute('src', s); }\n";
    }
  }
  if (core::AskCanOffer(url, incognito_)) script += (script.empty() ? "" : "\n") + core::PinchScript(PinchMark());
  PageFilter& filter = page_filters_[browser->GetIdentifier()];
  if (again) CHECK_TRACE("page filter again for " << url.substr(0, 60) << ": " << script.size() << " bytes");
  if (script == filter.script && (!again || script.empty())) return;
  CefRefPtr<CefBrowserHost> host = browser->GetHost();
  if (!filter.observer) {
    filter.observer = new PageFilterAdded(probe_hiding_);
    filter.registration = host->AddDevToolsMessageObserver(filter.observer);
    // Scripts for new documents run only while the Page domain is on.
    host->ExecuteDevToolsMethod(0, "Page.enable", nullptr);
  }
  auto* added = static_cast<PageFilterAdded*>(filter.observer.get());
  // The script for the page before (each does nothing on another host anyway).
  for (const std::string& identifier : added->TakeIdentifiers()) {
    CefRefPtr<CefDictionaryValue> params = CefDictionaryValue::Create();
    params->SetString("identifier", identifier);
    host->ExecuteDevToolsMethod(0, "Page.removeScriptToEvaluateOnNewDocument", params);
  }
  filter.script = script;
  if (script.empty()) return;
  // In Argo's own isolated world, never the page's; runImmediately covers the
  // document already loading, and later documents get it as they start.
  CefRefPtr<CefDictionaryValue> params = CefDictionaryValue::Create();
  params->SetString("source", script);
  params->SetString("worldName", "argo");
  params->SetBool("runImmediately", true);
  const int sent = host->ExecuteDevToolsMethod(0, "Page.addScriptToEvaluateOnNewDocument", params);
  if (sent) added->Await(sent);
  CHECK_TRACE("page filter " << script.size() << " bytes for " << url.substr(0, 60)
                             << (sent ? "" : ": the engine refused"));
}

void BrowserWindow::OnLoadStart(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                                TransitionType transition_type) {
  if (!frame->IsMain()) return;
  // A new page starts without the last one's held-back pop-ups, as Chromium clears its list.
  if (Tab* tab = FindTab(browser); tab && !tab->popups.empty()) {
    tab->popups.clear();
    if (tab->id == shown_) RefreshPopupsButton();
  }
  if (asks_) asks_->PageLeft(browser->GetIdentifier());
  StopPlaying(browser);  // what played was the last page's
  ApplyPageFilter(browser, frame->GetURL().ToString(), false);
  // A new page has none of the last one's worlds, nor the selection an instruction was for.
  if (ShownBrowser() && ShownBrowser()->IsSame(browser) && ProofInstruction::OpenOver(window_)) {
    ProofInstruction::CloseOpen();
  }
  proof_worlds_.erase(browser->GetIdentifier());
}

void BrowserWindow::OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                              int http_status_code) {
  if (!frame->IsMain()) return;
  const std::string url = frame->GetURL().ToString();
  if (IsAhead(browser)) {
    // Not a tab yet: nothing is recorded until Enter takes it.
    if (url != "about:blank") ahead_->status = http_status_code;
    CHECK_TRACE("lookout ahead: loaded " << http_status_code << " " << url.substr(0, 80));
    return;
  }
  // A tab that slept comes back where it was on the page.
  if (Tab* tab = FindTab(browser); tab && !tab->wake_url.empty()) {
    if (tab->wake_url == url && tab->wake_scroll > 0) {
      frame->ExecuteJavaScript("window.scrollTo(0, " + std::to_string(tab->wake_scroll) + ")", url, 0);
    }
    tab->wake_url.clear();
  }
  // The sign-in guard asks before this visit goes in the history, which would make the site one the person uses.
  if (!incognito_ && http_status_code < 400) WatchSignIn(browser, url);
  // Argo Proof on a site it checks by itself, as the Mac's registered content script runs at document idle.
  if (!incognito_ && !stronghold_ && core::ProofAutomatic(url) && core::ProofAllows(url, false)) StartProof(browser, "");
  // history.json: what the command bar suggests (http and https pages only).
  if (http_status_code < 400 && !incognito_) {
    const Tab* tab = FindTab(browser);
    core::RecordVisit(url, tab ? tab->title : std::string());
  }
  // The site's boost: its script in the page's own world, once the page is there (the Mac's applyBoost).
  if (const std::optional<core::BoostPage> boost = core::BoostsForPage(url)) {
    if (!boost->js.empty()) frame->ExecuteJavaScript(boost->js, url, 0);
    CHECK_TRACE("boost on " << core::HostOf(url) << ": " << boost->css.size() << " bytes of style, "
                            << boost->js.size() << " of script");
  }
  if (incognito_) CHECK_TRACE("incognito page " << http_status_code << " " << url.substr(0, 80) << ", kept nowhere");
  // Logged in a check after its result too (FinishCheck clears check_file_).
  if (core::IsHistoryPage(url)) CHECK_TRACE("history page lists " << core::VisitedPages(1000).size() << " pages");
  if (core::IsArchivePage(url)) CHECK_TRACE("archive page lists " << core::ArchivedTabs(1000).size() << " tabs");
  if (core::IsSettingsPage(url)) {
    CHECK_TRACE("settings page lists " << core::SettingsRows().size() << " settings");
    // Its first control has the keys, as a settings window's would.
    if (const Tab* tab = FindTab(browser); tab && tab->id == shown_ && tab->view) tab->view->RequestFocus();
  }
  if (core::IsProofDeskPage(url)) {
    StartProofDesk(browser);
    if (const Tab* tab = FindTab(browser); tab && tab->id == shown_ && tab->view) tab->view->RequestFocus();
  }
  if (check_file_.empty()) return;
  if (const char* pinch = checking_ ? std::getenv("ARGO_TEST_PINCH") : nullptr; pinch && url.rfind("http", 0) == 0) {
    // The website check has no touchpad: the engine makes its pinch up, once the window is in front.
    CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<CefBrowser> page, double scale) {
      CefRefPtr<CefDictionaryValue> params = CefDictionaryValue::Create();
      params->SetInt("x", 300);
      params->SetInt("y", 200);
      params->SetDouble("scaleFactor", scale);
      params->SetString("gestureSourceType", "mouse");
      page->GetHost()->ExecuteDevToolsMethod(0, "Input.synthesizePinchGesture", params);
    }, browser, std::atof(pinch)), 12000);
  }
  CHECK_TRACE("load end " << http_status_code << " " << url.substr(0, 80) << " at "
                          << core::ZoomPercent(browser->GetHost()->GetZoomLevel()));
  if (core::IsBuiltInPage(url) || url == "about:blank") return;
  // What the site's process has: a shielded one runs without the JIT, so without
  // WebAssembly, and gets no WebGPU.
  if (url.starts_with("https://")) {
    EvaluateInPage(browser, "(typeof WebAssembly === 'object' ? 'yes' : 'no') + ',' + ('gpu' in navigator ? 'yes' : 'no')",
                   [self = CefRefPtr<BrowserWindow>(this), url](CefRefPtr<CefValue> value) {
                     const std::string has = value && value->GetType() == VTYPE_STRING ? value->GetString().ToString() : "?,?";
                     const size_t comma = has.find(',');
                     if (self->checking_) {
                       LOG(WARNING) << "check: page powers " << core::OriginOf(url) << ": webassembly "
                                    << has.substr(0, comma) << ", webgpu "
                                    << (comma == std::string::npos ? "?" : has.substr(comma + 1));
                     }
                   });
  }
  FinishCheck("loaded " + std::to_string(http_status_code) + " " + url);
}

void BrowserWindow::OnLoadError(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                                ErrorCode error_code, const CefString& error_text,
                                const CefString& failed_url) {
  if (check_file_.empty() || !frame->IsMain()) return;
  CHECK_TRACE("load error " << static_cast<int>(error_code) << " " << failed_url.ToString());
  if (error_code == ERR_ABORTED) return;
  FinishCheck("failed " + std::to_string(static_cast<int>(error_code)) + " " +
              error_text.ToString() + " " + failed_url.ToString());
}

void BrowserWindow::FinishCheck(const std::string& result) {
  std::ofstream(core::PathFromUtf8(check_file_), std::ios::binary) << result << "\n";
  check_file_.clear();
  // Leave the page on screen a moment so the build can take a screenshot, and
  // until launch's downloaded lists have been in for a moment (their blocks are
  // logged), or 25 s.
  CloseAfterCheck(0);
}

namespace {
// ARGO_CHECK_LINGER: seconds the website check keeps the window open after the
// page loads, for keys typed after it (Pin Tab); check runs only.
int CheckLingerMs() {
#if defined(_WIN32)
  char* value = nullptr;
  size_t size = 0;
  if (_dupenv_s(&value, &size, "ARGO_CHECK_LINGER") != 0 || !value) return 0;
  const int seconds = std::atoi(value);
  std::free(value);
#else
  const char* value = std::getenv("ARGO_CHECK_LINGER");
  const int seconds = value ? std::atoi(value) : 0;
#endif
  return seconds > 0 && seconds < 60 ? seconds * 1000 : 0;
}
}  // namespace

void BrowserWindow::CloseAfterCheck(int waited_ms) {
  // Three seconds after the lists are in, so pages that keep asking ask again
  // and pages get the lists' hiding rules.
  if (settled_at_ms_ < 0 && BlockListsSettled()) settled_at_ms_ = waited_ms;
  const bool lists_in = settled_at_ms_ >= 0 && waited_ms - settled_at_ms_ >= 3000;
  static const int linger_ms = CheckLingerMs();
  // The model's setup, started by a key the check typed, finishes first (Windows' package registration).
  const bool model_busy = ModelBridge::State().setting_up && waited_ms < 200000;
  if (waited_ms >= 5000 && waited_ms >= linger_ms && (lists_in || waited_ms >= 25000) && !model_busy) {
    CHECK_TRACE("check done");
    // Every window the check opened, so Argo ends, as Quit Argo does: they open again next time.
    Quit();
    return;
  }
  CefPostDelayedTask(TID_UI, base::BindOnce(&BrowserWindow::CloseAfterCheck,
                                            CefRefPtr<BrowserWindow>(this), waited_ms + 1000), 1000);
}

bool BrowserWindow::DoClose(CefRefPtr<CefBrowser> browser) {
  // A tab's page closing on its own (Close Tab, a space switch) leaves the
  // window open; CEF's default would close the window with it. While the
  // window closes, the default goes on: it closes once every page has gone.
  CHECK_TRACE("page " << browser->GetIdentifier() << " closes" << (window_closing_ ? " with the window" : ""));
  if (window_closing_) return false;
  // A page in a view closes only once its view has left the window and been let
  // go; until then it waits half closed, and its tab never leaves the sidebar.
  // That happens next, outside the engine's call.
  CefPostTask(TID_UI, base::BindOnce(&BrowserWindow::LetClosedPageGo, CefRefPtr<BrowserWindow>(this),
                                     browser->GetIdentifier()));
  return true;
}

void BrowserWindow::LetClosedPageGo(int browser_id) {
  if (window_closing_ || browser_id == 0) return;
  // Held here until the end, so the page goes after the lists below are done changing.
  CefRefPtr<CefBrowserView> view;
  auto leave = [&](CefRefPtr<CefBrowserView> gone) {
    if (!gone) return;
    view = gone;
    if (CefRefPtr<CefView> parent = gone->GetParentView()) {
      if (CefRefPtr<CefPanel> panel = parent->AsPanel()) panel->RemoveChildView(gone);
    }
  };
  if (Tab* tab = FindTabByBrowser(browser_id)) {
    if (tab->unloading) {
      // A favorite or pinned tab's page goes, or a sleeping tab's: the tab stays, without it.
      leave(tab->view);
      tab->view = nullptr;
      tab->browser_id = 0;
      tab->unloading = false;
      tab->loading = false;
      RefreshTabRow(*tab);
      Relayout();
      // Shown while its page was closing: it loads again.
      if (tab->id == shown_) ShowTab(shown_);
    } else {
      view = tab->view;
      RemoveTab(tab->id);  // takes its view out of the window, if it's still there
      leave(view);
    }
  }
  for (auto it = retiring_.begin(); it != retiring_.end(); ++it) {
    if (it->first != browser_id) continue;
    leave(it->second);
    retiring_.erase(it);
    break;
  }
  for (auto& [space, parked] : parked_) {
    auto& tabs = parked.tabs;
    auto it = std::find_if(tabs.begin(), tabs.end(), [&](const Tab& t) { return t.browser_id == browser_id; });
    if (it == tabs.end()) continue;
    leave(it->view);
    if (it->asleep) {
      it->view = nullptr;
      it->browser_id = 0;
      it->unloading = it->loading = false;
    } else {
      tabs.erase(it);
    }
    break;
  }
  if (ahead_ && ahead_->browser_id == browser_id) {
    leave(ahead_->view);
    ahead_.reset();
  }
  if (view) CHECK_TRACE("page " << browser_id << " let go");
}

void BrowserWindow::OnBeforeClose(CefRefPtr<CefBrowser> browser) {
  if (IsAhead(browser)) ahead_.reset();  // closed with the window
  AgentPageClosed(browser->GetIdentifier());
  if (full_screen_browser_ == browser->GetIdentifier()) LeavePageFullScreen(false);
  if (asks_) asks_->PageLeft(browser->GetIdentifier(), true);
  script_observers_.erase(browser->GetIdentifier());
  page_filters_.erase(browser->GetIdentifier());
  if (find_browser_ && find_browser_->IsSame(browser)) find_browser_ = nullptr;
  // A page of the profile its space left.
  for (auto it = retiring_.begin(); it != retiring_.end(); ++it) {
    if (it->first != browser->GetIdentifier()) continue;
    if (content_ && it->second && !window_going_) content_->RemoveChildView(it->second);
    retiring_.erase(it);
    break;  // the window may be waiting for its last page
  }
  if (Tab* tab = FindTab(browser)) {
    if (tab->unloading && !window_closing_) {
      // A favorite or pinned tab's page went: the tab stays, without it.
      if (content_ && tab->view) content_->RemoveChildView(tab->view);
      tab->view = nullptr;
      tab->browser_id = 0;
      tab->unloading = false;
      tab->loading = false;
      RefreshTabRow(*tab);
      Relayout();
      return;
    }
    RemoveTab(tab->id);
    return;
  }
  // A page of a space the window doesn't show: it closes with the window.
  const int browser_id = browser->GetIdentifier();
  for (auto& [space, parked] : parked_) {
    auto& tabs = parked.tabs;
    auto it = std::find_if(tabs.begin(), tabs.end(), [&](const Tab& t) { return t.browser_id == browser_id; });
    if (it == tabs.end()) continue;
    if (content_ && it->view && !window_going_) content_->RemoveChildView(it->view);
    tabs.erase(it);
    break;
  }
  if (window_going_) return;
  bool pages_left = std::any_of(tabs_.begin(), tabs_.end(), [](const Tab& t) { return t.view != nullptr; });
  for (const auto& [space, parked] : parked_) {
    pages_left |= std::any_of(parked.tabs.begin(), parked.tabs.end(), [](const Tab& t) { return t.view != nullptr; });
  }
  if (window_closing_ && !pages_left && window_) window_->Close();
}

void BrowserWindow::ProofOnShownPage(const std::string& command) {
  Tab* tab = ShownTab();
  CefRefPtr<CefBrowser> browser = ShownBrowser();
  const bool is_private = incognito_ || stronghold_;
  if (!tab || !browser || !window_ || !core::ProofAllows(browser->GetMainFrame()->GetURL().ToString(), is_private)) {
    CHECK_TRACE("proof: unavailable here");
    ShowNotice(core::ProofOn() || is_private ? "Argo Proof is unavailable on this page" : "Argo Proof is off in Settings");
    return;
  }
  if (!core::ProofOn()) {
    CHECK_TRACE("proof: off in Settings");
    ShowNotice("Argo Proof is off in Settings");
    return;
  }
  // The page gets the keys back first (from the bar, the draft it had is focused again), as the Mac's palette yields.
  if (tab->view) tab->view->RequestFocus();
  CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<BrowserWindow> self, CefRefPtr<CefBrowser> browser,
                                               std::string command) { self->StartProof(browser, command); },
                                            CefRefPtr<BrowserWindow>(this), browser, command), 100);
}

void BrowserWindow::ToggleProofSite() {
  CefRefPtr<CefBrowser> browser = ShownBrowser();
  const std::string url = browser ? browser->GetMainFrame()->GetURL().ToString() : std::string();
  if (!browser || !core::ProofAllows(url, incognito_ || stronghold_)) {
    CHECK_TRACE("proof: unavailable here");
    ShowNotice("Argo Proof is unavailable on this page");
    return;
  }
  if (!core::ToggleProofSite(url)) {
    ShowNotice("The setting couldn't be saved");
    return;
  }
  const std::string host = core::HostOf(url);
  if (core::ProofAutomatic(url)) {
    CHECK_TRACE("proof: checks " << host << " by itself");
    ShowNotice("Argo Proof checks writing on " + host);
    StartProof(browser, "focusProof");
  } else {
    CHECK_TRACE("proof: stopped checking " << host);
    ShowNotice("Automatic checks are off on " + host);
    if (const auto world = proof_worlds_.find(browser->GetIdentifier()); world != proof_worlds_.end()) {
      RunProofCommand(browser, world->second.serial, "endProof", false);
    }
  }
}

void BrowserWindow::StartProof(CefRefPtr<CefBrowser> browser, const std::string& command) {
  if (!browser || !window_) return;
  const std::string url = browser->GetMainFrame()->GetURL().ToString();
  if (!core::ProofOn() || !core::ProofAllows(url, incognito_ || stronghold_)) return;
  const auto world = proof_worlds_.find(browser->GetIdentifier());
  if (world != proof_worlds_.end() && world->second.url == url && world->second.context) {
    if (!command.empty()) RunProofCommand(browser, world->second.serial, command, true);
    return;
  }
  MakeProofWorld(browser, url, command);
}

void BrowserWindow::MakeProofWorld(CefRefPtr<CefBrowser> browser, const std::string& url, const std::string& command) {
  const std::string script = core::ProofPageScript(ProofFolder());
  if (script.empty()) {
    CHECK_TRACE("proof: its scripts are missing");
    if (!command.empty()) ShowNotice("Argo Proof is unavailable on this page");
    return;
  }
  const int id = browser->GetIdentifier();
  const int serial = ++proof_serial_;
  proof_worlds_[id] = ProofWorld{url, 0, serial};
  // In a world of Argo's own in the top frame, which the page can't see or reach, as the Mac's extension's content
  // script runs in its own world.
  CefRefPtr<BrowserWindow> self(this);
  SendDevTools(browser, "Page.getFrameTree", CefDictionaryValue::Create(),
               [self, browser, id, serial, script, command](CefRefPtr<CefDictionaryValue> tree) {
    CefRefPtr<CefDictionaryValue> frame_tree = tree ? tree->GetDictionary("frameTree") : nullptr;
    CefRefPtr<CefDictionaryValue> frame = frame_tree ? frame_tree->GetDictionary("frame") : nullptr;
    const auto mine = [self, id, serial]() {
      const auto world = self->proof_worlds_.find(id);
      return world != self->proof_worlds_.end() && world->second.serial == serial;
    };
    if (!frame || !mine()) return;
    CefRefPtr<CefDictionaryValue> world = CefDictionaryValue::Create();
    world->SetString("frameId", frame->GetString("id"));
    world->SetString("worldName", "argo-proof");
    self->SendDevTools(browser, "Page.createIsolatedWorld", world,
                       [self, browser, id, serial, script, command, mine](CefRefPtr<CefDictionaryValue> made) {
      if (!mine()) return;
      if (!made || made->GetType("executionContextId") != VTYPE_INT) {
        self->proof_worlds_.erase(id);
        return;
      }
      const int context = made->GetInt("executionContextId");
      CefRefPtr<CefDictionaryValue> params = CefDictionaryValue::Create();
      params->SetString("expression", script);
      params->SetInt("contextId", context);
      params->SetBool("returnByValue", true);
      self->SendDevTools(browser, "Runtime.evaluate", params,
                         [self, browser, id, serial, context, command, mine](CefRefPtr<CefDictionaryValue> ran) {
        if (!mine()) return;
        if (!ran || ran->HasKey("exceptionDetails")) {
          if (self->checking_) LOG(WARNING) << "check: proof: its scripts didn't run";
          self->proof_worlds_.erase(id);
          return;
        }
        self->proof_worlds_[id].context = context;
        if (self->checking_) LOG(WARNING) << "check: proof: ready on " << core::HostOf(self->proof_worlds_[id].url);
        self->PumpProof(browser, serial);
        if (!command.empty()) self->RunProofCommand(browser, serial, command, false);
      });
    });
  });
}

void BrowserWindow::RunProofCommand(CefRefPtr<CefBrowser> browser, int serial, const std::string& command, bool again) {
  const int id = browser->GetIdentifier();
  const auto world = proof_worlds_.find(id);
  const std::string script = core::ProofCommandScript(command);
  if (world == proof_worlds_.end() || world->second.serial != serial || script.empty()) return;
  CefRefPtr<BrowserWindow> self(this);
  EvaluateInProof(browser, world->second, script, false, [self, browser, id, serial, command, again](CefRefPtr<CefDictionaryValue> answer) {
    CefRefPtr<CefDictionaryValue> inner = answer ? answer->GetDictionary("result") : nullptr;
    const bool answered = inner && inner->GetType("value") == VTYPE_STRING;
    const auto found = self->proof_worlds_.find(id);
    const bool mine = found != self->proof_worlds_.end() && found->second.serial == serial;
    if (!answered && again && mine) {
      // The world went with the page's document (a page the engine kept, or one gone back to): a new one.
      const std::string url = found->second.url;
      self->proof_worlds_.erase(found);
      self->MakeProofWorld(browser, url, command);
      return;
    }
    const std::string text = answered ? inner->GetString("value").ToString() : std::string();
    if (self->checking_) LOG(WARNING) << "check: proof: " << command << " " << (answered ? text : "no answer");
    const std::string notice = core::ProofNotice(command, answered ? &text : nullptr);
    if (!notice.empty() && self->window_ && self->ShownBrowser() && self->ShownBrowser()->IsSame(browser)) {
      self->ShowNotice(notice);
    }
    if (command == "instruct" && mine) {
      if (const std::string token = core::ProofInstructionToken(text); !token.empty()) {
        self->OpenProofInstruction(browser, serial, token);
      }
    }
  });
}

void BrowserWindow::EvaluateInProof(CefRefPtr<CefBrowser> browser, const ProofWorld& world, const std::string& expression,
                                    bool wait, std::function<void(CefRefPtr<CefDictionaryValue>)> done) {
  CefRefPtr<CefDictionaryValue> params = CefDictionaryValue::Create();
  params->SetString("expression", expression);
  if (!world.desk) params->SetInt("contextId", world.context);
  params->SetBool("returnByValue", true);
  if (wait) params->SetBool("awaitPromise", true);
  SendDevTools(browser, "Runtime.evaluate", params, std::move(done));
}

void BrowserWindow::OpenProofInstruction(CefRefPtr<CefBrowser> browser, int serial, const std::string& token) {
  const int id = browser->GetIdentifier();
  const auto world = proof_worlds_.find(id);
  if (!window_ || world == proof_worlds_.end() || world->second.serial != serial) return;
  // The page's tab went back while the editor answered: the selection is let go.
  const bool shown = ShownBrowser() && ShownBrowser()->IsSame(browser);
  CefRefPtr<BrowserWindow> self(this);
  if (shown && ProofInstruction::Open(window_, checking_, []() { SpeakSetting("speakDownload"); },
                                      [self, browser, serial, token](const std::string& style) {
                                        self->ProofInstructed(browser, serial, token, style);
                                      })) {
    return;
  }
  EvaluateInProof(browser, world->second, "argoProofBridge.instructionEnd()", false, [](CefRefPtr<CefDictionaryValue>) {});
  if (shown) ShowNotice("Argo Proof is unavailable on this page");
}

void BrowserWindow::ProofInstructed(CefRefPtr<CefBrowser> browser, int serial, const std::string& token,
                                    const std::string& style) {
  const auto world = proof_worlds_.find(browser->GetIdentifier());
  if (!window_ || world == proof_worlds_.end() || world->second.serial != serial) return;
  const bool shown = ShownBrowser() && ShownBrowser()->IsSame(browser);
  // Only a style's name goes to the page, and only while its tab is in front.
  const std::string script = shown ? core::ProofInstructionScript(token, style) : std::string();
  CefRefPtr<BrowserWindow> self(this);
  EvaluateInProof(browser, world->second, script.empty() ? "argoProofBridge.instructionEnd()" : script, false,
                  [self, browser, asked = !script.empty()](CefRefPtr<CefDictionaryValue> answer) {
    if (!self->window_ || !self->ShownBrowser() || !self->ShownBrowser()->IsSame(browser)) return;
    // The page has the keys again, for its Fix just this panel.
    if (Tab* tab = self->ShownTab(); tab && tab->view) {
      self->window_->Activate();
      tab->view->RequestFocus();
    }
    if (!asked) return;
    CefRefPtr<CefDictionaryValue> inner = answer ? answer->GetDictionary("result") : nullptr;
    const bool answered = inner && inner->GetType("value") == VTYPE_STRING;
    const std::string text = answered ? inner->GetString("value").ToString() : std::string();
    if (self->checking_) LOG(WARNING) << "check: proof: instructed " << (answered ? text : "no answer");
    const std::string notice = core::ProofNotice("instructed", answered ? &text : nullptr);
    if (!notice.empty()) self->ShowNotice(notice);
  });
}

void BrowserWindow::OpenProofDesk() {
  if (incognito_ || stronghold_) {
    // The Mac's extension isn't there in a private window.
    CHECK_TRACE("proof: no desk in a private window");
    ShowNotice("Argo Proof is unavailable in private windows");
    return;
  }
  if (!core::ProofOn()) {
    CHECK_TRACE("proof: off in Settings");
    ShowNotice("Argo Proof is off in Settings");
    return;
  }
  // One desk: a tab already showing it comes to the front with its draft.
  for (const Tab& tab : tabs_) {
    if (!core::IsProofDeskPage(tab.url)) continue;
    ShowTab(tab.id);
    return;
  }
  const std::string url = core::ProofDeskPageUrl(core::ProofDeskPage(ProofFolder()));
  if (url.empty()) {
    CHECK_TRACE("proof: the desk's files are missing");
    ShowNotice("The writing desk is unavailable");
    return;
  }
  OpenTab(url);
}

void BrowserWindow::StartProofDesk(CefRefPtr<CefBrowser> browser) {
  if (!window_ || incognito_ || stronghold_) return;
  ProofWorld world{browser->GetMainFrame()->GetURL().ToString(), 0, ++proof_serial_};
  world.desk = true;
  proof_worlds_[browser->GetIdentifier()] = world;
  CHECK_TRACE("proof: writing desk open");
  PumpProof(browser, world.serial);
}

void BrowserWindow::PumpProof(CefRefPtr<CefBrowser> browser, int serial) {
  const int id = browser->GetIdentifier();
  const auto world = proof_worlds_.find(id);
  if (world == proof_worlds_.end() || world->second.serial != serial || !window_) return;
  CefRefPtr<BrowserWindow> self(this);
  EvaluateInProof(browser, world->second, "argoProofBridge.next()", true, [self, browser, id, serial](CefRefPtr<CefDictionaryValue> answer) {
    CefRefPtr<CefDictionaryValue> inner = answer ? answer->GetDictionary("result") : nullptr;
    const auto found = self->proof_worlds_.find(id);
    const bool mine = found != self->proof_worlds_.end() && found->second.serial == serial;
    if (!inner || inner->GetType("value") != VTYPE_STRING) {
      // The world is gone (the page left): the next command makes a new one.
      if (mine) self->proof_worlds_.erase(found);
      return;
    }
    if (!mine) return;
    // Waiting again first, so the page's next message isn't held up by this one's answer.
    const std::string raw = inner->GetString("value").ToString();
    self->PumpProof(browser, serial);
    self->AnswerProof(browser, serial, raw);
  });
}

void BrowserWindow::AnswerProof(CefRefPtr<CefBrowser> browser, int serial, const std::string& message) {
  const auto world = proof_worlds_.find(browser->GetIdentifier());
  const bool desk = world != proof_worlds_.end() && world->second.desk;
  // The desk's check is answered as a page's paragraph is; it may ask nothing else.
  const std::string raw = desk ? core::ProofDeskMessage(message) : message;
  const core::ProofRequest request = core::ProofRequestFrom(raw);
  const std::string url = browser->GetMainFrame()->GetURL().ToString();
  if (!desk && request.kind == "instructionEnded") {
    // The page let go of the selection (its text, its field or its tab changed): the instruction has nothing to change.
    CHECK_TRACE("proof: instruction ended by the page");
    if (window_ && ProofInstruction::OpenOver(window_)) {
      ProofInstruction::CloseOpen();
      ShowNotice("Selection expired. Select your words and try again");
    }
    return;
  }
  // Only a website's page outside private windows is answered, as the Mac's worker checks its sender, or Proof's desk.
  const bool allowed = desk ? core::IsProofDeskPage(url) && !incognito_ && !stronghold_
                            : core::ProofAllows(url, incognito_ || stronghold_);
  if (request.kind.empty() || !allowed || !core::ProofOn()) {
    SendProofReply(browser, serial, raw, nullptr, 0);
    return;
  }
  if (request.kind == "learn") {
    const bool saved = core::ProofLearn(request.detail);
    SendProofReply(browser, serial, raw, nullptr, saved ? 2 : 3);
    return;
  }
  if (!proof_) proof_ = new ProofEngine(content_, checking_);
  CefRefPtr<BrowserWindow> self(this);
  proof_->Check(browser->GetIdentifier(), request.detail,
                [self, browser, serial, raw](std::optional<std::string> answer, bool stale) {
    self->SendProofReply(browser, serial, raw, answer ? &*answer : nullptr, stale ? 1 : 0);
  });
}

void BrowserWindow::SendProofReply(CefRefPtr<CefBrowser> browser, int serial, const std::string& raw,
                                   const std::string* answer, int state) {
  const core::ProofReply reply = core::ProofReplyFor(raw, answer, state);
  if (checking_ && !reply.summary.empty()) LOG(WARNING) << "check: proof: " << reply.summary;
  const auto world = proof_worlds_.find(browser->GetIdentifier());
  if (reply.script.empty() || world == proof_worlds_.end() || world->second.serial != serial || !window_) {
    if (reply.script.empty() && checking_) LOG(WARNING) << "check: proof: a message Proof doesn't take";
    return;
  }
  EvaluateInProof(browser, world->second, reply.script, false, [](CefRefPtr<CefDictionaryValue>) {});
}

}  // namespace argo
