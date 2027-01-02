// Argo's window: a sidebar with the address bar and the tabs on the left, the
// shown tab's page on the right. Built from CEF's Views, so it is one code path
// on Windows and, for development, on Linux.
//
// Everything here runs on CEF's UI thread.
#pragma once

#include <chrono>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "include/cef_audio_handler.h"
#include "include/cef_client.h"
#include "include/cef_download_handler.h"
#include "include/cef_menu_model.h"
#include "include/cef_menu_model_delegate.h"
#include "include/cef_urlrequest.h"
#include "include/cef_devtools_message_observer.h"
#include "include/cef_color_ids.h"
#include "include/views/cef_browser_view.h"
#include "include/views/cef_label_button.h"
#include "include/views/cef_overlay_controller.h"
#include "include/views/cef_panel.h"
#include "include/views/cef_scroll_view.h"
#include "include/views/cef_textfield.h"
#include "include/views/cef_window.h"
#include "core/app_menu.h"
#include "core/argocore.h"
#include "core/bar_reveal.h"
#include "core/gestures.h"
#include "core/now_playing.h"
#include "core/zoom.h"
#include "shell/full_screen_hint.h"
#include "shell/page_asks.h"
#include "shell/page_lens.h"
#include "include/cef_task_manager.h"
#include "shell/pointer_press.h"
#include "shell/proof_engine.h"
#include "shell/speak.h"
#include "shell/request_filter.h"

namespace argo {

class BrowserWindow : public CefWindowDelegate,
                      public CefBrowserViewDelegate,
                      public CefAudioHandler,
                      public CefButtonDelegate,
                      public CefTextfieldDelegate,
                      public CefClient,
                      public CefContextMenuHandler,
                      public CefDisplayHandler,
                      public CefFindHandler,
                      public CefFocusHandler,
                      public CefDownloadHandler,
                      public CefKeyboardHandler,
                      public CefLifeSpanHandler,
                      public CefLoadHandler,
                      public CefMenuModelDelegate {
 public:
  // The editor's Choose picture… dialog picked `path`, a PNG to try as the space's icon.
  void PictureChosen(const std::string& path);

  // Opens a window with one tab: `first` (an address or a search) or the start page.
  // With `check_file` set (the build's website check), the first page's result is
  // written there once it loads or fails, and the window closes.
  // `space`: the space it shows (New Window), else the first one.
  // `restored`: a window windows.json kept, which opens on its space, where it was.
  static void Open(const std::string& first, const std::string& check_file, const std::string& space = std::string(),
                   const core::WindowPlace* restored = nullptr);
  // At launch: every window open when Argo last closed, each on its space and where
  // it was (windows.json, as the Mac reopens them), the one in front last so it
  // stays in front with `first` and `check_file`.
  static void OpenAtLaunch(const std::string& first, const std::string& check_file);
  // New Incognito Window (Ctrl+Shift+N, the Mac's ⇧⌘N): a window of its own space,
  // whose pages load in a profile kept in memory, and which keeps nothing: no
  // tabs, history, archive, downloads list or window to reopen. `checking`: the
  // website check's steps go to the log from it too.
  // `url`: a page to open there (Open Link in Incognito Window), else the start page.
  static void OpenIncognito(bool checking, const std::string& url = std::string());
  // New Blank Window (the Mac's File ▸ Blank Window): a window of the person's own profile whose sidebar is its own
  // ("This Window"), kept nowhere. The bar's "Switch to" a space moves its tabs there and closes it.
  static void OpenBlank(bool checking);
  // New Stronghold Window (the Mac's Stronghold): an incognito window in Midnight, whose profile is its own and apart
  // from the incognito windows', and in which every site is shielded (no JIT, WebAssembly, WebGPU or device access)
  // and loads over HTTPS. It keeps nothing.
  static void OpenStronghold(bool checking);
  // Whether a browser window is open: Argo goes on while one is, or a Little Window.
  static bool AnyOpen();
  // The space of the browser window used last (not an incognito one), or the first
  // space: where a Little Window's "Open in" takes its page.
  static std::string LastUsedSpace();
  // Brings the browser window used last to the front; false when none is open.
  static bool ActivateLastUsed();
  // The window last in front, null before there is one; and the work area of the screen it is on (window_fit.h).
  static BrowserWindow* LastInFront();
  static CefRect ScreenOfLast();
  // Agents in Argo (agent_tabs.cc). AgentTabs: one of the server's requests about tabs ("tabs", "open", "show",
  // "closeTab", "update", "page"), answered; null for a tab that isn't there. AgentBrowser: a page it named, by its
  // browser's id. AgentWindow: the window with `tab`, else the one used last.
  static CefRefPtr<CefDictionaryValue> AgentTabs(const std::string& op, CefRefPtr<CefDictionaryValue> asked);
  static CefRefPtr<CefBrowser> AgentBrowser(int browser_id);
  static CefRefPtr<CefWindow> AgentWindow(const std::string& tab = std::string());
  // A Little Window's "Open in <space>": `url` (empty: the start page) as a Today tab
  // in front in the window showing `space`, the one holding it, or a new window on it.
  static void OpenInSpace(const std::string& url, const std::string& space, bool checking);
  // Quit Argo (the bar's command, the check's end): every window closes, and each
  // is kept to open again at the next launch.
  static void Quit();
  // Quit Argo, or its last window closing: `go` now, or once the person says so (Settings > "Warn before quitting", or
  // downloads still running).
  void AskToQuit(std::function<void()> go);
  // Keeps the open windows in windows.json, the one used last first; `leaving`, a
  // window closing on its own, only when it is the last.
  static void SaveWindows(const BrowserWindow* leaving = nullptr);
  // The blocker was loaded again (a list fetched): every open page gets the
  // lists' hiding rules now, not at its next load. UI thread.
  static void BlockerReloaded();
  // Shows `text` in the notice of the browser window used last (Check for Updates). UI thread.
  static void NoticeInFront(const std::string& text);
  // The search engine answered about `query` (`body` nullptr: no answer).
  void SearchSuggestionsAnswered(const std::string& query, const std::string* body);

  // CefWindowDelegate
  void OnWindowCreated(CefRefPtr<CefWindow> window) override;
  void OnWindowDestroyed(CefRefPtr<CefWindow> window) override;
  bool CanClose(CefRefPtr<CefWindow> window) override;
  void OnWindowBoundsChanged(CefRefPtr<CefWindow> window, const CefRect& new_bounds) override;
  bool OnAccelerator(CefRefPtr<CefWindow> window, int command_id) override;
  // Windows' own theme came back (at show, or a change in Windows' colours): an
  // incognito window takes its dark theme colours again.
  void OnThemeColorsChanged(CefRefPtr<CefWindow> window, bool chrome_theme) override;
  // CefViewDelegate: a theme change resets every view's background, so the
  // sidebar's colours go back on.
  void OnThemeChanged(CefRefPtr<CefView> view) override;

  // CefBrowserViewDelegate
  void OnBrowserCreated(CefRefPtr<CefBrowserView> browser_view,
                        CefRefPtr<CefBrowser> browser) override;
  // Alloy style: a Chrome style window holds at most one Chrome style
  // BrowserView, and every tab here is a BrowserView in the one window.
  cef_runtime_style_t GetBrowserRuntimeStyle() override { return CEF_RUNTIME_STYLE_ALLOY; }
  bool OnPopupBrowserViewCreated(CefRefPtr<CefBrowserView> browser_view,
                                 CefRefPtr<CefBrowserView> popup_browser_view,
                                 bool is_devtools) override;

  // CefButtonDelegate
  void OnButtonPressed(CefRefPtr<CefButton> button) override;
  void OnButtonStateChanged(CefRefPtr<CefButton> button) override;

  // CefTextfieldDelegate
  bool OnKeyEvent(CefRefPtr<CefTextfield> textfield, const CefKeyEvent& event) override;
  bool OnKeyEvent(CefRefPtr<CefBrowser> browser, const CefKeyEvent& event, CefEventHandle os_event) override;
  void OnAfterUserAction(CefRefPtr<CefTextfield> textfield) override;

  // CefViewDelegate (shared by the delegates above)
  CefSize GetPreferredSize(CefRefPtr<CefView> view) override;
  CefSize GetMinimumSize(CefRefPtr<CefView> view) override;
  void OnFocus(CefRefPtr<CefView> view) override;
  void OnWindowActivationChanged(CefRefPtr<CefWindow> window, bool active) override;
  void OnBlur(CefRefPtr<CefView> view) override;
  void OnLayoutChanged(CefRefPtr<CefView> view, const CefRect& new_bounds) override;

  // CefClient
  CefRefPtr<CefContextMenuHandler> GetContextMenuHandler() override { return this; }
  CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
  CefRefPtr<CefFindHandler> GetFindHandler() override { return this; }
  CefRefPtr<CefAudioHandler> GetAudioHandler() override { return this; }

  // CefAudioHandler: the engine asks as a page starts to sound, which is all Argo wants of it. The sound is never
  // captured (that would take it from the speakers): the answer is always no, so nothing after it is called.
  bool GetAudioParameters(CefRefPtr<CefBrowser> browser, CefAudioParameters& params) override;
  void OnAudioStreamStarted(CefRefPtr<CefBrowser>, const CefAudioParameters&, int) override {}
  void OnAudioStreamPacket(CefRefPtr<CefBrowser>, const float**, int, int64_t) override {}
  void OnAudioStreamStopped(CefRefPtr<CefBrowser>) override {}
  void OnAudioStreamError(CefRefPtr<CefBrowser>, const CefString&) override {}
  CefRefPtr<CefFocusHandler> GetFocusHandler() override { return this; }

  // CefFocusHandler: a pane of the split shown takes the keys, and becomes the shown tab.
  void OnGotFocus(CefRefPtr<CefBrowser> browser) override;
  CefRefPtr<CefDownloadHandler> GetDownloadHandler() override { return this; }
  CefRefPtr<CefKeyboardHandler> GetKeyboardHandler() override { return this; }
  CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
  CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }

  // CefKeyboardHandler: the window's shortcuts while a page has focus.
  bool OnPreKeyEvent(CefRefPtr<CefBrowser> browser, const CefKeyEvent& event, CefEventHandle os_event,
                     bool* is_keyboard_shortcut) override;
  CefRefPtr<CefRequestHandler> GetRequestHandler() override { return request_filter_; }
  CefRefPtr<CefPermissionHandler> GetPermissionHandler() override { return asks_; }

  // CefContextMenuHandler: a right click on a page (src/shell/page_menu).
  void OnBeforeContextMenu(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, CefRefPtr<CefContextMenuParams> params,
                           CefRefPtr<CefMenuModel> model) override;
  bool OnContextMenuCommand(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, CefRefPtr<CefContextMenuParams> params,
                            int command_id, EventFlags event_flags) override;

  // CefDisplayHandler
  // The page names its icon, for its tab's row (src/shell/site_icons).
  void OnFaviconURLChange(CefRefPtr<CefBrowser> browser, const std::vector<CefString>& icon_urls) override;
  void OnAddressChange(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                       const CefString& url) override;
  void OnTitleChange(CefRefPtr<CefBrowser> browser, const CefString& title) override;
  // A page fills the screen, or stops.
  void OnFullscreenModeChange(CefRefPtr<CefBrowser> browser, bool fullscreen) override;
  void OnMediaAccessChange(CefRefPtr<CefBrowser> browser, bool has_video_access, bool has_audio_access) override;
  bool OnConsoleMessage(CefRefPtr<CefBrowser> browser, cef_log_severity_t level, const CefString& message,
                        const CefString& source, int line) override;
  // The link under the pointer, for Lookout.
  void OnStatusMessage(CefRefPtr<CefBrowser> browser, const CefString& value) override;

  // CefFindHandler: how many matches the shown page has, and which one is selected.
  void OnFindResult(CefRefPtr<CefBrowser> browser, int identifier, int count, const CefRect& selection_rect,
                    int active_match_ordinal, bool final_update) override;
  // CefDownloadHandler: every download goes to the Downloads folder, without asking
  // where, as on the Mac by default, and is listed at the sidebar's foot.
  bool OnBeforeDownload(CefRefPtr<CefBrowser> browser, CefRefPtr<CefDownloadItem> download_item,
                        const CefString& suggested_name, CefRefPtr<CefBeforeDownloadCallback> callback) override;
  void OnDownloadUpdated(CefRefPtr<CefBrowser> browser, CefRefPtr<CefDownloadItem> download_item,
                         CefRefPtr<CefDownloadItemCallback> callback) override;

  // CefLifeSpanHandler
  // The pop-up blocker: a page's new tab or window that no click backs is held back and listed (the Mac's Chromium
  // pop-up blocker); the rest open as tabs (OnPopupBrowserViewCreated).
  bool OnBeforePopup(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int popup_id,
                     const CefString& target_url, const CefString& target_frame_name,
                     CefLifeSpanHandler::WindowOpenDisposition target_disposition, bool user_gesture,
                     const CefPopupFeatures& popupFeatures, CefWindowInfo& windowInfo,
                     CefRefPtr<CefClient>& client, CefBrowserSettings& settings,
                     CefRefPtr<CefDictionaryValue>& extra_info, bool* no_javascript_access) override;
  bool DoClose(CefRefPtr<CefBrowser> browser) override;
  void OnBeforeClose(CefRefPtr<CefBrowser> browser) override;

  // CefMenuModelDelegate: the blocked pop-ups' menu.
  void ExecuteCommand(CefRefPtr<CefMenuModel> menu_model, int command_id, cef_event_flags_t event_flags) override;
  void MenuWillShow(CefRefPtr<CefMenuModel> menu_model) override;
  void MenuClosed(CefRefPtr<CefMenuModel> menu_model) override;

  // CefLoadHandler
  void OnLoadingStateChange(CefRefPtr<CefBrowser> browser, bool is_loading, bool can_go_back,
                            bool can_go_forward) override;
  void OnLoadStart(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                   TransitionType transition_type) override;
  void OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                 int http_status_code) override;
  void OnLoadError(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, ErrorCode error_code,
                   const CefString& error_text, const CefString& failed_url) override;

 private:
  struct Tab {
    int id = 0;
    int browser_id = 0;                   // CefBrowser::GetIdentifier, once created
    CefRefPtr<CefBrowserView> view;      // null for a favorite or pinned tab not loaded
    CefRefPtr<CefPanel> row;              // the tab's row in the sidebar
    CefRefPtr<CefLabelButton> label;      // shows the tab when pressed
    CefRefPtr<CefLabelButton> mute;       // shown while muted; unmutes it
    CefRefPtr<CefLabelButton> developer;  // Developer Mode's host and port, shown for a site in it, or the countdown
    std::string countdown;                // the time to the next meeting, on a calendar
    CefRefPtr<CefLabelButton> close;      // closes it
    CefRefPtr<CefLabelButton> recording;  // the red dot while its page has the camera or the microphone
    // Its site's icon, the file that names it, and what its row shows now.
    mutable CefRefPtr<CefImage> icon;
    mutable std::string icon_file;
    mutable CefRefPtr<CefImage> icon_drawn;
    std::string title;
    std::string name;                     // its own name from Rename Tab…, shown in place of the title
    bool muted = false;                   // Mute / Unmute Tab, kept in sidebar.json
    std::string own_icon;                 // Change Icon…'s key (shell/tab_icon.h), empty for its site's icon
    std::string url;
    std::string saved_id;                 // its item in sidebar.json, once saved
    std::string section = "today";        // favorite, pinned or today; tabs_ keeps them in that order
    std::string parent;                   // the folder it is in, if any (favorites and pinned)
    long long last_active = 0;            // when it was last shown, seconds since 1970 (the archive clock)
    bool unloading = false;               // a favorite or pinned tab whose page is closing
    std::optional<std::chrono::steady_clock::time_point> last_shown;
    bool loading = false;
    bool can_go_back = false;
    bool can_go_forward = false;
    int split = 0;                        // the split it is a pane of (a SplitView's id), 0 for none
    int group = 0;                        // the Today group it is in (a TodayGroup's id), 0 for none
    // A sleeping tab: its page was closed to free memory and loads again when it's shown.
    bool asleep = false;
    bool video_out = false;               // its video was asked out as the tab was left
    bool capturing = false;               // the page has the camera or the microphone
    std::optional<std::chrono::steady_clock::time_point> hidden_since;  // for one never shown
    std::optional<std::chrono::steady_clock::time_point> sleep_after;   // it refused: not asked before this
    std::vector<std::string> earlier;     // what Back led to before it slept, oldest first
    std::string wake_url;                 // where it slept, and how far down
    int wake_scroll = 0;
    int referrer = 0;                     // the tab whose link opened it (an id), which Back returns to
    std::vector<core::BlockedPopup> popups;  // the pop-ups its page held back, oldest first; a new page clears it
  };
  // One of Today's groups (Arc's tab groups, as Tidy Tabs makes them): a folder in Today of tabs that sit
  // next to each other in tabs_, under a row that opens and closes it.
  struct TodayGroup {
    int id = 0;
    std::string saved_id;  // its item in sidebar.json, made here so its tabs can name it
    std::string name;
    bool open = true;
    bool held = false;     // a tab has been in it; one restored waits for its tabs, which follow it
    CefRefPtr<CefPanel> row;
    CefRefPtr<CefLabelButton> label;  // opens and closes it
  };
  // Split View (the Mac's, Arc's): Today tabs shown side by side, or stacked, as panes
  // of one item in sidebar.json. Its panes are next to each other in tabs_.
  struct SplitView {
    int id = 0;
    std::string saved_id;  // its item in sidebar.json, made here so its panes can name it
    std::string name;      // its own name, from the Mac; empty for "Split View"
    bool vertical = false; // stacked top to bottom
    int focus = 0;         // the pane with the keys, a tab id
    std::map<int, double> widths;  // a pane's (tab id's) share of its length, the Mac's width factors
    CefRefPtr<CefPanel> row;
    CefRefPtr<CefLabelButton> label;  // shows the split
  };
  // A folder among the favorites or pinned tabs.
  struct Folder {
    std::string id;       // its item in sidebar.json
    std::string name;
    std::string parent;   // the folder it is in, if any
    std::string section = "pinned";
    bool open = true;
    CefRefPtr<CefPanel> row;
    CefRefPtr<CefLabelButton> label;  // opens and closes it
    bool live = false;                // it fills itself (LiveFolders)
    std::string warning;              // what a live one warns of
    CefRefPtr<CefLabelButton> more;   // a live one's page
  };

  BrowserWindow(std::string first, std::string check_file)
      : first_(std::move(first)),
        check_file_(std::move(check_file)),
        checking_(!check_file_.empty()),
        probe_hiding_(check_file_.ends_with("argo-check-hidden.txt")),
        request_filter_(new RequestFilter(!check_file_.empty())) {}

  // Writes the website check's result and closes the window.
  void FinishCheck(const std::string& result);
  void CloseAfterCheck(int waited_ms);
  int settled_at_ms_ = -1;  // when CloseAfterCheck first saw the lists in

  void BuildSidebar();
  CefRefPtr<CefLabelButton> MakeButton(const std::string& text, const std::string& name, bool icon);
  void Relayout();
  void RemoveTab(int id);
  // Adds a tab for `view`, which may already hold a browser (a popup).
  // `view` null: a favorite or pinned tab, not loaded until it's shown.
  int AddTab(CefRefPtr<CefBrowserView> view, const std::string& section = "today");
  // Puts the tabs' rows in the sidebar in tabs_' order, favorites and pinned
  // tabs above a divider.
  void RebuildTabRows();
  // Pin/Unpin Tab, Add to Favorites (or out of them) and Move Tab to a folder:
  // the tab changes place.
  void MoveToSection(int id, const std::string& section, const std::string& folder = std::string());
  // The tab goes right after another one of its section, into that one's folder or group.
  void MoveAfter(int id, int after);
  // Folders: New Folder… and Rename Folder… (the editor), one opened or closed.
  Folder* FindFolder(const std::string& id);
  std::string AddFolder(const std::string& id, const std::string& name, const std::string& section,
                        const std::string& parent);
  void NewFolder();
  void OpenFolderEditor(const std::string& id);
  // Rename Tab…: the editor names the tab, which keeps the name until it's cleared.
  void OpenTabEditor(int id);
  // Mute / Unmute Tab: its page plays no sound, now and whenever it loads again.
  void SetMuted(Tab& tab, bool muted);
  // Change Icon…: the space editor's emoji, symbols and picture, for a tab. Save with none is Use Site Icon.
  void OpenTabIconEditor(int id);
  // Edit Pinned URL…: the page a pinned tab or favorite opens on. Replace Pinned URL with Current: the one it shows.
  void OpenPinnedPageEditor(int id);
  void SavePinnedPage();
  void ReplacePinnedPage(int id);
  void SaveTabIcon();
  void SetTabIcon(Tab& tab, const std::string& key);
  void RefreshFolderRow(const Folder& folder);
  // Opens or closes it and saves which are open (windows.json, as on the Mac).
  void SetFolderOpen(Folder& folder, bool open);
  // Collapse All Folders and Expand All Folders: the shown space's pinned folders,
  // every level, as the Mac's (favorites' folders stay as they are).
  void SetAllFoldersOpen(bool open);
  // order_: where an entry goes (the end of its folder, or of its place), and
  // whether it sits inside `folder`, however deep.
  void PlaceEntry(const std::string& key, const std::string& section, const std::string& parent);
  std::string EntryParent(const std::string& key);
  std::string EntrySection(const std::string& key);
  bool Within(const std::string& key, const std::string& folder);
  // The tab shown in place of `id` when it goes, among the loaded tabs.
  std::optional<int> SuccessorOf(int id);
  void NewTab(const std::string& address);
  // Duplicate Tab, as the Mac's: a copy of the tab's page after it (after its split
  // for a pane; in Today for a favorite), left in the background.
  void DuplicateTab(int id);
  // Reveal Tab in Sidebar, the Mac's ⌃Space: the shown tab's folders open, the
  // sidebar comes out and its list scrolls to the tab's row.
  void RevealShownTab();
  // Opens `url` exactly as given (view-source:, a duplicate) in a new tab, shown.
  void OpenTab(const std::string& url);
  // What a new browser for `url` is created with: `url`, or about:blank while
  // OnBrowserCreated adds the banner script and then loads `url`.
  std::string FirstLoad(const std::string& url);
  // Opens the tabs sidebar.json kept, without showing them. Returns the first one's id.
  // `kept`: the tabs the space had, by their items; one the file still lists stays as it is, with its page, and is
  // taken out of `kept`. Tabs the window hasn't had then wait without their pages.
  std::optional<int> RestoreTabs(std::map<std::string, Tab>* kept = nullptr);
  // The shown space's favorites again from sidebar.json, keeping the pages of the
  // ones still there: another space may have changed a list they share, or the
  // space now shows another (Share Favorites, a new profile).
  // `show_another`: when the shown tab went with them, another is shown.
  void ReloadFavorites(bool show_another = true);
  // The same for favorites or pinned tabs, once sidebar.json's were changed under the window (live folders).
  void ReloadPlace(const std::string& place, bool show_another);
  // Writes the open tabs to sidebar.json, as the Mac's Today tabs (ArgoCore only).
  void SaveTabs();
  // Archives the Today tabs left unused (the Mac's archive clock), in every space;
  // at launch, before any loads. Runs again every ten minutes.
  void ArchiveUnusedTabs(bool at_launch);
  void ArchiveUnusedTabsLater();
  // Peek (peek.cc): a link's page over the tab it was clicked in. It waits hidden while
  // another tab is shown, and goes with its tab.
  struct Peek {
    int tab = 0;
    std::string url, title;
    CefRefPtr<CefBrowserView> view;
    CefRefPtr<CefPanel> card, bar;
    CefRefPtr<CefLabelButton> heading, expand, split, close;
    CefRefPtr<CefLabelButton> veil;  // over the page behind: a press closes the Peek
    CefRefPtr<CefOverlayController> veil_overlay, overlay;
    CefRefPtr<CefOverlayController> bar_overlay;  // its toolbar, while that floats over its page
    core::BarReveal reveal;
  };
  std::vector<Peek> peeks_;  // at most one a tab
  std::string hovered_link_;  // the link under the pointer, on the page in front
  Peek* PeekOf(CefRefPtr<CefBrowser> browser);
  Peek* PeekOver(int tab);
  Peek* ShownPeek();
  // Whether the click is a Peek's to take; then it opens, or leaves for a tab.
  bool PeekTakesLink(CefRefPtr<CefBrowser> browser, const std::string& url, bool shift, bool new_tab);
  void OpenPeek(int tab, std::string url);
  void ClosePeek(int tab);
  void ExpandPeek(int tab);  // its page goes on as a Today tab
  void SplitPeek(int tab);
  void LoadPeekInTab(int tab);
  void PlacePeeks();
  void PaintPeek(const Peek& peek);
  void WatchPeekBar(int tab);
  void RefreshPeek(const Peek& peek);
  bool PeekPressed(CefRefPtr<CefButton> button);
  // Sleeping tabs: once a minute, every window's hidden pages that have been out of
  // sight long enough are asked, and those with nothing going on close.
  static void SleepTabs(bool checking);
  static void SleepTabsLater(bool checking);
  void AskToSleep(int id, const std::string& reason);
  void SleepAnswered(const std::string& mark);
  void PutToSleep(Tab& tab);
  Tab* FindHeldTab(int id);  // among the shown space's tabs and the parked ones
  // Back, which past where a tab slept loads what it led to.
  void GoBack(CefRefPtr<CefBrowser> browser);
  // The tab Back closes `tab` to when its page has nothing behind it (the Mac's BackToReferrer).
  std::optional<int> BackTarget(const Tab& tab);
  // Back past where the tab slept, `index` pages (0: the nearest).
  void GoToEarlier(CefRefPtr<CefBrowser> browser, size_t index);
  void ToggleKeepActiveSite();
  struct SleepProbe {
    int tab = 0;
    int browser_id = 0;
    std::string url, reason, refusal;
    int left = 0;    // frames, and the engine's count of calls, still to answer
    int scroll = 0;
  };
  core::SpaceSwipe space_swipe_;
  bool pinch_with_key_ = false;  // Ctrl was down as it began: the page is being zoomed with a mouse
  std::map<std::string, SleepProbe> sleep_probes_;  // by the mark their answers carry
  // "Auto archived 3 tabs" at the foot of the sidebar, once the window is active.
  void ShowArchiveNotice();
  // Says `text` at the foot of the sidebar for eight seconds (the Mac's toast).
  void ShowNotice(const std::string& text);
  // The sign-in guard: on every web page, a watch in Argo's own world of the page for a typed password (the reuse
  // check) and, on a site that looks like one in the history or pins, for a password field's focus (the lookalike
  // sheet).
  // Spaces ▸ Manage Spaces…: every space, to open, put in order, edit or delete.
  void OpenManageSpaces();
  void WatchSignIn(CefRefPtr<CefBrowser> browser, const std::string& url);
  // Leaves the watch waiting in world `context`, and again after each answer while the page stays.
  void ArmSignInWatch(CefRefPtr<CefBrowser> browser, const std::string& url, const std::string& watch, int context,
                      std::optional<core::Lookalike> lookalike);
  // A password typed on `url`: hashed off the UI thread; a reuse brings its sheet.
  void PasswordTyped(CefRefPtr<CefBrowser> browser, const std::string& url, const std::string& password);
  // Runs `expression` in `browser`'s page as the user's gesture, waiting for a
  // promise it gives; `answered` gets the value (nullptr for none) on the UI thread.
  void EvaluateInPage(CefRefPtr<CefBrowser> browser, const std::string& expression,
                      std::function<void(CefRefPtr<CefValue>)> answered);
  // Sends a DevTools method to `browser`; `answered` gets its result (nullptr when
  // it failed) on the UI thread.
  void SendDevTools(CefRefPtr<CefBrowser> browser, const std::string& method, CefRefPtr<CefDictionaryValue> params,
                    std::function<void(CefRefPtr<CefDictionaryValue>)> answered);
  std::map<int, CefRefPtr<CefRegistration>> evaluating_;  // by ask, until the page answers
  int next_evaluation_ = 1;
  // Picture in Picture: the shown page's video pops out, as the Mac's View menu does.
  void PictureInPicture();
  // The Mac's automatic Picture in Picture: `tab`'s video goes out as another tab of the space takes its place, and
  // comes home when the tab is back.
  void LeaveVideoTab(Tab& tab);
  void VideoComesHome(Tab& tab);
  void ToggleAutoPictureInPictureSite();
  // Pause All Media: what plays in every loaded page of every window pauses, and
  // nothing plays again; the toast says how many paused.
  void PauseAllMedia();
  // Copy URL as Quote (the Mac's ⌃⇧⌘C, the bar's here): the page's selection in
  // quotes with a link that scrolls to it, or a note to select some first.
  void CopyURLAsQuote(CefRefPtr<CefBrowser> browser, const std::string& url);
 public:
  // Every open settings page shows today's values again (the model's state changed).
  static void RefreshSettingsPages();
  // Settings > Sync: what every window has goes to sidebar.json before a look at the folder, and every window shows
  // the sidebar and settings a look brought, its open pages staying open.
  static void SaveEveryWindow();
  static void ShowSynced(bool settings);
  // Save Page As (Ctrl+Shift+S, the Mac's ⇧⌘S): a dialog for where, then the page
  // as one MHTML file, or its HTML for a .html name, as on the Mac.
  void SavePageAs();
  // Export Spaces…: every space's favorites and pinned tabs as a bookmarks file, where the person says.
  void ExportSpaces();
  void ExportSpacesTo(const std::string& path);
  void SavePageTo(CefRefPtr<CefBrowser> browser, const std::string& path);
 private:
  void ShowTab(int id);
  // Close Tab ("manual") and Clear Today ("clear") put a page in the archive
  // first; nullptr archives nothing (Move Tab to). A favorite or pinned tab
  // isn't closed but unloaded, and stays.
  void CloseTab(int id, const char* archive = "manual");
  void Navigate(const std::string& typed);
  // Opens `url` in the shown tab (or a new one), as if typed.
  void OpenInShownTab(const std::string& url);
  // An address typed in a new tab goes to the space its route names, and the window with it (the Mac's typed Air
  // Traffic Control). False to open it here.
  bool RouteTyped(const std::string& url);

  // The command bar: the rows under the address field while typing in it.
  // `keep`: the row chosen stays chosen, if it is still listed.
  void UpdateBar(bool complete, bool keep = false);
  // Tab in the address field: scopes the bar to what it offers, or takes the
  // completion. False when the key has nothing to do there, so the focus moves on.
  bool BarTakesTab();
  void EnterBarScope(const core::BarScope& scope);
  void LeaveBarScope();   // back to what was typed before Tab
  void CancelBarScope();  // back to the page's address
  // Puts text in the address field with the cursor after it; CEF's SetText ignores
  // an empty one.
  void SetAddressText(const std::string& text);
  // The field with a page's address as it's shown (nothing for Argo's own pages), from its start.
  void ShowAddress(const std::string& url);
  void SelectAddressAfterPress();
  void ShowBarRows();
  // Asks the search engine about what was typed, when ArgoCore says to.
  void AskForSuggestions();
  CefRefPtr<CefURLRequest> suggest_request_;  // the one in flight
  void SelectBarRow(size_t index);
  void OpenBarRow(size_t index);
  void HideBar();
  // A command row: the Mac's command id ("newTab", "duplicateTab", ...).
  void RunCommand(const std::string& id);
  // Shows `space`'s Today tabs in place of these, which stay saved in theirs.
  // `show`: the tab to show there (Next Recent Tab in All Spaces), else the one it showed last.
  void SwitchSpace(const std::string& space, int show = 0);
  // The other spaces' tabs, for the bar with "Only this space's tabs" off: read as typing starts, let go with the bar.
  struct ElsewhereTab {
    std::string space, space_name;
    core::SavedTab tab;
  };
  std::optional<std::vector<ElsewhereTab>> bar_elsewhere_;
  const std::vector<ElsewhereTab>& BarElsewhere();
  // Goes to a tab of another space, in the window that shows the space if one does.
  void ShowTabElsewhere(const std::string& space, const std::string& saved_id);
  // Moves the shown tab to the end of `space`'s Today tabs.
  bool MoveShownTab(const std::string& space);
  bool MoveTab(int id, const std::string& space);
  // A Blank Window's tabs go to the end of `space`'s Today (or to the window showing it), the shown one in front,
  // and the Blank Window closes.
  void MoveBlankTo(const std::string& space);
  // The space editor (New Space…, Edit Space…, the space's name pressed): the
  // name only on Windows. Delete Space… asks first, in the same place.
  void OpenSpaceEditor();
  void RefreshProfileChoice();
  void RefreshSymbols();
  // The icon box's text ("" empties it), without it counting as typed.
  void SetIconText(const std::string& text);
  // What was typed in the icon box, and a press on one of the icons under it.
  void IconBoxTyped();
  void PickSymbol(size_t index);
  // The background of the editor's icon or colour `button`: the chosen one's, the one under the pointer's, or none.
  void PaintChoice(CefRefPtr<CefLabelButton> button, bool chosen);
  void ChoosePicture();
  // The engine context for pages of the shown space: its profile's (nullptr: Default's).
  CefRefPtr<CefRequestContext> SpaceContext() const;
  // The shown space's pages load again in its profile, now that it changed.
  void ReloadInProfile();
  void AskDeleteSpace();
  // Clear History… (Ctrl+Shift+Delete), in the same place: a time to choose,
  // pressed through as the profile is, then Clear.
  // Clear History… (`everything` false) or Clear Browsing Data… (true: all cookies and cached files go as well, in
  // every profile, the Mac's Chrome dialog with its usual boxes ticked). The time chosen is history's.
  void AskClearHistory(bool everything = false);
  void ClearCookiesAndCache();
  // Language Settings: the panel with the languages websites are asked for in this space's profile, typed as codes.
  void OpenLanguages();
  void SaveLanguages();
  void RefreshClearChoice();
  void ClearChosenHistory();
  void CloseSpacePanel();
  void SaveSpaceName();
  void DeleteShownSpace();
  // Closes the pages parked for a space that has gone.
  void CloseParked(const std::string& space);
  // The space's name with its emoji, and its colours over the sidebar.
  void RefreshSpaceLabel();
  void RefreshSwatches();
  cef_color_t SidebarColor() const;
  // Stop Loading (Ctrl+., the Mac's ⌘.): the shown page stops loading.
  void StopLoading();
  // Next Recent Tab (`step` 1, Ctrl+Tab) and Previous Recent Tab (-1, Ctrl+Shift+Tab),
  // the Mac's ⌃Tab and ⌃⇧Tab.
  void ShowRecentTab(int step);
  // Next Recent Tab in All Spaces (`step` 1, Ctrl+`) and Previous (-1, Ctrl+Shift+`), the
  // Mac's ⌃⌥Tab and ⌃⌥⇧Tab: the same order over the tabs of every space this window holds.
  void ShowRecentTabAllSpaces(int step);
  // Reset Pinned Tab (the Mac's): the shown pinned tab or favorite goes back to the
  // page it was pinned on.
  void ResetPinnedTab(int id);
  bool CanPin(const Tab& tab);  // Pin Tab and Add to Favorites can take it
  // The sidebar's cards for what plays in tabs out of sight (src/shell/now_playing.cc).
  struct PlayingCard {
    int tab = 0;
    std::string shows;  // its title and state, as drawn
    CefRefPtr<CefPanel> row;
    CefRefPtr<CefLabelButton> title, toggle, dismiss;
  };
  void BuildNowPlaying();
  void Sounds(int browser_id);              // a page started to sound
  void StopPlaying(CefRefPtr<CefBrowser> browser);
  std::vector<int> TabsOnScreen();
  void AskPlaying();                        // asks the pages out of sight, and shows the cards
  void AskPlayer(int tab, bool toggle);
  void PlayerSaid(int tab, const std::string& media, const std::string& answer);
  void ShowPlaying(bool again);
  bool PlayingPressed(CefRefPtr<CefButton> button);
  void GoToPlaying(int tab);

  // Capture Part of the Page (the Mac's Capture…): picked on the page itself, then copied.
  void CaptureArea();
  // Capture Full Page and Capture in Portrait Mode (the Mac's File menu): the shown
  // page as a PNG on the clipboard, the whole page, or laid out for a phone at 3x.
  void CapturePage(bool portrait);
  // Copy Split as Markdown (the Mac's Edit menu): the shown split's panes as links.
  void CopySplitReferences();
  void FinishCapture(CefRefPtr<CefDictionaryValue> shot, const std::string& kind);
  // Reset all tabs in this Space (the Mac's): every pinned tab of the shown space
  // away from its page goes back; favorites stay.
  void ResetSpaceTabs();
  bool ResetToHome(Tab& tab, const core::PinnedHomePage& home);  // false: already there
  // Switch to Next / Previous Split View (the Mac's): the shown split's next pane.
  void CycleSplitPane(int step);
  // Collapse / Expand Pinned Tabs (the Mac's View menu): collapsed, the shown space's
  // pinned section lists only the open tab's row and the one last open, as the Mac.
  // Kept for every window in windows.json's collapsedPinnedSpaces.
  void TogglePinnedCollapsed();
  static std::set<std::string>& CollapsedPinned();
  // The top-level pinned row ("t<id>" or "f<id>") that holds the tab `id`, or "".
  std::string PinnedRowOf(int id);
  std::map<std::string, std::string> pinned_peek_;  // by space: the pinned row last open
  // Lookout: the pointer rests on `link` ("" when it left one) in `browser`'s page.
  void LookoutHover(CefRefPtr<CefBrowser> browser, const std::string& link);
  // The page's speculation rules made to match lookout_plan_.
  void ApplyLookout();
  // Load Pages Early on This Site, from the bar: Lookout off or on again for the shown page's site.
  // Toggle Developer Mode for this Site (Ctrl+Shift+D): the shown site's tabs show its host and port.
  void ToggleDeveloperMode();
  // The pop-up blocker: the button shows for the shown page's held-back pop-ups; its menu (also Show Blocked
  // Pop-ups) opens one or all as tabs, or always allows the site (Chromium's own pop-up setting for it).
  void RefreshPopupsButton();
  void ShowPopupsMenu();
  // Argo's menu (app_menu.cc), under its button; with the sidebar hidden, at the window's corner. Again closes it.
  struct AppMenuCard {
    std::vector<core::AppMenuRow> rows;  // as it was shown
    int serial = 0;
    int tries = 0;   // to give its page the keys
    CefRect window;  // where the window's inside was as it opened
    int room = 0;    // the height there is for it
    std::chrono::steady_clock::time_point button_pressed;  // the menu's button, while the menu was open
    CefRefPtr<CefBrowserView> view;
    CefRefPtr<CefOverlayController> overlay;
  };
  AppMenuCard app_menu_;
  void ShowAppMenu();
  std::string AppMenuPageState();
  void GiveAppMenuKeys(int serial, int tries);
  void WatchAppMenu(int serial);
  // `refocus`: the shown page has the keys again.
  void CloseAppMenu(bool refocus);
  void PressBesideAppMenu(const CefPoint& at);
  void AppMenuChanged(const std::string& key, const std::string& value);
  void ShowAppMenuZoom(const std::string& percent);
  // The pages behind Back or Forward, as the Mac's menu: a right click or a press held on the button.
  void ShowHistoryMenu(bool forward);
  void GoToHistory(const core::PageBehind& row);
  // Ctrl held: the nearest page that way opens in a new tab, and this one stays.
  void OpenHistoryPage(bool forward);
  // The rows for either, from the shown page's own history.
  void ReadHistory(bool forward, std::function<void(CefRefPtr<CefBrowser>, std::vector<core::PageBehind>)> read);
  void OpenBlockedPopups(int tab_id, std::optional<int> popup);
  void TogglePopupsSite();
  bool PopupsAllowed(CefRefPtr<CefBrowser> browser, const std::string& page);
  void ToggleLookoutSite();
  // Site Controls (Ctrl+E, the Mac's site control center): the sheet for the shown page (src/shell/site_controls).
  void OpenSiteControls();
  // Join Meeting: the call on now, else today's next, from a Google Calendar pinned tab or favorite, read by a hidden
  // page of its embed in its space's profile; the calendars one after another until one has a call.
  void JoinMeeting();
  void ReadMeetingCalendar(std::vector<core::MeetingCalendar> calendars, size_t at, std::string first);
  // Its Ad Blocking row: the shown page's host into or out of pausedFilterHosts, the blocker taking it at once.
  void ToggleFiltersSite();
  // The bar's Load the Page First on This Site: the shown page's host into or out of thirdPartiesWaitOffHosts.
  void ToggleThirdPartiesSite();
  // A plain left press, anywhere: the link under the pointer, if any, starts
  // loading before the click lands (a same-site page fully, another site's prefetched).
  void LookoutPress();
  // The bar's top row changed: load what Enter would open ahead, for a new tab.
  void LookoutTopRow();
  // Load `url` (empty: nothing) ahead once `delay_ms` pass with no other want.
  void LookoutAheadWant(const std::string& url, int delay_ms);
  void LoadAhead(const std::string& url);
  void DropAhead();
  bool IsAhead(CefRefPtr<CefBrowser> browser) const {
    return ahead_ && ahead_->browser_id && browser && browser->GetIdentifier() == ahead_->browser_id;
  }
  // Enter opens `url` in the shown new tab: the page loaded ahead becomes the tab's.
  bool TakeAhead(const std::string& url);
  // Extra Protection on This Site, from the bar: the shield off or on again for the
  // shown page's site (the Mac's site menu row).
  void ToggleSiteShield(CefRefPtr<CefBrowser> browser, const std::string& url);
  // Text over the sidebar, and the hairline in it: dark on a space's light tint,
  // light in an incognito window's dark look.
  cef_color_t Ink() const;
  cef_color_t Secondary() const;
  cef_color_t DividerColor() const;
  // An incognito window's dark look, before anything in the sidebar is drawn.
  void TakeIncognitoLook();
  // The text fields and plain views in the window's look, dark or light, through
  // the window's theme colours; `changed` tells the window's views.
  void ThemeFields(CefRefPtr<CefWindow> window, bool changed);
  // The sidebar and find bar's own buttons in the window's text colours.
  void InkControls();
  void CollectControls(CefRefPtr<CefView> view);
  // The sidebar's own colours set again, after a theme change reset them.
  void Recolor();
  // The sidebar's background, its tab list's included.
  void PaintSidebar();
  cef_color_t ShownColor() const;
  void ShowNeighbourTab(int step);
  // Go to Tab 1 to 8 (9: the last), counted as the sidebar lists them; Go to
  // Space 1 to 9; Next (1) and Previous (-1) Space, wrapping. As on the Mac.
  void GoToTab(int number);
  void GoToSpace(int number);
  // Move Tab to Space 1 to 9 (the Mac's ⌃⌘1–9, here Ctrl+Alt+1–9): the shown tab moves there, and the window follows.
  void MoveTabToSpace(int number);
  void StepSpace(int step);
  // Split View: Add Split View (Alt+Shift+=, the Mac's ⌃⇧=) opens a new pane beside
  // the shown tab, which becomes a split; Close this Split Pane (Alt+Shift+-);
  // Separate Page from Split View; Flip Split View Orientation.
  SplitView* FindSplit(int id);
  std::vector<int> PanesOf(int split) const;
  // Moves the tab in tabs_ to just after `after`.
  void PlaceTabAfter(int id, int after);
  // The Today tab that `id` is as a split's pane: itself, or a copy of a pinned tab or favorite.
  int PaneOf(int id);
  // A split of one pane, for others to join; the pane's tab.
  int StartSplit(int id);
  // Open in Split View on several picked tabs.
  void SplitTabs(const std::vector<int>& ids);
  // `link`: a page for the new pane (Open Link in Split View), else the start page with the cursor in the address.
  void AddSplitView(const std::string& link = std::string());
  // A link opened from the page of the tab `source` (0: none): a new Today tab, `front` shown, else loading behind.
  void OpenLink(const std::string& url, bool front, int source);
  // Settings > "Open background tabs below the current tab": below `source`, after those it opened there before.
  void PlaceBelow(int id, int source);
  bool LinkClicked(CefRefPtr<CefBrowser> browser, const std::string& url, int disposition, bool user_gesture);
  void CloseSplitPane();
  // Takes the pane out of its split, to just after it; `show` shows it alone.
  void SeparateFromSplit(int id, bool show);
  void FlipSplitOrientation();
  void ExpandSplitPane();
  // A split left with one pane or none goes; its pane stays where it was.
  void DissolveLoneSplits();
  // The page side: the shown tab, or every pane of its split, side by side or stacked.
  void LayoutContent();
  void RefreshSplitRow(const SplitView& split);
  std::vector<SplitView> splits_;
  int next_split_ = 1;
  // Hide Sidebar (Ctrl+S, kept in windows.json). While hidden it shows again
  // for what lives in it (the address field, the space editor, the downloads
  // list) and hides once that's done.
  void ToggleSidebar();

  // The sidebar with the mouse (sidebar_mouse.cc). Its rows on screen, top first, with the ids ArgoCore answers in: "t" and
  // a tab's id, "f" a folder's, "g" a group's, "s" a split's.
  std::vector<core::SidebarRowPlace> SidebarRows();
  bool OverSidebar(const CefPoint& at);
  // Two fingers or the wheel over the sidebar: sideways changes the space. True when the list doesn't scroll by it.
  bool SidebarWheel(double right, double down, bool shift);
  // A page pinched inward at its actual size: its summary, when Ask About This Page is on (the Mac's ArgoPagePinch).
  bool PinchSaid(CefRefPtr<CefBrowser> browser, const std::string& text);
  void SummarizePinched(int browser_id);
  // A video ad's Skip button asks for a real press.
  bool SkipSaid(CefRefPtr<CefBrowser> browser, const std::string& text);
  // Whether something floating in the window (Argo's menu, a card, the tab switcher) is over this point: the mouse is its
  // own there, whatever of the sidebar or the toolbar lies under it.
  bool UnderOverlay(const CefPoint& at);
  // A right press on a row opens its menu, below the rows the space's. True takes the press.
  bool SidebarRightPress(const CefPoint& at);
  void ShowSidebarMenu(const std::string& key, const CefPoint& at);
  bool SidebarMenuPicked(int command);
  void RunSidebarItem(const std::string& item, const std::string& key);
  // Takes these tabs out of the sidebar, pinned ones and favorites too, and keeps them in the archive.
  void ArchiveTabs(const std::vector<int>& ids);
  // The folder, the ones inside it and their tabs go; the tabs are kept in the archive.
  void DeleteFolder(const std::string& id);
  // tabs_ in the sidebar's order: favorites and pinned tabs as order_ has them, then Today.
  void SortTabs();
  void DropRow(const std::string& key, const core::SidebarLanding& landing);
  // Tabs picked with Ctrl- or Shift-click, which the menu, a drag, Ctrl+W and Copy URL act on together. False when `id`
  // can't be picked.
  bool PickRow(int id, bool range);
  void ClearPicks(int anchor = 0);
  // The picked tabs, in the sidebar's order.
  std::vector<int> Picked();
  void RunPicked(const std::string& item);
  // Ctrl+W with several picked: with a Today tab among them all go to the archive, else they only lose their pages.
  bool ClosePicked();
  // Another tab comes to the front when the one shown is among `going`.
  void ShowBesides(const std::vector<int>& going);
  void MoveToNewSpace(const std::vector<int>& ids);
  std::set<int> picks_;
  int pick_anchor_ = 0;  // where the next Shift-click's run starts
  void ShowDropLine(const std::optional<core::SidebarLanding>& landing);
  // The sidebar's edge on the page's side; 0 hides it.
  bool OverSidebarEdge(const CefPoint& at);
  void ResizeSidebar(int width);
  static int SidebarWide();
  PointerDrag::Press SidebarPress(const CefPoint& at);
  void SidebarDragged(const CefPoint& at);
  void SidebarReleased(const CefPoint& at);
  static void WatchSidebar();
  // A folder's preview (folder_preview.cc): a rest on a closed folder lists its tabs in a card beside the sidebar, and on a
  // favorite or pinned tab of Linear, Notion, Figma or Confluence the pages visited there.
  struct FolderPreview {
    std::string folder;             // or "tab:<id>", a favorite or pinned tab with its site's recent pages
    std::vector<std::string> urls;  // those pages, after the address of a new one
    int serial = 0;
    int tries = 0;      // to give its page the keys
    bool held = false;  // typed in, or its menu opened: it stays when the pointer leaves
    CefRefPtr<CefBrowserView> view;
    CefRefPtr<CefOverlayController> overlay;
  };
  FolderPreview folder_preview_;
  // The folders' icons (Change Icon in a folder's menu), of every space; read once, and again once sync brought others.
  static std::optional<std::map<std::string, core::FolderIcon>> folder_icons_;
  static const std::map<std::string, core::FolderIcon>& KeptFolderIcons();
  std::string hover_folder_;  // the closed folder, favorite or pinned tab under the pointer
  int hover_serial_ = 0;
  std::string PreviewedAt(const CefPoint& at);
  CefRefPtr<CefPanel> PreviewedRow(const std::string& previewed);
  std::string RecentPagesOf(const std::string& previewed, int* count, std::vector<std::string>* urls);
  // What a Gmail, Outlook or Google Calendar tab's card was made of, by space and address: read again after a minute, in memory only.
  struct SiteCard {
    std::chrono::steady_clock::time_point asked;
    std::chrono::steady_clock::time_point came;
    bool reading = false;
    std::string rested;  // the tab whose card waits for the answer, if any
    int status = -1;  // the site's answer, once it came
    std::string body;
  };
  std::map<std::string, SiteCard> site_cards_;
  // Whether that tab's card can open now; otherwise its site is asked, and the card opens when it answers.
  bool SiteCardReady(const std::string& previewed, const Tab& tab, const core::SiteCardSource& source);
  // Whether what was read is at most `fresh` old; otherwise it is asked again.
  bool ReadSiteCard(const core::SiteCardSource& source, std::chrono::seconds fresh);
  // The time to the next meeting on this space's Google Calendar favorites and pinned tabs, looked at every half minute.
  void WatchCountdowns();
  void TickCountdowns();
  void RefreshCountdowns();
  void FolderHover(const CefPoint& at);
  std::string FolderPreviewState(const std::string& id, int* count);
  void OpenFolderPreview(const std::string& id);
  void GiveFolderPreviewKeys(int serial, int tries);
  CefRect FolderPreviewPlace();  // on the screen
  void WatchFolderPreview(int serial, int away);
  // `refocus`: the shown page has the keys again.
  void CloseFolderPreview(bool refocus);
  void PressBesideFolderPreview(const CefPoint& at);
  void FolderPreviewChanged(const std::string& key, const std::string& value);
  void RefreshFolderPreview();
  void RunPreviewedItem(const std::string& item, int id);
  // Open in Split View: the tab beside the page shown, or in its split.
  void SplitWithShown(int id);
  // For the website check's pointer: where the rows and the edge are, once they have been laid out.
  void TraceSidebar();
  // What the window's pages ask for: permissions, sign-ins, links to other apps (src/shell/page_asks).
  void MakeAsks();
  bool PageShown(CefRefPtr<CefBrowser> browser);
  CefRefPtr<PageAsks> asks_;
  // Full screen: a page's own (a video) hides the sidebar and the split's other panes until it, Esc or anything that
  // needs the window ends it; F11 (Enter / Exit Full Screen) is the window's, sidebar and all.
  void ToggleFullScreen();
  // Ends the page's full screen; `tell_page` when the page doesn't know yet.
  void LeavePageFullScreen(bool tell_page);
  int full_screen_browser_ = 0;           // the page filling the screen
  bool quit_asked_ = false;               // Quit's question is up
  bool quit_agreed_ = false;              // it was answered yes: the window closes without it
  bool full_screen_window_ = false;       // the window filled it already (F11)
  bool full_screen_sidebar_ = false;      // the sidebar was in sight
  FullScreenHint full_screen_hint_;
  // The Mac's toast for a tab that opened behind while the sidebar is hidden: a click shows the newest.
  FullScreenHint tab_toast_;
  void TabOpenedBehind(int id);
  void PeekSidebar();
  // The toolbar (toolbar.cc): the address field's row in the sidebar, above the page or floating over it.
  static void ToolbarSettingChanged();                 // every window follows the settings
  void ToggleToolbarSetting(const std::string& key);   // showToolbar or autoHideToolbar
  core::ToolbarPlace WantedToolbarPlace();
  void PlaceToolbar();
  void PlaceToolbarSoon();
  void MoveToolbar(core::ToolbarPlace place);
  static void ToolbarRow(CefRefPtr<CefPanel> panel);
  void PaintToolbar();
  void ShowToolbarPlace();                             // the bar it is in, shown, hidden and as wide as the page
  int ToolbarOverPage() const;                         // the height it takes at the page's top now
  void FloatBarRows();
  void PlaceBarRows();                                 // the command bar's rows, under a field outside the sidebar
  void BringOutAddress();                              // whatever has the field, before it gets the keys
  void BringOutToolbar();
  void WatchToolbar(int serial);
  bool OverToolbar(const CefPoint& at);
  bool OverAddress(const CefPoint& at);
  // Cut, Copy and Paste from the address field's menu.
  void EditAddress(cef_text_field_commands_t command);
  // The sidebar goes to the side Settings has it on.
  void PlaceSidebar();
  // The find bar over the page's corner, beside a sidebar on the right.
  void PlaceFindBar();
  // The tab list's size in its scroll view: the view's own while its rows fit, or as tall as they are.
  void FitTabList();
  CefRefPtr<CefView> BuildTabScroll();
  void PlaceTabBarSoon();
  void PlaceTabBar();
  void PaintTabThumb();
  // The wheel moves the list without a word: followed for as long as the pointer is over it.
  void WatchTabScroll(const CefPoint& at);
  void ScrollTabsTo(int offset);
  void KeepShownTabInSight();
  bool PressTabBar(const CefPoint& at);
  void DragTabBar(const CefPoint& at);
  // The space editor's icons, while its Save and Cancel fit under them.
  void FitSpacePanel();
  void SettleSidebar();
  // Clear Cache and Refresh (`cookies` false) or Clear Cookies and Refresh on the shown page.
  void ClearSiteDataAndReload(bool cookies);
  std::map<int, CefRefPtr<CefRegistration>> clearing_;  // by browser id, until the engine answers
  // Zoom In, Zoom Out and Zoom to Actual Size on the shown page.
  void Zoom(core::ZoomStep step);
  // More than one window: each space shows in one window at a time, which holds
  // its tabs. New Window (Ctrl+N) opens on a space no window shows, else a new one.
  void OpenNewWindow();
  // The other open window that shows `space`, or with `shown_only` false also
  // one that keeps it parked; null for none.
  BrowserWindow* HolderOf(const std::string& space, bool shown_only);
  // Lets go of a parked space another window will show: its pages here close.
  void ReleaseParked(const std::string& space);
  // A page that has agreed to close (DoClose) leaves the window: its view goes and,
  // let go, takes the page with it, so OnBeforeClose follows.
  void LetClosedPageGo(int browser_id);
  // The spaces changed (added, renamed, deleted): every window's list again.
  void SpacesChanged();
  void Activate();
  // Share Favorites changed: every window shows its space's list again.
  void FavoritesReshaped();
  std::string wanted_space_;  // the space Open was given
  std::string window_id_;     // its WindowSession's id in windows.json
  std::optional<core::WindowPlace> restored_;  // as windows.json kept it, for a window opened at launch
  CefRect last_bounds_;       // where it was last, neither maximized nor minimized
  unsigned long long activated_ = 0;  // when it was last in front, counted across windows

  // Settings… (Ctrl+,): Argo's own page in a tab, or the tab that has it. A change
  // on it comes back through its address (OnAddressChange) with this window's token.
  void OpenSettings();
  // The settings rows, with Settings ▸ Max's line on Windows' on-device model under its switch.
  // The settings page's rows, with Max's model state and the engine's own Secure DNS and spell check (for
  // `context`, the space's profile; null: the default one).
  static std::vector<core::SettingRow> SettingsRowsWithModel(CefRefPtr<CefRequestContext> context,
                                                            const std::string& profile);
  // The folder name of the shown space's profile.
  std::string SpaceProfile() const;
  void PickDownloadFolder();
  // Secure DNS ("secureDNS") and spell check ("spellCheck") from the settings page, written to the engine.
  void ApplyEngineSetting(const std::string& key, const std::string& value);
  void SyncSetting(const std::string& key);
  void ShowSyncedSpace();
  void ReloadSpaceTabs();
  void ApplySetting(const std::string& key, const std::string& value);
  std::string settings_token_ = NewSettingsToken();
  // Open Library… and View Media…: Argo's own page of downloads, media, archived tabs and spaces, at `start`.
  void OpenLibrary(const std::string& start);
  // What the library page asked for (its fragment): "mediaopen", "mediapreview", "downloadshide", "spacesopen", ... on
  // its item `index`. `browser` is the page's, which a media preview's bigger copy goes back to.
  void LibraryAction(CefRefPtr<CefBrowser> browser, const std::string& action, int index);
  std::string library_token_ = NewSettingsToken();
  // Open Task Manager: Argo's own page of the engine's processes, given new rows every two seconds while one is open.
  void OpenTaskManager();
  void TickTaskManager();
  std::string tasks_token_ = NewSettingsToken();
  bool tasks_ticking_ = false;
  bool tasks_measured_ = false;
  CefRefPtr<CefTaskManager> tasks_manager_;
  bool tasks_traced_ = false;
  // What the library page's items stand for, by index: the media's paths, the downloads' ids and paths, the spaces' ids.
  std::vector<std::string> library_media_;
  std::vector<bool> library_media_videos_;
  std::vector<core::BoostRow> library_boosts_;
  // New Boost (empty `boost`: the shown site's, made when it has none) and View Boosts…'s rows: the editor beside the
  // window. Its changes are saved and go to every page on the site, in every window; `run_script` runs its script
  // again there (Apply code, on, delete).
  void OpenBoostEditor(const std::string& boost);
  // Edit Theme Color…: the shown space's, beside the window; each change shows in the sidebar at once.
  void OpenThemeEditor();
  // Air Traffic Control…: where links from other apps open.
  void OpenLinkRoutes();
  // Settings > Block lists' page: lists one by one, one's own, and filters.
  void OpenBlockLists();
  // Settings > Shortcuts' page, whose changes every window takes at once.
  void OpenShortcuts();
  // Gives the window the shortcuts in use.
  void SetShortcuts();
  // The shortcut a key in a page is, before the page (or after it left the key, for those websites have first).
  bool PageShortcut(CefRefPtr<CefBrowser> browser, const CefKeyEvent& event, bool after_page);
  // Agents in Argo: the open windows, and what this one does for an agent. A tab is in the shown space or in one the
  // window left, which `space` says.
  static const std::vector<BrowserWindow*>& Windows();
  static BrowserWindow* AgentHome();
  bool TakesAgents() const;
  std::pair<Tab*, std::string> AgentTab(const std::string& id);
  static CefRefPtr<CefDictionaryValue> AgentList();
  CefRefPtr<CefDictionaryValue> AgentOpen(CefRefPtr<CefDictionaryValue> asked);
  CefRefPtr<CefDictionaryValue> AgentPage(Tab& tab, const std::string& space);
  CefRefPtr<CefDictionaryValue> AgentShow(int id, const std::string& space, bool activate);
  CefRefPtr<CefDictionaryValue> AgentClose(int id, const std::string& space, bool owned);
  CefRefPtr<CefDictionaryValue> AgentMove(int id, const std::string& space, CefRefPtr<CefDictionaryValue> asked);
  CefRefPtr<CefDictionaryValue> AgentFolder(CefRefPtr<CefDictionaryValue> asked);
  CefRefPtr<CefDictionaryValue> AgentUpdate(int id, const std::string& space, CefRefPtr<CefDictionaryValue> asked);
  void SizeForAgent(Tab& tab);
  // Live folders: every 15 s, and as the window comes forward, the shown space's that are due are read again
  // (never in the background, as on the Mac); New Live Folder…; and one's own page.
  void TickLiveFolders();
  void LiveFoldersLater();
  void RefreshLiveFolder(const std::string& id);
  void ShowLiveState(const std::string& id);
  void OpenNewLiveFolder();
  void OpenLiveFolder(const std::string& id);
  void LiveFolderChanged(const std::string& id, const std::string& key, const std::string& value);
  std::set<std::string> live_refreshing_;  // being read now
  std::set<std::string> live_again_;       // changed meanwhile: read again after
  std::string live_open_;                  // the folder whose page is open
  // Ask About This Page / Summarize This Page (the Mac's page assistant): the Ask window beside this one, for the
  // shown page. Off until Settings turns it on; only on web pages, never in incognito.
  void OpenAskPage(bool summary);
  // The Ask page's request for `browser`'s page: a question or a summary (read the page, answer with its passages),
  // or a passage to find on it.
  void AskRequest(CefRefPtr<CefBrowser> browser, const std::string& key, const std::string& value);
  // Ask with Windows' on-device model; `tries` counts the retries with less of the page or the plain form. Falls
  // back to ShowAskPassages when the model gives no usable answer.
  void AskModel(const std::string& evaluation, const std::string& url, const std::optional<std::string>& question,
                bool incognito, const std::optional<std::string>& form, int input_limit, int tries);
  // Tidy Tab Titles: a tab just pinned gets a shorter name from Windows' on-device model (the Mac's
  // TidyTitlesService); `compact` is the shorter second try.
  void TidyTitle(int id, bool compact);
  // Tidy Tabs (the Mac's TidyTabsService): Windows' on-device model puts Today's loose tabs into groups, new ones
  // after the loose tabs and the rest into the groups Today has. Offered under the divider with six or more tabs.
  void TidyTabs();
  bool TidyTabsOffered();
  std::vector<std::string> LooseTodayKeys() const;
  void ApplyTidyPlan(const std::string& plan);
  TodayGroup* FindGroup(int id);
  int AddTodayGroup(const std::string& saved_id, const std::string& name);
  void RefreshGroupRow(const TodayGroup& group);
  std::vector<TodayGroup> groups_;
  int next_group_ = 1;
  CefRefPtr<CefPanel> playing_panel_;
  std::vector<core::PlayingTab> playing_;    // oldest first
  std::vector<PlayingCard> playing_cards_;
  bool play_asked_ = false;                  // the next look is on its way
  int capturing_area_ = 0;  // the page a part is being picked from, 0 when none
  CefRefPtr<CefPanel> tidy_row_;         // under the divider while Tidy is offered
  CefRefPtr<CefLabelButton> tidy_;       // runs Tidy Tabs
  bool tidying_ = false;
  // 5-Second Previews (Arc Max's hover cards, the Mac's LinkSummaryService): a rest of a second on a link, with Shift
  // held or on a site Arc previews on, opens a card over the page; Windows' on-device model summarizes the linked
  // page, fetched without the profile's cookies. The card goes once the pointer leaves the link and the card.
  void PreviewHover(CefRefPtr<CefBrowser> browser, const std::string& link);
  void FetchPreview(const std::string& link, const std::string& page, int serial);
  void ShowPreview(const std::string& state, const std::string& link, const std::string& card);
  void PreviewWatch(int serial);
  void ClosePreview();
  int preview_serial_ = 0;
  std::string preview_link_;    // the link under the pointer
  std::string preview_shown_;   // the link whose card shows
  double preview_rect_[4] = {0, 0, 0, 0};  // its link's rect, as fractions of the page's view
  CefRefPtr<CefBrowserView> preview_view_;
  CefRefPtr<CefOverlayController> preview_overlay_;
  // Page Lens (the Mac's View ▸ Page Lens): a capsule over the shown page magnifying what is under it, fed the engine's
  // screenshot of that area every 120 ms; dragged or moved with the arrow keys, closed with Escape, by its button, or
  // when the page, the tab, the space or the window's focus changes.
  struct Lens {
    int tab = 0;
    std::string url;
    core::LensRect rect;
    CefRefPtr<LensPage> page;
    CefRefPtr<CefBrowserView> view;
    CefRefPtr<CefOverlayController> overlay;
    int world = 0;          // Argo's isolated world in the page, for the metrics script
    bool loaded = false;    // the lens page can take pictures
    bool in_flight = false; // a capture is on its way
    bool ready = false;     // a picture is drawn
    int serial = 0;
  };
  std::optional<Lens> lens_;
  // The tab switcher (the Mac's ⌃Tab held): its cards' tab ids, the one picked, and the panel once shown.
  struct Switcher {
    std::vector<int> ids;
    int picked = 0;
    int step = 1;          // the first press's direction, for the log
    int serial = 0;
    bool shown = false;
    std::chrono::steady_clock::time_point opened;
    std::vector<int> held;  // keys down at the last look, so a held key moves once
    CefRefPtr<CefPanel> panel;
    CefRefPtr<CefOverlayController> overlay;
  };
  std::optional<Switcher> switcher_;
  int switcher_serial_ = 0;
  // Ctrl+Tab: opens the switcher on the next card (`step` -1: the last); while it is open, moves. False when it can't
  // open (no ArgoCore, or Ctrl isn't held), so the press switches at once.
  bool SwitcherPress(int step);
  void MoveSwitcher(int delta);
  void CommitSwitcher();
  void CancelSwitcher();
  void ShowSwitcherPanel();
  // Every 30 ms while open: Ctrl let go switches; Escape, Enter and the arrows as on the Mac.
  void WatchSwitcher(int serial);
  // Argo Proof (the Mac's bundled writing checker): the engine's hidden page, made when first asked, and Argo's world
  // in each page Proof runs in, by browser, with the page it was made for and its execution context.
  CefRefPtr<ProofEngine> proof_;
  struct ProofWorld {
    std::string url;
    int context = 0;
    int serial = 0;
    bool desk = false;  // the writing desk: Argo's own page, whose bridge is in the page itself
  };
  std::map<int, ProofWorld> proof_worlds_;
  int proof_serial_ = 0;
  // Proof in `browser`'s page: its world made when there is none, then `command` (focusProof, rewriteSelection,
  // endProof; empty for none, as a site checked by itself starts).
  void StartProof(CefRefPtr<CefBrowser> browser, const std::string& command);
  void MakeProofWorld(CefRefPtr<CefBrowser> browser, const std::string& url, const std::string& command);
  void RunProofCommand(CefRefPtr<CefBrowser> browser, int serial, const std::string& command, bool again);
  // Waits for the page's next message and answers it, while its world lasts.
  void PumpProof(CefRefPtr<CefBrowser> browser, int serial);
  void AnswerProof(CefRefPtr<CefBrowser> browser, int serial, const std::string& message);
  void SendProofReply(CefRefPtr<CefBrowser> browser, int serial, const std::string& raw, const std::string* answer,
                      int state);
  // The bar's and the keys' Check This Draft and Fix Selected Text: on the shown page, given the keys first.
  void ProofOnShownPage(const std::string& command);
  void ToggleProofSite();
  // The Mac popup's Open writing desk: Argo's own page in a tab, whose draft goes to the engine and nowhere else.
  void OpenProofDesk();
  void StartProofDesk(CefRefPtr<CefBrowser> browser);
  // Runs `expression` in Proof's world in the page (the desk: the page's own); the answer has its "result".
  void EvaluateInProof(CefRefPtr<CefBrowser> browser, const ProofWorld& world, const std::string& expression, bool wait,
                       std::function<void(CefRefPtr<CefDictionaryValue>)> done);
  // Type or speak an instruction for the selection the page's editor holds as `token`.
  void OpenProofInstruction(CefRefPtr<CefBrowser> browser, int serial, const std::string& token);
  void ProofInstructed(CefRefPtr<CefBrowser> browser, int serial, const std::string& token, const std::string& style);
  int lens_serial_ = 0;
  void TogglePageLens();
  void ClosePageLens(bool refocus);
  bool LensValid();
  void PlaceLens(const core::LensRect& rect);
  void LensTick(int serial);
  void LensSample();
  void LensSaid(int serial, const std::string& line);
  // An arrow key or Escape typed elsewhere in the window while the lens is open: the lens's.
  bool LensTakesKey(const CefKeyEvent& event);
  // Argo Speak (the Mac's on-device dictation; src/shell/speak.cc): the right Ctrl key held alone in a text field, or
  // Ctrl+Shift+Space twice, records the microphone through argo-speak.exe, which hears the words on this PC; they go
  // into the field as a typed word would, tidied, with a capsule under it. Escape cancels; the field losing the caret,
  // the tab, the page or the window's focus ends it.
  struct Speak {
    int serial = 0;
    bool native = false;            // the address field, else a field in a page
    int tab = 0;                    // the page's tab
    std::string url;
    CefRefPtr<CefBrowser> browser;
    int world = 0;                  // Argo's isolated world in the page, for the Mac's field scripts
    std::string token;              // the field, as the capture script named it
    bool is_private = false;        // an incognito or Stronghold window: the words go in as heard
    std::string readout = "idle";   // the capsule: idle (preparing), listening, thinking, complete
    std::string words;              // what the capsule shows
    bool listening = false;
    bool finishing = false;
    bool answered = false;          // argo-speak.exe gave its last line
    bool delivered = false;
    bool checking_focus = false;
    std::string original;           // the words as heard, while Use original can put them back
    bool can_restore = false;
    std::u16string native_text;     // the address field when listening began, and its selection
    size_t native_from = 0, native_to = 0;
    std::u16string native_after;    // the field after the insertion, and the words' place in it
    size_t inserted_from = 0, inserted_to = 0;
    bool inserted_space = false;
    core::SpeakTarget place;        // the capsule, in the page's points
    CefRefPtr<SpeakReadoutPage> page;
    CefRefPtr<CefBrowserView> view;
    CefRefPtr<CefOverlayController> overlay;
    bool page_loaded = false;
    std::shared_ptr<SpeakProcess> process;
  };
  std::optional<Speak> speak_;
  std::string speak_keys_ = "idle";  // ArgoCore's key machine: idle, waiting, holding, toggled
  int speak_serial_ = 0;
  int speak_key_serial_ = 0;         // the hold's wait and its watch on the key
  CefRefPtr<CefBrowser> speak_page_;  // the page that last had the keys
  // A key in the window, from page `page` (null: the address field): Speak's when it starts, stops or cancels it.
  bool SpeakTakesKey(const CefKeyEvent& event, CefRefPtr<CefBrowser> page);
  bool SpeakFieldInFront(CefRefPtr<CefBrowser> page);
  void SpeakInput(const std::string& input);
  void SpeakWatchKey(int serial);
  void SpeakStart(bool again);
  void SpeakBegin(int serial);
  void SpeakFinish();
  void SpeakDismiss();
  void SpeakHelperSaid(int serial, const std::string& line);
  void SpeakHelperEnded(int serial);
  void SpeakDeliver(const std::string& heard);
  void SpeakInserted(const std::string& words, const std::string& spoken, bool reversible);
  void SpeakRestore();
  void SpeakShow(const std::string& readout);
  void SpeakReadoutSaid(int serial, const std::string& line);
  void SpeakRefocus();
  void SpeakWatchFocus(int serial);
  bool SpeakHasFocus();
  void SpeakVerify(std::function<void(bool)> done);
  void SpeakScript(const std::string& kind, const std::string& text, std::function<void(CefRefPtr<CefValue>)> done);
  void SpeakEnd();
  // Settings ▸ Speak: the model's row, and its buttons (speakDownload, speakCancel, speakRemove).
  static std::vector<core::SettingRow> SpeakSettingsRows();
  static void SpeakSetting(const std::string& key);
  // Instant Links (the Mac's InstantLinksService): Shift+Enter on a search in the bar asks Windows' on-device model
  // for a plan and opens the top results as tabs, a split or a folder; a row in Today says it is searching.
  bool InstantLinksAvailable();
  void InstantLinks(const std::string& phrase);
  void OpenInstantLinks(const std::vector<std::string>& urls, const std::string& format, const std::string& title,
                        bool show);
  CefRefPtr<CefPanel> instant_row_;
  CefRefPtr<CefLabelButton> instant_label_;
  int instant_running_ = 0;
  bool instant_failed_ = false;
  // The loose Today tabs' keys the last Tidy saw, by space (the Mac's tidied set); none before any run.
  std::map<std::string, std::vector<std::string>> tidied_;
  // Tidy Downloads: a finished download kept at `path` gets a readable name from Windows' on-device model (the
  // Mac's TidyDownloadsService), and the notice says so with a way back.
  void TidyDownload(const std::string& path, const std::string& title, const std::string& url,
                    const std::string& download_url);
  void RevertTidyDownload();
  // Ask answered with the page's own passages.
  void ShowAskPassages(const std::string& evaluation, const std::string& url,
                       const std::optional<std::string>& question, bool incognito);
  std::string ask_token_ = NewSettingsToken();
  void BoostChanged(const std::string& id, const std::string& host, const std::string& key, const std::string& value);
  static void ReapplyBoosts(const std::string& host, bool run_script);
  // Zap, while its button in the boost editor is on: the shown page highlights what's under the pointer and asks before
  // it hides it (ArgoCore's BoostZap); what it hid goes into the boost. It ends with the tab or the editor.
  struct Zap {
    std::string boost;
    std::string host;
    int tab = 0;
    int world = 0;           // Argo's isolated world in the page; 0 before it's made, and again on the next page
    bool in_flight = false;  // the page is answering
    int serial = 0;
    std::string asks;        // the checks: where its popover is
  };
  std::optional<Zap> zap_;
  int zap_serial_ = 0;
  void StartZap(const std::string& boost, const std::string& host);
  void StopZap();
  void ZapTick(int serial);
  void ZapEvaluate(core::ZapStep step, std::function<void(bool, const std::string&)> answered);
  std::string boost_token_ = NewSettingsToken();
  std::vector<std::pair<std::string, std::string>> library_downloads_;
  std::vector<std::string> library_spaces_;
  static std::string NewSettingsToken();
  // Paste and Go (Ctrl+Alt+V, the bar's command): the clipboard's link opens in a
  // new tab, other text is searched there; with a field's keys (`paste` set), it
  // pastes there instead. From a page, the page first says whether it's typing.
  void PasteAndGo(const std::function<void()>& paste);
  void PasteAndGoFromPage(CefRefPtr<CefBrowser> browser);
  std::optional<std::string> PasteAndGoClipboard() const;
  CefRefPtr<CefTextfield> FocusedField();  // one of Argo's own fields with the keys, if any
  std::map<int, CefRefPtr<CefRegistration>> asking_;  // by browser id, until the page answers

  // Find in page (Ctrl+F): a bar over the page's top right corner, as on the Mac.
  void BuildFindBar();
  // Shows the bar; `focus` puts the cursor in its field. Opening finds its text
  // again on the page in front.
  void ShowFindBar(bool focus = true);
  void HideFindBar();
  // The next (or previous) match of the bar's text; opens the bar when it's hidden.
  void FindNext(bool forward);
  void UseSelectionForFind();
  // Finds the bar's text on the shown page, where the bar now follows it.
  void FindOnShownPage(bool forward);
  void RefreshFindCount();

  // The downloads list at the sidebar's foot, as the Mac's downloads tray: the
  // newest finished files, and downloads running, failed or cancelled.
  void ShowDownloads(bool open);
  void RefreshDownloads();
  // A row's name pressed: opens a finished file. Its button: shows a finished
  // file in its folder, cancels a running download, takes an ended one away.
  void OpenDownloadRow(size_t index);
  void DownloadRowAction(size_t index);

  Tab* FindTab(int id);
  // Open in the sidebar's sense: loaded, or asleep and loading when it's shown.
  static bool IsOpen(const Tab& tab) { return tab.asleep || (tab.view && !tab.unloading); }
  Tab* FindTab(CefRefPtr<CefBrowser> browser);
  Tab* FindTabByBrowser(int browser_id);
  Tab* ShownTab() { return FindTab(shown_); }
  CefRefPtr<CefBrowser> ShownBrowser();

  void PaintTabRow(const Tab& tab);
  void PaintPlainRow(CefRefPtr<CefPanel> row);          // any other row of the sidebar
  bool RepaintRowOf(CefRefPtr<CefView> button);         // false for a button in none of the sidebar's rows
  cef_color_t PointedColor() const;                     // a row's under the pointer
  cef_color_t ThumbColor() const;  // the tab list's scroll bar
  void RefreshTabRow(const Tab& tab);
  void RefreshToolbar();
  void RefreshWindowTitle();

  std::string first_;
  std::string check_file_;  // cleared once the check's result is written
  bool checking_;           // the build's website check: steps go to the log
  bool probe_hiding_;       // the check named "hidden" (PageFilterAdded)
  CefRefPtr<RequestFilter> request_filter_;
  CefRefPtr<CefWindow> window_;
  CefRefPtr<CefPanel> sidebar_;
  CefRefPtr<CefScrollView> tab_scroll_;
  CefRefPtr<CefPanel> tab_side_, tab_clip_;  // the list's place in the sidebar, and what of the scroll view is in sight
  CefRefPtr<CefPanel> tab_bar_;               // its scroll bar (tab_bar.cc)
  CefRefPtr<CefLabelButton> tab_thumb_;
  std::pair<int, cef_color_t> thumb_painted_;  // its length and colour
  int thumb_length_ = 0;
  bool tab_bar_asked_ = false;
  bool menu_in_full_ = true;
  int tabs_at_ = 0;            // how far the list was scrolled when the bar was last placed
  bool tab_scroll_watched_ = false;
  CefRefPtr<CefPanel> tab_list_;
  CefRefPtr<CefPanel> tab_divider_;  // between favorites and pinned tabs, and Today
  CefRefPtr<CefPanel> content_;
  CefRefPtr<CefPanel> page_side_;      // toolbar_ over content_
  CefRefPtr<CefPanel> nav_;            // Back, Forward, Reload and the menu; with the field between them outside the sidebar
  CefRefPtr<CefPanel> nav_gap_;        // between the buttons and the menu, in the sidebar
  CefRefPtr<CefPanel> toolbar_;        // above the page
  CefRefPtr<CefPanel> toolbar_float_;  // over the page, once it has been there
  CefRefPtr<CefOverlayController> toolbar_overlay_;
  CefRefPtr<CefPanel> bar_edge_, bar_ground_;  // the line around bar_ outside the sidebar, and what it is on
  CefRefPtr<CefOverlayController> bar_overlay_;
  core::ToolbarPlace toolbar_place_ = core::ToolbarPlace::kSidebar;
  core::BarReveal toolbar_reveal_;
  int toolbar_watch_ = 0;
  bool native_menu_open_ = false;      // Back's pages, the pop-ups or a right-click menu
  static bool toolbar_on_, toolbar_hides_;
  int content_length_ = 0;  // what LayoutContent shared out last, to share again after a resize
  CefRefPtr<CefTextfield> address_;
  CefRefPtr<CefLabelButton> back_;
  CefRefPtr<CefLabelButton> menu_;  // opens Argo's menu
  CefRefPtr<CefLabelButton> forward_;
  CefRefPtr<CefLabelButton> reload_;
  CefRefPtr<CefLabelButton> popups_;  // shown while the shown page has held back pop-ups; opens their menu
  int next_popup_ = 0;                // the last blocked pop-up's id, unique in the window
  std::vector<core::PageBehind> history_menu_;  // Back's or Forward's menu, by command (kHistoryCommand on)
  int history_browser_ = 0;                     // the page it is for
  int nav_press_ = 0;                           // counts presses on Back and Forward, for one held
  bool nav_held_ = false;                       // this one opened the menu: letting go isn't a click
  std::vector<int> popup_menu_;       // the menu's pop-up ids by command (1 on), as it was shown
  CefRefPtr<CefLabelButton> new_tab_;
  CefRefPtr<CefPanel> space_row_, new_tab_row_;  // the rows these two are in
  CefRefPtr<CefLabelButton> space_label_;     // the shown space's name; opens the editor
  CefRefPtr<CefPanel> space_panel_;           // the editor or Delete Space's question
  CefRefPtr<CefLabelButton> space_heading_;
  CefRefPtr<CefTextfield> space_name_;
  CefRefPtr<CefTextfield> space_icon_;        // the editor's emoji
  CefRefPtr<CefPanel> space_swatches_;        // the editor's colours
  CefRefPtr<CefPanel> space_symbols_;         // the editor's symbols, in rows under a line of words
  std::vector<CefRefPtr<CefLabelButton>> symbol_buttons_;
  std::vector<std::pair<std::string, std::string>> symbols_;  // SF Symbol name, Windows' glyph
  std::string chosen_symbol_;                 // the symbol the icon box shows; empty for a typed emoji or none
  std::string icon_text_;                     // the icon box's text, as last seen
  bool icon_cleared_ = false;                 // the icon was taken out in the editor: Save removes it
  CefRefPtr<CefLabelButton> space_picture_;   // Choose picture…
  std::string chosen_picture_;                // base64 PNG picked in the editor, until Save
  CefRefPtr<CefLabelButton> space_profile_;   // the editor's profile: pressing goes to the next one
  CefRefPtr<CefTextfield> space_profile_name_;  // a new profile's name
  std::vector<core::ProfileInfo> profiles_;   // as the editor opened, Default first
  size_t chosen_profile_ = 0;                 // an index of profiles_; profiles_.size() is a new one
  // Pages of a profile the space left, until the engine has closed them.
  std::vector<std::pair<int, CefRefPtr<CefBrowserView>>> retiring_;  // by browser id
  std::vector<CefRefPtr<CefLabelButton>> swatch_buttons_;
  std::vector<std::string> swatch_colors_;
  int chosen_swatch_ = -1;
  cef_color_t sidebar_color_ = 0;  // the shown space's light tint; 0 until a space has one
  cef_color_t shown_color_ = 0;    // the shown tab's row
  // Lookout, in the page the pointer is over: its browser and address, its
  // speculations ("kind\turl" lines), the link under the pointer, the rest
  // waiting to start (a count, so a newer one cancels it) and the links left,
  // each waiting out its grace.
  int lookout_browser_ = 0;
  std::string lookout_page_;
  std::string lookout_plan_;
  std::string lookout_hovered_;
  int lookout_rest_ = 0;
  int lookout_leave_count_ = 0;
  std::map<std::string, int> lookout_leaves_;
  // Lookout in the address bar (the Mac's LookoutAhead): the page Enter would open
  // in a new tab, loading in a hidden, muted page the tab takes on Enter. Gone when
  // the bar no longer offers it, or after 30 seconds.
  struct Ahead {
    std::string url;     // as asked for
    CefRefPtr<CefBrowserView> view;
    int browser_id = 0;
    std::string address, title;  // where its page is now, and its title
    bool loading = true;
    int status = 0;      // its page's HTTP status once loaded, 0 until then
  };
  std::optional<Ahead> ahead_;
  int ahead_serial_ = 0;          // a count: a newer want cancels an older one's wait
  std::string ahead_pending_;     // the address waiting for its pause
  int ahead_made_ = 0, ahead_taken_ = 0;
  cef_color_t ink_color_ = 0;      // text, 0 for Argo's ink; an incognito window's is light
  cef_color_t secondary_color_ = 0;
  cef_color_t divider_color_ = 0;
  bool dark_look_ = false;         // light text over a dark sidebar: an incognito window, or a space's dark side
  bool fields_themed_ = false;     // ThemeFields has given the window colours of its own
  std::vector<CefRefPtr<CefLabelButton>> controls_;  // every button of the sidebar and find bar that isn't a row
  CefRefPtr<CefLabelButton> downloads_title_;
  CefRefPtr<CefLabelButton> space_note_;      // Delete Space's message, two lines
  CefRefPtr<CefLabelButton> space_note_more_;
  CefRefPtr<CefLabelButton> space_confirm_;   // Save, Delete or OK
  CefRefPtr<CefLabelButton> space_cancel_;
  enum class SpacePanel { kNone, kEdit, kDelete, kOnlyOne, kFolder, kTab, kTabIcon, kPinnedPage, kClearHistory, kImport, kLanguages };
  // Import Bookmarks… (the Mac's Import Browser Data…, bookmarks only), in the same
  // place: a browser to choose, pressed through as Clear History's time, then Import.
  void AskImportBookmarks();
  // The browsers on this PC with something to bring over; the website check's own folder in a check.
  std::vector<core::ImportSource> ImportSources();
  void RefreshImportChoice();
  void ImportChosenBookmarks();
  std::vector<core::ImportSource> import_sources_;
  // The first launch's welcome (welcome.cc).
  void OpenWelcome();
  void WelcomeChanged(const std::string& key, const std::string& value);
  void WelcomeImport(size_t index);
  std::vector<core::ImportSource> welcome_sources_;
  std::vector<core::WelcomeSite> welcome_sites_;  // the ones its page shows after an import; empty: the usual ones
  size_t chosen_import_ = 0;
  std::vector<std::pair<int, std::string>> clear_choices_;  // Clear History's times
  size_t chosen_clear_ = 0;
  bool clear_everything_ = false;  // Clear Browsing Data: cookies and cached files too
  SpacePanel space_panel_mode_ = SpacePanel::kNone;
  CefRefPtr<CefPanel> find_panel_;                // the find bar, over the page
  CefRefPtr<CefOverlayController> find_overlay_;
  CefRefPtr<CefTextfield> find_field_;
  CefRefPtr<CefLabelButton> find_count_;          // "2/7"
  CefRefPtr<CefLabelButton> find_previous_;
  CefRefPtr<CefLabelButton> find_next_;
  CefRefPtr<CefLabelButton> find_close_;
  CefRefPtr<CefBrowser> find_browser_;            // the page the bar's text was last found on
  std::string find_query_;
  std::optional<int> find_matches_;               // empty until the page answers
  int find_active_ = 0;
  bool find_visible_ = false;
  CefRefPtr<CefPanel> bar_;                       // the command bar's rows
  std::vector<CefRefPtr<CefLabelButton>> bar_buttons_;
  std::vector<core::BarRow> bar_rows_;
  size_t bar_selected_ = 0;
  std::optional<core::BarScope> bar_scope_;       // what Tab scoped the bar to
  std::optional<core::BarScope> bar_offer_;       // what Tab would scope it to
  std::string bar_scope_typed_;                   // what was typed before that Tab
  CefRefPtr<CefLabelButton> bar_pill_;            // the scope's name, or the offer
  std::string bar_typed_;                         // what was typed, without the completion
  std::string bar_text_;                          // the field's text as the bar last set or saw it

  std::deque<std::string> first_loads_;  // FirstLoad's addresses, oldest first
  std::map<int, CefRefPtr<CefRegistration>> script_observers_;  // by browser id
  // The downloaded lists' hiding rules and scriptlets on each page (PageFilterScript),
  // added for its new documents and run on the one it shows; by browser id.
  struct PageFilter {
    CefRefPtr<CefDevToolsMessageObserver> observer;
    CefRefPtr<CefRegistration> registration;
    std::string script;  // the script added for new documents; empty for none
  };
  std::map<int, PageFilter> page_filters_;
  // Gives the page in `browser` the lists' script for `url`, replacing the one
  // added for an earlier page; `again` runs it even when it is the same.
  // `boost_changed`: the site's boost changed, so a page without one any more is cleared of it.
  void ApplyPageFilter(CefRefPtr<CefBrowser> browser, const std::string& url, bool again, bool boost_changed = false);
  void ApplyPageFilters();
  std::vector<Tab> tabs_;           // in sidebar order
  // The tabs of spaces the window doesn't show, pages still open, by space id.
  std::vector<Folder> folders_;
  // Favorites and pinned entries in the sidebar's order, a folder before what it
  // holds: "t<tab id>" or "f<folder id>". Today's order is tabs_'.
  std::vector<std::string> order_;
  std::string editing_folder_;  // the folder the editor names
  int editing_tab_ = 0;         // the tab Rename Tab… names
  std::set<std::string> expanded_;  // the open folders, every space's
  // A download Chromium still reports on, or one that ended without a file (this launch only).
  struct LiveDownload {
    uint32_t id = 0;
    std::string name;
    std::string path;             // where it's saved, once known
    long long received = 0;
    long long total = 0;          // 0 or less while unknown
    long long speed = 0;          // bytes a second, as Chromium measures it
    core::DownloadState state = core::DownloadState::kRunning;
    CefRefPtr<CefDownloadItemCallback> control;  // cancels it while it runs
    std::string source_title;     // the tab it started in, for Tidy Downloads (the Mac's noteSource)
    std::string source_url;
    bool asked = false;           // Windows asked where it goes
  };
  std::vector<LiveDownload> live_downloads_;  // oldest first
  // A row of the list: a finished file (`finished` its entry) or a live download.
  struct DownloadRowView {
    std::string key;                       // "f<entry id>" or "l<download id>"
    std::optional<core::FinishedDownload> finished;
    uint32_t live = 0;
    CefRefPtr<CefLabelButton> name;
    CefRefPtr<CefLabelButton> subtitle;
    CefRefPtr<CefLabelButton> action;
  };
  std::vector<DownloadRowView> download_rows_;
  CefRefPtr<CefPanel> downloads_panel_;
  CefRefPtr<CefPanel> download_list_;
  CefRefPtr<CefLabelButton> downloads_close_;
  bool downloads_open_ = false;
  CefRefPtr<CefPanel> notice_;  // after tabs were archived
  std::vector<CefRefPtr<CefLabelButton>> notice_lines_;
  int archived_pending_ = 0;          // archived since the notice last showed
  int notice_shown_ = 0;
  // The rename the notice shows (Tidy Downloads' "Download renamed to"): pressing the notice takes the old name back.
  std::optional<std::pair<std::string, std::string>> tidy_rename_;  // from, to

  struct Parked {
    std::vector<Tab> tabs;
    std::vector<SplitView> splits;
    std::vector<TodayGroup> groups;
    int shown = 0;
    std::vector<Folder> folders;
    std::vector<std::string> order;
    bool stale = false;  // sync changed sidebar.json since: its tabs are read again as the space shows
  };
  std::map<std::string, Parked> parked_;
  bool showing_synced_ = false;  // the file is newer than the tabs here: nothing is saved over it
  std::string space_;               // the shown space's id in sidebar.json
  std::vector<core::SpaceInfo> spaces_;
  int shown_ = 0;
  std::optional<int> previous_;     // the tab shown before `shown_`
  int next_id_ = 1;
  // The drag under way, of a row or the sidebar's edge.
  struct SidebarDrag {
    enum class Kind { kNone, kRow, kEdge, kBar };
    Kind kind = Kind::kNone;
    std::string key;
    CefPoint start, last;
    std::chrono::steady_clock::time_point moved_at;
    bool right = false;  // the sidebar is on the right
    int grip = 0;        // how far down the scroll bar's thumb it was taken
    bool going = false;  // past the first few pixels
    bool off = false;    // called off with Escape
    std::optional<core::SidebarLanding> landing;
  };
  SidebarDrag drag_;
  CefRefPtr<CefOverlayController> drop_line_;
  bool row_dragged_ = false;  // the release that ends a drag isn't a click
  std::chrono::steady_clock::time_point edge_pressed_;
  std::vector<core::SidebarMenuRow> sidebar_menu_;  // the open menu's rows, by command
  std::string sidebar_menu_key_;
  std::string sidebar_traced_;
  std::string colors_traced_;
  static int sidebar_width_;  // every window's, 0 until it is read
  bool window_closing_ = false;
  bool window_going_ = false;  // every page agreed to close: the window and its views are being taken down
  bool sidebar_shown_ = true;  // Hide Sidebar's switch, as windows.json keeps it
  bool incognito_ = false;     // New Incognito Window's: keeps nothing, shows no other space
  bool blank_ = false;         // New Blank Window's: its own sidebar, kept nowhere, in the person's own profile
  bool own_space_ = false;     // incognito or blank: a space sidebar.json never has, so its tabs are kept nowhere
  bool stronghold_ = false;    // New Stronghold Window's: incognito too, in its own profile, every site shielded
  // An incognito window's look: Stronghold's Midnight or incognito's.
  core::IncognitoLook WindowLook() const;

  IMPLEMENT_REFCOUNTING(BrowserWindow);
};

}  // namespace argo
