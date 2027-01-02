// ArgoCore, the Mac app's own decisions in Swift (core/Packages/ArgoCore), reached
// through its C library (core/Packages/ArgoCoreC: ArgoCoreC.dll, libArgoCoreC.so).
//
// The library is loaded at run time, in the browser process only, from the folder
// Argo runs from (or the file ARGO_CORE_LIBRARY names). Every function here asks
// ArgoCore when it is loaded and falls back to the C++ rules in this folder when it
// isn't, so a build without Swift still runs and behaves the same way.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/address.h"
#include "core/downloads.h"
#include "core/start_page.h"
#include "core/tabs.h"

namespace argo::core {

// Loads the library from `folder`, or from `override_path` when given, and reads
// the search engine from `data_dir`/settings.json. Safe to call more than once;
// only the first call loads.
void LoadArgoCore(const std::filesystem::path& folder,
                  const std::optional<std::string>& override_path,
                  const std::filesystem::path& data_dir);

// True once the library is loaded and its functions found.
bool ArgoCoreLoaded();

// For the log: "ArgoCore 7780b48 (ABI 1)", or why it isn't loaded.
std::string ArgoCoreStatus();

// What Enter in the address bar opens (TypedURL and SearchEngine), using the
// search engine in settings.json.
std::string NavigationForTyped(std::string_view typed);

// The settings' search engine: Google unless settings.json names another.
SearchEngine SettingsSearchEngine();

// The index of the tab shown after the one at `closing` closes (CloseSuccessor),
// among `count` tabs; `previous` is the tab shown just before it.
std::optional<size_t> CloseSuccessorIndex(size_t closing, std::optional<size_t> previous,
                                          size_t count);

// The Mac's shortcuts (ArgoCore's NumberedSidebarTab and WheelSpaceSwitch), with
// the C++ rules in tabs.h without it. Go to Tab `number` (1-8; 9 the last) among
// `count` tabs in the sidebar's order.
std::optional<size_t> NumberedTabIndex(int number, size_t count);
// Go to Space `number` among `count` spaces.
std::optional<size_t> NumberedSpaceIndex(int number, size_t count);
// Next Space (`step` 1) or Previous Space (-1) from the one at `index`, wrapping.
std::optional<size_t> SteppedSpaceIndex(int step, size_t index, size_t count);
// Next Recent Tab (`step` 1) or Previous Recent Tab (-1) from the tab at `current`.
std::optional<size_t> RecentTabIndex(const std::vector<RecentTab>& tabs, size_t current, int step);
// The tab switcher (the Mac's ⌃Tab held): the cards' places in `tabs`, the tab on screen first, at most five; empty
// without ArgoCore (a press then switches at once, as Next Recent Tab).
std::vector<size_t> SwitcherCards(const std::vector<RecentTab>& tabs, size_t current);
constexpr int kSwitcherShowDelayMs = 150;  // Arc's: a quicker tap never shows the panel
// A key while the switcher is open: 1 or -1 to move, 2 to switch, 3 to cancel, 0 for one it doesn't take.
int SwitcherKey(int code, bool shift);

// The address without tracking parameters, for copying a link.
std::string CleanUrl(std::string_view url);

// Settings… (Ctrl+,): the settings page's rows, as settings.json has them now.
// Empty without ArgoCore, which alone writes settings.json.
// `profile`: the folder of the profile whose downloads the page sets.
std::vector<SettingRow> SettingsRows(const std::string& profile = {});
// The value a switch on the page has.
bool SettingOn(const std::string& key);
// Where a profile's downloads go: a folder of the person's (none: Downloads), and whether to ask for each file.
struct DownloadPlace {
  bool ask = false;
  std::string folder;
};
DownloadPlace DownloadPlaceOf(const std::string& profile);
// The app a profile's "New documents" are made in, whose command the bar has; none until one is chosen in Settings.
struct DocumentApp {
  std::string id;
  std::string command;  // "New Google Doc"
  std::string url;
};
std::optional<DocumentApp> NewDocumentOf(const std::string& profile);
// Settings > Block lists' page. A change from it: false when nothing was saved, `note` what to tell the person.
std::string BlockListsState(const std::string& note, bool busy);
bool ChangeBlockLists(const std::string& key, const std::string& value, std::string* note);
// Sets one of the page's settings in settings.json, every other key kept, and
// reads again what Argo keeps from it (the search engine, Settings > Privacy's
// switches). False for a key or value the page doesn't have, or without ArgoCore.
// The shell applies the change to the engine: HTTPS-Only Mode, the blocker.
bool ChangeSetting(const std::string& key, const std::string& value);

// Settings ▸ Privacy ▸ Secure DNS and Settings ▸ Profiles ▸ "Check spelling while typing", which live in the engine
// (Local State's dns_over_https.mode and .templates, each profile's browser.enable_spellchecking), as on the Mac.
// EngineSettingsRows: their two rows for the settings page (empty without ArgoCore). SecureDNSChange: the mode and
// templates to write for the page's value; SpellCheckChange: the pref's value; nullopt for a value the page doesn't
// have. SecureDNSLine: the log's line for what is in effect.
struct EngineSettings {
  std::string dns_mode;       // "" when nothing set it
  std::string dns_templates;
  bool dns_managed = false;   // a policy sets it
  bool spell_check = true;
};
std::vector<SettingRow> EngineSettingsRows(const EngineSettings& engine);
std::optional<std::pair<std::string, std::string>> SecureDNSChange(const std::string& value);
std::optional<bool> SpellCheckChange(const std::string& value);
std::string SecureDNSLine(const std::string& mode, const std::string& templates);

// Page Lens (the Mac's View ▸ Page Lens): a capsule over the page magnifying what is under it. PageLensAllows: a
// website's page outside a private window. PageLensPlace: the lens around (x, y) in a `width` × `height` page;
// PageLensKey: moved by an arrow key ("ArrowLeft"…), nullopt for another key. PageLensCapture: for the metrics script's
// answer (JSON), the sample around the lens (page points) and the screenshot clip (document pixels) with its scale;
// nullopt when the page can't be sampled. PageLensPage: the lens's own HTML, whose console lines start with `mark`.
// All empty without ArgoCore.
struct LensRect {
  double x = 0, y = 0, width = 0, height = 0;
};
struct LensCapture {
  LensRect sample;
  LensRect clip;
  double scale = 1;
};
bool PageLensAllows(const std::string& url, bool is_private);
std::optional<LensRect> PageLensPlace(double x, double y, double width, double height);
std::optional<LensRect> PageLensKey(const LensRect& lens, const std::string& key, bool shift, double width,
                                    double height);
std::optional<LensCapture> PageLensCapture(const LensRect& lens, double width, double height,
                                           const std::string& metrics, double backing_scale);
std::string PageLensMetricsScript();
std::string PageLensPage(int width, int height, const std::string& mark);


// Paste and Go (the Mac's ⌥⌘V, Ctrl+Alt+V here): what to do with the clipboard's
// text (nullopt: none on it), `typing` when a text field has the keys. In a field
// it pastes; else a link opens in a new tab and other text is searched there.
// Copy URL as Markdown (the Mac's ⌥⇧⌘C, Ctrl+Alt+Shift+C here): "[title](address)"
// for a tab named `name` (empty: none) showing `title` at `url`. With ArgoCore the
// address loses its trackers, as Copy URL's does.
std::string MarkdownLink(const std::string& name, const std::string& title, const std::string& url);

// Copy Split as Markdown (the Mac's): the shown split's panes, in order, as
// {notice, text}; nothing when no pane may be shared, or without ArgoCore.
struct SplitPane {
  std::string name;
  std::string title;
  std::string url;
};
std::optional<std::pair<std::string, std::string>> SplitReferences(const std::vector<SplitPane>& panes);
// Copy URL as Quote (the Mac's ⌃⇧⌘C, the bar's here): the selection in curly quotes,
// then the page's address with a text fragment that scrolls to it; empty when
// nothing is selected. With ArgoCore the address loses its trackers too.
std::string QuoteLink(const std::string& selection, const std::string& url);

struct PasteAndGoOutcome {
  enum class Kind { kPaste, kAddress, kSearch, kNothing } kind = Kind::kNothing;
  std::string line;  // what opens, on one line
};
PasteAndGoOutcome PasteAndGo(bool typing, const std::optional<std::string>& clipboard);

// A tab of the window as sidebar.json keeps it: one of the shown space's Today tabs.
// `id` is the sidebar item's id, empty for a tab not saved yet.
struct SavedTab {
  std::string id;
  std::string url;
  std::string title;
  std::string section = "today";  // favorite, pinned or today (LoadSidebarTabs)
  bool folder = false;            // a folder: `title` its name, `url` empty
  std::string parent;             // the folder it is in, empty at the top of its place
  long long last_active = 0;      // when it was last shown, seconds since 1970; 0 for never
  std::string name;               // a tab's own name from Rename Tab…, empty for none
  bool muted = false;             // Mute / Unmute Tab: its page plays no sound
  // A Today split (the Mac's Split View): `id` its item, `name` its own name, its
  // panes after it naming it as `parent`. `vertical`: stacked top to bottom;
  // `focus`: the place among its panes of the one with the keys.
  bool split = false;
  bool vertical = false;
  int focus = 0;
  // Its panes' shares of its length (the Mac's width factors), in pane order, negative
  // for a pane without one; none at all for equal shares. Expand Current Split: 0 and 1.
  std::vector<double> widths;
  bool live = false;  // a folder that fills itself (LiveFolders)
  std::string icon;  // a tab's own icon from Change Icon… (its key, TabIconFile), empty for its site's
};

// Import Bookmarks… (the Mac's Import Browser Data…, bookmarks only): a browser
// with bookmarks or open tabs on this PC and its profiles, each to become a space ("Chrome",
// "Chrome · Work"), as the Mac's import lists them.
struct ImportSource {
  std::string name;
  struct Profile {
    std::filesystem::path folder;  // holds Bookmarks and/or AccountBookmarks
    std::string space;             // the new space's name
  };
  std::vector<Profile> profiles;
  // Firefox's profile holds places.sqlite instead, and Arc's one folder StorableSidebar.json, whose spaces come over.
  // Zen is Firefox with spaces.
  enum class Kind { kChromium, kFirefox, kArc, kZen } kind = Kind::kChromium;
  bool has_spaces() const { return kind == Kind::kArc || kind == Kind::kZen; }
};

// Arc, the Chromium browsers, Firefox and Zen under `local_app_data` (%LOCALAPPDATA%) and `app_data`
// (%APPDATA%, Opera's and Firefox's) with a profile holding bookmarks, in the Mac's order. Empty
// without ArgoCore.
std::vector<ImportSource> BookmarkSources(const std::filesystem::path& local_app_data,
                                          const std::filesystem::path& app_data);

// Brings each of the source's profiles in as a new space, its bookmarks bar as
// pinned tabs and folders, its other bookmarks in an "Other Bookmarks" folder and
// its last session's open tabs in Today. Fills in the new spaces' ids and
// `open_tabs` (how many open tabs came over); returns how many bookmarks came
// over, -1 when sidebar.json couldn't be written.
int ImportBookmarks(const ImportSource& source, std::vector<std::string>* spaces, int* open_tabs = nullptr);

// The welcome's sites once `source` was imported: the ones visited most in it, then the usual ones.
struct WelcomeSite {
  std::string name;
  std::string url;
  bool visited = false;
};
std::vector<WelcomeSite> WelcomeSites(const ImportSource& source);

// The first launch's welcome (Welcome.swift): whether it shows, its page's state, the settings its switches may change, what
// an import brought, as a sentence, and the sites picked for the space's favorites (their places, by commas). Done, the
// setting "welcomed" is 1.
bool WelcomeDue();
std::string WelcomeState(const std::vector<ImportSource>& browsers, bool offers_default);
bool WelcomeMayChange(const std::string& key, const std::string& value);
std::string WelcomeImported(int bookmarks, int tabs, const std::string& browser);
bool AddWelcomeFavorites(const std::string& space, const std::string& picked, const std::vector<WelcomeSite>& offered);

// A Chromium profile's last session: its newest Sessions/Session_* file, else
// an older Chromium's "Current Session"; empty for none.
std::filesystem::path LastSession(const std::filesystem::path& profile);

// The most panes a split holds: four, as Arc's, or eight with settings.json's
// splitMorePanes (the Mac's SplitPaneLimit). Four without ArgoCore.
int SplitPaneLimit();

// A Today tab the archive clock says is due.
struct DueTab {
  std::string space;
  std::string id;
  std::string url;
  std::string title;
};

// The Today tabs, in every space, unused for longer than settings.json's "Archive
// tabs after" (selected: the ids of the shown tabs, which stay). Empty without ArgoCore.
std::vector<DueTab> AutoArchiveDue(const std::vector<std::string>& selected);

// The words shown once someone is at the window after `count` tabs were archived
// ("Auto archived 3 tabs"); empty for none.
std::string AutoArchiveNotice(int count);

// Takes these items out of sidebar.json.
bool RemoveFromSidebar(const std::vector<std::string>& ids);

// The tabs `data_dir`/sidebar.json holds, in order. Empty when ArgoCore isn't loaded
// or the file has none.
// `space`: a space's id from LoadSpaces; empty (or one the file lacks) for the first space.
std::vector<SavedTab> LoadTodayTabs(const std::string& space = std::string());

// Writes `tabs` as the Today tabs of `data_dir`/sidebar.json, leaving everything else
// in the file as it is, and fills in the ids of tabs that had none. Does nothing and
// returns false when ArgoCore isn't loaded or the file can't be written.
bool SaveTodayTabs(std::vector<SavedTab>& tabs, const std::string& space = std::string());

// A space of sidebar.json.
struct SpaceInfo {
  std::string id;
  std::string title;
  std::string emoji;    // empty for a symbol, a picture or none
  std::string sidebar;  // "#RRGGBB": the sidebar's colour, the theme's light tint or its dark side
  std::string shown;    // "#RRGGBB": the shown tab's row
  int swatch = -1;      // the editor's colour the theme came from, or -1
  std::string engine;   // the space's own search engine (google, duckduckgo, bing, kagi), empty for the default
  std::string profile;  // its profile's Chromium folder ("Profile <id>"), empty for Default
  std::string symbol;   // the Mac's SF Symbol for its icon, or empty
  std::string glyph;    // the emoji Windows shows for that symbol, empty when there's none
  bool picture = false; // it has a picture (SpacePicture) as its icon
  bool dark = false;    // it shows its dark side now, with these for its text and lines
  std::string ink, secondary, divider;
};

// Settings > Sync: the sidebar, the settings and the shortcuts through an "Argo" folder in a folder a service such as
// OneDrive syncs, in the Mac's format (SettingsSyncing in ArgoCoreC decides; src/shell/sync.cc reads and writes it).
// One of the folder's files as a look found it: no text when it isn't there, `arriving` when it isn't on this PC yet.
struct SyncFile {
  std::string name;
  std::optional<std::string> text;
  bool arriving = false;
};
struct SyncAnswer {
  std::string does;  // "write": `bundle` goes to the folder, then SyncWritten; "apply": this PC's files were
                     // replaced, the windows show them, then SyncApplied; "found": a bundle to import; else empty
  bool settings = false;             // applied settings differ from the ones here
  std::vector<std::pair<std::string, std::string>> bundle;  // name and text, in the order they are written
};
// Where sync was left; `seed` tells this PC from others and is kept nowhere.
void LoadSync(const std::string& device, const std::string& seed);
std::string SyncFolder();  // the folder synced through, empty while off
std::string SyncStatus();
std::string SyncShape();   // changes when something here that syncs does, but not with when tabs were last active
SyncAnswer SyncAct(const std::string& action, const std::string& argument, const std::vector<SyncFile>& folder);
void SyncApplied();
void SyncWritten(const std::string& failure);

// Whether Windows shows apps dark, which a space on Auto follows; the shell says so.
void SetSystemDark(bool dark);
bool SystemDark();

// A profile of sidebar.json: Default (empty id and folder) and the ones made for spaces.
struct ProfileInfo {
  std::string id;
  std::string name;
  std::string folder;  // Chromium's folder for it, under the engine's own data folder
};

// The profiles, Default first. Empty without ArgoCore.
std::vector<ProfileInfo> LoadProfiles();

// Puts the space in `profile` (an id; empty for Default), or in a new profile called
// `new_name` when that isn't empty.
bool SetSpaceProfile(const std::string& space, const std::string& profile, const std::string& new_name);

// The spaces in the sidebar's order (a fresh sidebar has one, "Personal"). Empty
// without ArgoCore.
std::vector<SpaceInfo> LoadSpaces();

// All of a space's tabs: its favorites, then its pinned tabs, then its Today tabs,
// each with its section. SaveSidebarTabs writes them back the same way: a tab keeps
// its item when it moves between them, and a newly pinned tab's page becomes its
// pinned page. Fills in the ids of tabs saved for the first time.
std::vector<SavedTab> LoadSidebarTabs(const std::string& space);
bool SaveSidebarTabs(std::vector<SavedTab>& tabs, const std::string& space);

// Adds a space at the end, as the Mac makes one ("Space 2"); returns its id, empty
// when it couldn't.
std::string AddSpace();

// Writes a fresh sidebar.json when there is none, so the first space keeps its id:
// without the file every read is a new fresh sidebar with new ids, and the
// editor's changes to the first space went nowhere. True when the file is there.
bool EnsureSidebar();

// Manage Spaces put `space` at `index` of the spaces' order (clamped), as the Mac's SidebarStore.moveSpace.
bool MoveSpace(const std::string& space, int index);
// The space editor saved `title` as the space's name ("Space" for none).
bool RenameSpace(const std::string& space, const std::string& title);

// The space editor saved an icon (its first character; empty takes an emoji away)
// and a colour (an index of SpaceSwatches(), -1 keeps the theme).
bool StyleSpace(const std::string& space, const std::string& emoji, int swatch);
// Edit Theme Color…: what its page shows for the space, a JSON object (empty for none), and a change it made ("pad",
// "120x30"; "preset", "0x5"; "strength", "80"; "appearance", "light", "dark" or "auto"), saved.
std::string SpaceThemeState(const std::string& space);
bool ChangeSpaceTheme(const std::string& space, const std::string& key, const std::string& value);

// Saves the space's own search engine (google, duckduckgo, bing, kagi; empty for the
// default), as its Chromium keyword so the Mac reads it.
bool SetSpaceEngine(const std::string& space, const std::string& engine);

// The command bar searches with `engine` (a SpaceInfo's engine; empty: the settings'
// engine) until the next call: the shell calls it when a space is shown.
void UseSpaceEngine(const std::string& engine);

// The engine the command bar searches with now.
std::string SearchEngineName();

// Which folders are open (windows.json's expandedFolders, as on the Mac), and
// saving them; every other key of the file stays.
std::set<std::string> LoadExpandedFolders();
bool SaveExpandedFolders(const std::set<std::string>& open);

// Reset Pinned Tab (the Mac's): the home of the pinned tab or favorite saved as
// `item` in sidebar.json, the page it was pinned on and that page's title (empty
// when never seen). Nothing for a Today tab, or without ArgoCore.
struct PinnedHomePage {
  std::string url;
  std::string title;
};
std::optional<PinnedHomePage> PinnedHome(const std::string& item);
// Edit Pinned URL…: that home becomes the address typed; without one (Replace Pinned URL with Current) the page the tab was
// last saved on. False when nothing changed: what was typed is no address.
bool SetPinnedHome(const std::string& item, const std::string* typed);
// Folders' icons, by the folder's id: the Mac's symbol and the emoji Windows shows for it. SetFolderIcon: empty for none.
struct FolderIcon {
  std::string symbol;
  std::string emoji;
};
std::map<std::string, FolderIcon> FolderIcons();
bool SetFolderIcon(const std::string& folder, const std::string& symbol);

// Collapse / Expand Pinned Tabs: the spaces whose pinned section is collapsed
// (windows.json's collapsedPinnedSpaces, as on the Mac), and saving them.
std::set<std::string> LoadCollapsedPinned();
bool SaveCollapsedPinned(const std::set<std::string>& spaces);

// Little Window's size, as it was left (windows.json's littleWindowSize, the Mac's
// form): nothing for none, the Mac's old default, or without ArgoCore.
std::optional<std::pair<int, int>> LoadLittleSize();
bool SaveLittleSize(int width, int height);
// The space a Little Window on a link from another app opens for: one on the profile picked for the link's site in a Little
// Window before, else `last_used`. The profile (its id, empty for Default) picked for a page's site is kept in
// windows.json. LittleReload: the address a Little Window loads again once its profile changed.
std::string LittleSpaceFor(const std::string& url, const std::string& last_used);
bool RememberLittleProfile(const std::string& url, const std::string& profile);
std::string LittleReload(const std::string& opened, const std::string& shown, bool went_on);

// Where a link from another app opens (a second launch with a page; the Mac's
// Settings ▸ Links, Air Traffic Control first): a Little Window (on `space`, empty
// for the space in use), the space in use, or a space. Without ArgoCore, a Little Window.
struct LinkDestination {
  enum Kind { kLittleWindow, kRecentSpace, kSpace } kind = kLittleWindow;
  std::string space;
};
LinkDestination LinkDestinationFor(const std::string& url);
// An address typed for a new tab: the space Air Traffic Control sends it to, or empty to stay in the space in use.
std::string TypedSpaceFor(const std::string& url);
// Live folders: pinned folders that fill themselves from GitHub, GitLab, Jira or Azure DevOps, by the plugins in
// `plugins` (the Mac's, resources/live-folder-plugins). The shell runs their scripts (shell/live_folders.h).
struct LiveFolderInfo {
  std::string id;
  bool due = false;     // time to refresh it
  std::string warning;  // what its row warns of, empty for nothing
};
std::vector<LiveFolderInfo> LoadLiveFolders(const std::string& space);
// The services a new one can come from: a JSON array of {"id", "name", "about", "address"}.
std::string LiveServices(const std::filesystem::path& plugins);
// A refresh's script, for a page that says what it needs as console lines starting with `mark`, and what it was asked
// with, which ApplyLiveRefresh checks. Empty for none.
struct LiveRun {
  std::string script;
  std::string context;
};
LiveRun LiveRefresh(const std::string& folder, const std::filesystem::path& plugins, const std::string& mark);
// Whether the folder's plugin may fetch `ask` ({"url", "headers"}) from `url` (empty: the address it names, filled
// in), and with which "Name: value" headers.
bool LivePermits(const std::string& folder, const std::string& ask, std::string& url, std::vector<std::string>& headers);
// sidebar.json with the refresh's answer (empty: it never came); false when it is out of date.
bool ApplyLiveRefresh(const std::string& folder, const std::string& context, const std::string& answer);
// Takes out the space's tabs whose items left the results two minutes ago, but for those in `open`; false for none.
bool ExpireLiveTabs(const std::string& space, const std::vector<std::string>& open);
// A new one: the script that asks the plugin how it looks, for the address typed ("" for the plugin's own), then the
// folder from its answer: its id, or why there is none in `error`.
std::string LiveAddScript(const std::filesystem::path& plugins, const std::string& service, const std::string& address,
                          const std::string& mark);
std::string AddLiveFolder(const std::string& space, const std::filesystem::path& plugins, const std::string& service,
                          const std::string& answer, std::string* error);
// Its page: what it shows as JSON, and a change ("filter", "group" or "delete", its value in hex).
std::string LiveFolderState(const std::string& folder);
bool ChangeLiveFolder(const std::string& folder, const std::string& key, const std::string& value);
// Air Traffic Control's page: the routes and the spaces, a JSON object. Its changes are ChangeSetting's "linkRoutes".
std::string LinkRoutesState();
// Settings > Shortcuts. `shell`: the window's own actions, "id<TAB>name<TAB>modifiers,key ..." to a line (Ctrl 1,
// Shift 2, Alt 4). The keys to listen for, "id<TAB>modifiers,key ...<TAB>1 when websites have them first<TAB>
// the first keys' caps, | between them", with the person's changes and the bar's commands that got keys; empty without ArgoCore.
std::string ShortcutLines(const std::string& shell);
std::string ShortcutsState(const std::string& shell, const std::string& note);
// A change from the editor's page: false when nothing was saved, `note` then or otherwise what to tell the person.
bool ChangeShortcuts(const std::string& shell, const std::string& key, const std::string& value, std::string* note);
// Privacy Snapshot (the Mac's View menu): what protects the page at `address` now, as ArgoPrivacySnapshot
// says it. Without ArgoCore only the page's own rows, and no preferences.
struct PrivacySnapshotRows {
  std::string host;
  std::vector<std::pair<std::string, std::string>> details;      // the page
  std::vector<std::pair<std::string, std::string>> preferences;  // privacy preferences
};
PrivacySnapshotRows PrivacySnapshotFor(const std::string& address, bool is_private);
// The lookalike sign-in guard (the Mac's LookalikeGuard): for a host that isn't a site in the history or pins but
// looks like one, the real site and the sheet's words; nothing for any other, and nothing without ArgoCore.
struct Lookalike {
  std::string real_site;
  std::string title;
  std::string detail;
  std::string go;
  std::string stay;
};
std::optional<Lookalike> LookalikeFor(const std::string& host);
// The expression, for Argo's own world of a lookalike page, that settles with "focus" when a password field takes
// focus. Empty without ArgoCore.
std::string SignInWatchScript();
// Third parties wait (the Mac's "Load the page first", ArgoCore's ThirdPartyWait): whether embeds wait on `page`
// (the switch on, its host not turned off); the embed a frame at `address` is on `page` (its name, empty when it loads
// at once); `address` without the box's release key (empty when it has none); and the box, for Argo's own world of the
// page. All but the script are safe on the network thread. Nothing waits without ArgoCore.
bool ThirdPartiesWaitOn(const std::string& page);
// The DevTools frontend's script for `action` (console, network, elements, inspect), as the Mac asks it; empty for
// none, and without ArgoCore.
std::string DevToolsScript(const std::string& action, bool frontend_up);
// Set as Default Browser: what Windows lets Argo do (step "already", "install" or "choose"), the window's notice, and
// for "choose" the Windows Settings page to open on Argo. Without ArgoCore, the step alone.
struct DefaultBrowserStep {
  std::string step;
  std::string notice;
  std::string settings;
};
DefaultBrowserStep DefaultBrowserFor(bool registered, bool is_default);
// Check for Updates: the feed's text (empty when it couldn't be fetched) read for this copy's version. step is
// "newer" (download `setup`, keep it when its SHA-256 is `sha256`), "current", "source" (a build from source) or
// "unreadable" (also without ArgoCore); notice is the window's.
struct UpdateCheck {
  std::string step;
  std::string version;
  std::string setup;
  std::string sha256;
  std::string notice;
  std::string signature;  // the feed's, read by src/shell/updates.cc
};
UpdateCheck CheckUpdateFeed(const std::string& feed, const std::string& feed_address, const std::string& current);
// The installer downloaded: step "ready", "mismatch" or "failed" (`actual` empty, or without ArgoCore), and the notice.
struct UpdateDownload {
  std::string step;
  std::string notice;
};
UpdateDownload UpdateDownloaded(const std::string& version, const std::string& expected, const std::string& actual);
// Whether Argo checks for updates on its own now (a day after the last check; ms since 1970). Never without ArgoCore.
bool UpdateDue(int64_t last_checked, int64_t now);
// Blank Window: its header and its light tint (#RRGGBB, empty without ArgoCore, which keeps the plain sidebar).
struct BlankLook {
  std::string title;
  std::string sidebar;
  std::string shown;
  bool dark = false;  // while Windows shows apps dark, with these for its text and lines
  std::string ink, secondary, divider;
};
BlankLook BlankWindowLook();
// Language Settings: typed codes as Chromium keeps intl.accept_languages ("da,en-GB"; empty when none is left, and
// without ArgoCore, which changes nothing), and the codes' English names (the codes themselves without ArgoCore).
std::string CleanLanguages(const std::string& typed);
std::string LanguagesSummary(const std::string& codes);
std::string HeldEmbed(const std::string& address, const std::string& page);
std::string ReleasedEmbed(const std::string& address);
std::string ThirdPartiesScript();
// The password reuse check (the Mac's PasswordReuse): the watch for Argo's own world of every web page, settling with
// "typed:<password>" when a password field of 8 or more characters loses focus, and with "focus" when one takes focus
// if `watch_focus` (a lookalike page). Empty without ArgoCore.
std::string PasswordWatchScript(bool watch_focus);
// A password typed on `url`: on a familiar site (the shield leaves it open) its salted hash is kept in
// password-checks.json; elsewhere, whether it's one kept for another site, with the sheet's words. Runs PBKDF2, so
// call it off the UI thread. Never logs or keeps the password.
struct PasswordAnswer {
  bool saved = false;
  std::string save_failed;  // why password-checks.json wasn't written, if it wasn't
  bool reused = false;
  std::string other_site;
  std::string title;
  std::string detail;
  std::string ok;
};
PasswordAnswer PasswordTyped(const std::string& url, const std::string& password, bool familiar);
// What a collapsed pinned section lists of `rows` (its top-level rows, in order):
// the open tab's row and the one last open (`peek`), as the Mac's PinnedPeek.
std::vector<std::string> PinnedListed(const std::string& open, const std::string& peek,
                                      const std::vector<std::string>& rows);

// Hide Sidebar: whether the sidebar shows (windows.json's sidebarVisibleInNewWindows,
// as the Mac keeps it for new windows), and keeping it. Shown without ArgoCore.
bool SidebarShown();
bool SaveSidebarShown(bool shown);
// The width it was dragged to (windows.json's sidebarWidth), 0 for none; a drag of its edge, and the width for how far it
// went at `speed` points a second (0: hidden).
int KeptSidebarWidth();
bool SaveSidebarWidth(int width);
void BeginSidebarResize(int width);
int SidebarResizedTo(int translation, double speed);

// The sidebar's right-click menus: rows for what was clicked (SidebarMenu.Place as JSON). "-" is a line, ">" and "<" go
// around a submenu. Empty without ArgoCore.
struct SidebarMenuRow {
  std::string id;
  std::string title;
  bool enabled = true;
  bool checked = false;
};
std::vector<SidebarMenuRow> SidebarMenuRows(const std::string& place);

// Where a tab or folder dragged over the sidebar lands, from the rows on screen (SidebarRowDrop.Row).
struct SidebarRowPlace {
  std::string key;
  char kind = 't';
  std::string section;
  std::string parent;
  std::string group;
  int depth = 0;
  bool open = false;
  int top = 0;
  int height = 0;
};
struct SidebarLanding {
  std::string section;
  std::string folder;
  std::string group;
  std::string before;  // the tab or folder it goes before, empty for the end
  int line = 0;
  int depth = 0;
};
// A folder's preview: its page's state for the tabs given ({"title", "dark", "now", "tabs"}), empty without any.
std::string FolderPreviewState(const std::string& asked);
// The card beside a favorite or pinned tab on Linear, Notion, Figma or Confluence: its page's state for the tab given
// ({"url", "title", "dark", "now", "icon"}), empty for another site or with the setting off.
std::string RecentPagesState(const std::string& asked);
// Where the card beside a Gmail, Outlook or Google Calendar tab at `url` is read, with the tab's own sign-in: a feed, with a
// script a hidden page to run it in, or a hidden page of Outlook, whose requests give the script. None for another site or
// with its setting off.
struct SiteCardSource {
  std::string url;
  std::string script;
  bool outlook = false;
};
std::optional<SiteCardSource> SiteCardSourceFor(const std::string& url);
// Where the countdown to the next meeting on a Google Calendar tab at `url` is read, and what it says ("12m", "Now" or
// nothing) from the answer.
std::optional<SiteCardSource> WatchedCalendar(const std::string& url);
std::string CalendarCountdown(const std::string& answer);
// The script for Outlook's hidden page, once `params` (DevTools' Network.requestWillBeSent) shows its own sign-in to its
// service, empty until then; and whether the page went to sign in instead.
std::string OutlookScript(const std::string& params);
bool OutlookSignedOut(const std::string& url);
// That card's page state: RecentPagesState's question with the "status" and "body" that came.
std::string SiteCardState(const std::string& asked);
// Export Spaces…: every space's favorites and pinned tabs as a bookmarks file, with `date` in its heading.
std::string ExportedSpaces(const std::string& date);
// The tabs picked once `id` was clicked with Ctrl, or with Shift (`range`), in the order of `rows`, the tabs listed.
std::vector<int> PickTab(int id, bool range, const std::vector<int>& rows, const std::vector<int>& picked, int open, int anchor);
std::optional<SidebarLanding> SidebarDrop(const std::vector<SidebarRowPlace>& rows, const std::string& dragged, int y);

// A window to open at launch, or one open now, as windows.json keeps it (the Mac's
// WindowSession). The frame is on Windows' screen, top left and size; empty for none.
struct WindowPlace {
  std::string id;
  std::string space;
  std::optional<std::array<int, 4>> frame;  // x, y, width, height
  bool sidebar = true;
  bool maximized = false;
};

// The windows to open at launch, the one in front first, never none: windows.json's
// windows on the spaces they showed, a space in one window at a time, while
// settings.json's "restore windows from previous session" is on (else the first
// one). `primary_height`: the main display's height, which turns the Mac's frames
// into Windows'. Without ArgoCore, one window on the first space.
std::vector<WindowPlace> WindowsToRestore(const std::vector<std::string>& spaces, int primary_height);

// Keeps the open windows in windows.json, the one in front first, every other key kept.
bool SaveOpenWindows(const std::vector<WindowPlace>& windows, int primary_height);

// The editor's colours as "#RRGGBB", from ArgoCore; empty when it isn't loaded.
std::vector<std::string> SpaceSwatches();

// The editor's symbols: SF Symbol name and the icon-font character Windows shows for it.
std::vector<std::pair<std::string, std::string>> SpaceSymbols();

// The space's icon becomes `symbol` (one of SpaceSymbols), in place of an emoji or picture.
bool SetSpaceSymbol(const std::string& space, const std::string& symbol);

// The space's picture as base64 PNG (empty for none), and giving it one: a PNG no
// larger than the Mac keeps; anything else changes nothing.
std::string SpacePicture(const std::string& space);
bool SetSpacePicture(const std::string& space, const std::string& base64);
// Every tab the space holds (pinned, folders, Today, its own favorites), for the
// archive before Delete Space.
std::vector<SavedTab> SpaceTabs(const std::string& space);
// Removes the space and all it held; false for the only space.
bool DeleteSpace(const std::string& space);

// Adds a tab for `url` at the end of `space`'s Today tabs (Move Tab to a space).
bool AddTodayTab(const std::string& space, const std::string& url, const std::string& title);

// ---- Command bar ------------------------------------------------------------

// What the window passes for each tab, in sidebar order.
struct BarTab {
  std::string url;
  std::string title;
  double age = -1;  // seconds since it was last shown, -1 for never
  std::string id;   // its item in sidebar.json, once saved
};

// A row of the command bar. kind: "navigate", "search", "tab", "history", "site",
// "command" (url: the command's id, such as "newTab"), "space" (Switch to; url: the
// space's id) or "move" (Move Tab to; url: the space's id).
struct BarRow {
  std::string kind;
  std::optional<size_t> tab;  // for a "tab" row, its place among the tabs given
  std::string url;
  std::string title;
  std::string subtitle;
};

// What Tab scopes the bar to: a site to search ("youtube" Tab), the open tabs ("%"
// Tab) or the browser's actions (Tab on the empty field).
struct BarScope {
  std::string id;     // "site:youtube.com", "tabs" or "actions"
  std::string name;   // "YouTube"
  std::string color;  // the pill's, "#RRGGBB", or empty
};
inline BarScope ActionsScope() { return {"actions", "Actions", {}}; }

struct BarResult {
  std::string completion;  // what the typed text completes to, empty for nothing
  std::optional<BarScope> scope;  // what Tab would scope the bar to
  std::vector<BarRow> rows;
};

// The rows for `query`, best first, as the Mac app ranks them (ArgoCore). Without
// ArgoCore: only the row for what was typed. `shown` is left out.
// `spaces` and `shown_space` give the "Switch to" and "Move Tab to" rows. With a
// `scope` (a BarScope's id), only its rows.
BarResult CommandBarRows(std::string_view query, const std::vector<BarTab>& tabs,
                         std::optional<size_t> shown, const std::vector<SpaceInfo>& spaces = {},
                         const std::string& shown_space = std::string(), const std::string& scope = std::string());

// The search engine's own suggestions, as the Mac asks for them. The address to
// fetch for `query` (without cookies), or empty: suggestions off in settings.json,
// nothing typed, an address with a scheme, an answer already in, or no ArgoCore.
std::string SearchSuggestURL(std::string_view query);
// The fetched body (nullptr when the fetch failed); returns how many suggestions
// the query has now. CommandBarRows then lists them.
int SearchSuggestionsAnswered(std::string_view query, const std::string* body);
// The bar closed: forget them.
void ResetSearchSuggestions();

// archive.json in the data folder, the Mac's archive of closed tabs. A tab closed
// with Close Tab (`reason` "manual"), Clear Today ("clear") or Delete Space
// ("spaceDeleted") goes in, `saved_id` its item in
// sidebar.json if it has one; start pages don't. RestoreLastClosedTab takes the
// newest back out (address, title), only one closed in `space` when Settings says so; RestoreArchived takes out the newest for
// `url`, when the command bar's "archived" row for it is picked. Written at once.
void ArchiveTab(const std::string& url, const std::string& title, const std::string& saved_id,
                const std::string& space, const std::string& reason);
std::optional<std::pair<std::string, std::string>> RestoreLastClosedTab(const std::string& space = {});
bool RestoreArchived(const std::string& url);
// View Archive…: the archived tabs, newest first, at most `limit` (`visited`: when
// each was archived). Clear Archive empties archive.json; how many went.
std::vector<HistoryRow> ArchivedTabs(int limit);
int ClearArchive();

// history.json in the data folder, which the command bar suggests from. A page that
// loaded (http or https only), a page's later title, an address entered in the bar.
// Visits and typed addresses are written at once; SaveHistory writes titles too.
void RecordVisit(const std::string& url, const std::string& title);
void RecordTitle(const std::string& url, const std::string& title);
void RecordTyped(const std::string& url);
void SaveHistory();
// Clear History…: the choices of time (Chrome's period number, name), and
// clearing one: history.json loses the pages last visited in it and archive.json
// the tabs closed in it, as on the Mac. Pages removed, or -1. Nothing without ArgoCore.
std::vector<std::pair<int, std::string>> ClearHistoryChoices();
int ClearHistory(int period);
// The command bar learns (commandbar.json): the row picked for what was typed comes first the next time, and a command run
// often comes before others the text names as well. DeleteFromHistory: Delete Suggestion; false when the page isn't there.
void RecordPicked(const std::string& query, const std::string& url);
void RecordCommand(const std::string& id);
void RecordShown(const std::string& tab);  // a tab switched to, by its item in sidebar.json
bool DeleteFromHistory(const std::string& url);
// View History: the pages visited, the latest first, at most `limit`. Empty without ArgoCore.
std::vector<HistoryRow> VisitedPages(int limit);

// ---- Privacy switches -------------------------------------------------------

// Settings > Privacy > "Always use secure connections" (Chrome's HTTPS-Only Mode).
// On by default, as on the Mac, also without ArgoCore.
bool HttpsOnly();

// The Mac's View > Appearance for websites (settings.json's websiteAppearance) as
// Chromium's colour mode: 0 Windows' own (Automatic, the default), 1 light, 2 dark.
int WebsiteAppearance();
// The Mac's Settings, Tabs, "Sidebar on the right" (sidebarSide).
bool SidebarOnRight();

// Settings > Privacy > "Block cookie banners". Off by default.
bool BlockCookieBanners();

// The script that hides cookie banners, to run at the start of every document in
// Argo's own isolated world; empty when the switch is off or without ArgoCore.
std::string CookieBannerScript();

// ---- Lookout ----------------------------------------------------------------

// Peek (the Mac's Settings ▸ Links): whether a click opens its link over the tab, or
// with kPeekInside leaves the Peek it was in for a tab.
enum PeekClick { kPeekShift = 1, kPeekNewTab = 2, kPeekPinned = 4, kPeekInside = 8 };
bool PeekOpens(const std::string& url, const std::string& page, int click);
struct PeekCard {
  int x, y, width, height;
};
PeekCard PeekCardIn(int width, int height);  // the card's place in an area of that size

// Sleeping tabs (the Mac's Settings ▸ Tabs ▸ Memory): which hidden pages a pass asks
// to close, and what each is asked first. Only with ArgoCore.
struct SleepPage {
  double hidden = -1;  // seconds since it left the screen, below 0 while it shows
  std::string flags;   // "loading,capturing,devTools,split,waiting", what holds it awake
  std::string url;
};
struct SleepPass {
  struct Asked {
    size_t index;        // among the pages given
    std::string reason;  // "timer" or "memoryPressure"
  };
  std::vector<Asked> asked;
  bool swept = false;  // it asked because Windows runs short of memory
};
// `since_sweep`: seconds since the last pass that swept, below 0 for none.
// `test_after`: the website check's time out of sight, below 0 for the settings'.
SleepPass TabSleepPass(const std::vector<SleepPage>& pages, int memory_load, double since_sweep, double test_after);
// The script a page's frame answers with "<mark><frame>\t<reason or empty>\t<scrolled>".
std::string TabSleepProbe(const std::string& mark, int frame);
// Why Performance.getMetrics' answer keeps the page awake ("call"), or empty.
std::string TabSleepRefusal(const std::string& metrics);
bool KeepsActive(const std::string& url);  // Keep This Site Active

// Lookout (ArgoCore's Lookout): the page under a resting pointer starts loading
// before the click, decided on this PC alone. Only with ArgoCore; without it
// nothing loads early.
struct LookoutPC {
  bool incognito = false;
  bool battery_saver = false;  // Windows' battery saver, the Mac's Low Power Mode
  bool metered = false;        // a metered connection, the Mac's Low Data Mode
  int memory_load = 0;         // percentage of memory in use
};
struct LookoutStart {
  std::string kind;  // prerender_until_script
  int limit = 0;     // speculations the page may hold now
};
// What a rest on `link` in `page` starts, as settings.json and the PC allow.
std::optional<LookoutStart> LookoutRest(const std::string& page, const std::string& link, const LookoutPC& pc);
// What a plain left press on `link` in `page` starts before the click lands:
// prerender for the same site, prefetch for another (the Mac's press).
std::optional<LookoutStart> LookoutPress(const std::string& page, const std::string& link, const LookoutPC& pc);
// The page the address bar would open, to load ahead in a hidden page for a new
// tab, and how many milliseconds to wait for the next keystroke first; `row_kind`
// and `row_url` are the bar's top row. Nothing for a search or an address not whole yet.
struct LookoutAheadPage {
  std::string url;
  int delay_ms = 0;
};
std::optional<LookoutAheadPage> LookoutAhead(const std::string& typed, const std::string& row_kind,
                                             const std::string& row_url, const LookoutPC& pc);
// A page's plan ("kind\turl" lines) with `url` added as `kind` within `limit`, or
// taken out when `kind` is empty.
std::string LookoutPlanWith(const std::string& plan, const std::string& kind, const std::string& url, int limit);
// The script that makes the page's speculation rules match `plan`.
std::string LookoutScript(const std::string& plan, const std::string& attribute);
// Whether Lookout runs on `page`: the switch is on and the site isn't turned off.
bool LookoutOn(const std::string& page);

// ---- The shield for new sites --------------------------------------------------

// The Mac's shield for sites the person doesn't know yet (ArgoCore's SiteShield):
// such a site opens without the JavaScript JIT (so without WebAssembly) and without
// USB, HID or serial devices, until three visits on separate occasions, a pin, or the
// bar's Extra Protection on This Site. The visit log is site-visits.json, kept on this
// PC and cleared with history. Only with ArgoCore; without it nothing is shielded.
bool ShieldOn();
struct ShieldDecision {
  bool shielded = false;
  std::string reason;  // why it opens: familiar, pinned, local, internal or siteOff
  std::string site;    // its registrable site, empty for none
};
// What `url` opens with; reads sidebar.json and settings.json again when they changed.
ShieldDecision ShieldFor(const std::string& url);

// ---- Blocking ---------------------------------------------------------------

// Settings > Privacy > "Block third-party ads and trackers" from Argo's lists in
// `folder` (domains.txt, filters.txt) and settings.json. LoadArgoCore loads them
// from the blocklist folder beside Argo; returns the line the log shows.
std::string LoadBlocker(const std::filesystem::path& folder);

enum class Verdict { kAllow, kDomain, kFilter };

// Whether a request for `url` of Chromium resource type `type`, made for the
// top-level page `page`, may go. Safe from any thread once loaded. Without
// ArgoCore, everything goes.
Verdict BlockVerdict(const std::string& url, const std::string& page, const char* type);

// For the log: the blocker's state, set by LoadBlocker and ReloadBlockerWithLists.
std::string BlockerStatus();

// ---- Downloaded lists -------------------------------------------------------
// Settings > Privacy's lists (EasyList, EasyPrivacy and uBlock's filters unless
// settings.json says otherwise), fetched by the shell and kept in the data
// folder's Blocklists folder in the Mac's format. Reading them takes seconds, so
// LoadArgoCore loads Argo's own lists and the shell calls these off the UI thread.

// The data folder (sidebar.json, settings.json and the rest), for Reveal Browser Data.
std::filesystem::path DataFolder();

// The data folder's Blocklists folder.
std::filesystem::path BlockListFolder();

// The addresses to fetch now: lists without a copy, and old copies (a day at
// launch, a week while Argo runs), or every list switched on. Empty without ArgoCore.
enum class ListsDue { kRunning = 0, kLaunch = 1, kAll = 2 };
std::vector<std::string> BlockListsDue(ListsDue when);

// Keeps a fetched list's text; returns a line for the log.
std::string StoreBlockList(const std::string& address, const std::string& text);

// Loads the blocker again, with every kept list switched on, and swaps it in
// whole; returns the line the log shows.
std::string ReloadBlockerWithLists();

// What the downloaded lists do to the page at `url` itself, as the Mac's page
// filter does: a script for the engine to run in Argo's own isolated world at
// the start of each document, which hides the lists' ads for the page's host
// with a stylesheet and runs their scriptlets, in the top frame of a document on
// that host only. Empty when nothing applies, and without ArgoCore.
std::string PageFilterScript(const std::string& url);

// Adds what the blocker stopped, by the Mac engine's type bits, to blocking-savings.json, and gives Settings' line of
// what that kept from loading: "" until something was stopped, and without ArgoCore. Numbers only, on this PC only.
std::string KeepBlockedSavings(const std::map<int, int>& stopped);

// What the last SaveTodayTabs did, step by step, for the log.
std::string ArgoCoreLastSave();

// The library's file name on this system: ArgoCoreC.dll or libArgoCoreC.so.
const char* ArgoCoreLibraryName();

// Downloads, kept in downloads.json as the Mac keeps them (DownloadList.Entry,
// newest last, at most 200). Nothing is kept without ArgoCore.
// A finished download at `path`, from the profile in Chromium's folder `profile`
// ("Default" when empty).
bool AddDownload(const std::string& path, const std::string& profile);
// Tidy Downloads moved a kept download's file (renamed it, or took its old name back): its entry follows. False
// when no entry was at `from` or without ArgoCore.
bool MoveDownload(const std::string& from, const std::string& to);
// Hide from Library: the entry leaves the list, the file stays.
bool HideDownload(const std::string& id);
// A finished download the tray lists.
struct FinishedDownload {
  std::string id;
  std::string path;
  std::string subtitle;  // how long ago it finished ("2 minutes ago")
};
// The newest `limit` finished downloads whose files are still there, oldest
// first, as the Mac's downloads tray lists them.
std::vector<FinishedDownload> DownloadTray(int limit);
// The line under a download Chromium still reports on (DownloadRow.subtitle):
// "1.2 MB of 3 MB — 400 KB/s", "Paused", "Failed to Download", "Cancelled".
// `bytes_per_second` 0 while unmeasured.
std::string DownloadSubtitle(DownloadState state, long long received, long long total, double bytes_per_second);

// Settings ▸ Tabs ▸ "Share Favorites across Spaces with the same profile"
// (settings.json's sharedFavorites, off by default): on, every space shows its
// profile's one list of favorites, as on the Mac. False without ArgoCore.
bool SharedFavoritesOn();
// Turns it on or off and shapes sidebar.json for it: the spaces' favorites join
// their profile's list, or each space gets its own again.
bool SetSharedFavorites(bool on);
// sidebar.json shaped as settings.json says, as the Mac does when it loads the
// file (one another Argo or a hand edit wrote). Adding a space and changing a
// space's profile do this themselves.
bool ShapeFavorites();

// Picture in Picture (the Mac's View menu, the bar here): the expression the shown
// page runs as the user's gesture, which answers "ok", "none" or the page's
// refusal, and the log's line for that answer (nullptr: none came; empty: the
// video went out).
std::string PictureInPictureScript();
// What the page at `url` runs as its tab is left, with the same answers; empty where automatic Picture in Picture is off.
std::string AutoPictureInPictureScript(const std::string& url);
std::string PictureInPictureNote(const std::string* answer);
// Pause All Media (the bar's): what every loaded page runs, which answers
// [paused, resisted], and the Mac's toast for the answers, "paused\tresisted" a
// line a page ("Paused 2 Tabs", "Nothing Is Playing").
std::string PauseMediaScript();
std::string PauseMediaToast(const std::string& answers);

// Save Page As (the Mac's ⇧⌘S, Ctrl+Shift+S here): the file name the dialog
// suggests for a page titled `title`, and whether `path` saves the whole page as
// MHTML (else its HTML only, for a .html or .htm name).
std::string SavePageName(const std::string& title);
bool SavePageSingleFile(const std::string& path);

// New Incognito Window (the Mac's ⇧⌘N, Ctrl+Shift+N here): whether such a window
// runs the bar's command `command` (not what edits or switches spaces, keeps a tab
// in the sidebar or brings a closed tab back), and its name and colours ("#RRGGBB").
bool IncognitoAllows(const std::string& command);
// The look is dark, as the Mac's incognito window: light text over a near-black sidebar.
struct IncognitoLook {
  std::string title;
  std::string sidebar;
  std::string shown;
  std::string ink;
  std::string secondary;
  std::string divider;
};
IncognitoLook IncognitoWindowLook();
// New Stronghold Window: its name and Midnight look, in the incognito look's fields.
IncognitoLook StrongholdWindowLook();
// Whether Stronghold shields `url`: every http(s) site (also without ArgoCore).
bool StrongholdShields(const std::string& url);

// Open Library… and View Media… (the Mac's Library): its pages, in order (downloads, media, archive, spaces), each
// with its title, the nouns its count takes ("file", "files") and its search field's words.
struct LibraryPageInfo {
  std::string id;
  std::string title;
  std::string one;
  std::string many;
  std::string prompt;
};
std::vector<LibraryPageInfo> LibraryPages();
// The folders Media lists, by id (documents, desktop, screenshots, downloads), as settings.json picks them.
std::vector<std::string> LibraryFolders();
// A file in those folders, and when it last changed (seconds since 1970).
struct MediaFile {
  std::string path;
  long long date = 0;
  bool video = false;
};
// The pictures and videos Media shows of `files`: newest first, each once, without the ones hidden, at most `limit`.
std::vector<MediaFile> LibraryMedia(const std::vector<MediaFile>& files, int limit);
// Hide from Library: the file leaves Media (settings.json's mediaHidden); it stays on the PC.
bool HideMedia(const std::string& path);

// Developer Mode for this Site: the line under a tab's title on `url` ("localhost:3000"), empty for a site not in it
// or without ArgoCore. The bar's switch is ChangeSetting("developerSite", page).
std::string DeveloperSubtitle(const std::string& url);

// Ask About This Page and Summarize This Page (the Mac's page assistant), answered with the page's own passages:
// AskScript reads the page (run it with Runtime.evaluate, by value); AskCanOffer says whether `url` can be asked about
// (a web page outside incognito); Ask gives the answer as JSON for Runtime.evaluate's whole answer, the page's address
// now and the question (nullopt: a summary): {"state": "ok"|"off"|"notAPage"|"unreadable", "summary", "title",
// "heading", "passages", "empty", "text"}. Off until settings.json's askOnPage. Empty or false without ArgoCore.
std::string AskScript();
bool AskCanOffer(const std::string& url, bool incognito);
std::string Ask(const std::string& evaluation, const std::string& url, const std::optional<std::string>& question,
                bool incognito);

// Ask with Windows' on-device model (argo-model.exe --ask): AskModelRequest gives the request to write to its input,
// with the Mac's instructions and prompt, as JSON {"state": "ok", "form", "instructions", "prompt", "schema", ...}, or
// Ask's off/notAPage/unreadable states, or "tooLong". `form` asks again in another form ("plain" after a refusal) and
// `input_limit` is the model's prompt budget. AskModelAnswer turns the model's text into what the Ask page shows:
// {"state": "ok", "model": true, "answer", "keyAnswer", "quotes": [{"text", "find"}], "heading", "fraction"}, or
// {"state": "invalid"}. Empty without ArgoCore.
std::string AskModelRequest(const std::string& evaluation, const std::string& url,
                            const std::optional<std::string>& question, bool incognito,
                            const std::optional<std::string>& form, int input_limit);
std::string AskModelAnswer(const std::string& request, const std::string& output);

// Tidy Tab Titles with Windows' on-device model: TidyTitleRequest is argo-model.exe's request for a tab just pinned
// with `title` on `url` ({"state": "ok", "instructions", "prompt", "schema", "shown"}, or {"state": "off"} until
// settings.json's tidyTabTitles); `compact` is the shorter second try after it didn't fit. TidyTitleName is the name
// for the model's output that fits `room` characters, empty for none. Empty without ArgoCore.
std::string TidyTitleRequest(const std::string& title, const std::string& url, const std::string& language,
                             bool compact);
std::string TidyTitleName(const std::string& output, const std::string& shown, int room);

// Tidy Downloads with Windows' on-device model: TidyDownloadRequest is argo-model.exe's request for a download that
// finished as `file`, from a tab with `title` on `url` (empty when unknown), downloaded from `download_url`
// ({"state": "ok", "instructions", "prompt", "schema"}, or {"state": "off"} until settings.json's tidyDownloads).
// TidyDownloadName is the file's new name for the model's output, with `original`'s extension, empty for none.
std::string TidyDownloadRequest(const std::string& file, const std::string& title, const std::string& url,
                                const std::string& download_url, const std::string& language);
std::string TidyDownloadName(const std::string& output, const std::string& original);

// Tidy Tabs with Windows' on-device model. TidyTabsOffers: whether Today's divider offers Tidy, for `today` tabs in
// all, the keys of the `loose` ones (in no group or split) and the loose keys the last run saw (nullopt before any).
// TidyTabsRequest: argo-model.exe's request for `tabs` ("key\ttitle\turl" lines, Today's order) and Today's
// `groups` ("key\tname" lines): {"state": "ok", "instructions", "prompt", "schema", "keys", "groups"}, "off" or
// "empty". TidyTabsPlan: the groups the model's output makes, {"newGroups": [{"name", "tabs": [keys]}], "joins":
// [{"group": key, "tabs": [keys]}], "proposed"}, or {"state": "invalid"}. False or empty without ArgoCore.
bool TidyTabsOffers(int today, const std::vector<std::string>& loose,
                    const std::optional<std::vector<std::string>>& tidied);
std::string TidyTabsRequest(const std::vector<std::string>& tabs, const std::vector<std::string>& groups,
                            const std::optional<std::vector<std::string>>& tidied);
std::string TidyTabsPlan(const std::string& request, const std::string& output);

// Instant Links (Shift+Enter on a search in the bar) with Windows' on-device model. InstantLinksRequest:
// argo-model.exe's request for what was typed, {"state": "ok", ...}, "off" or "empty". InstantLinksPlan: what to
// open for the model's output ("" for none: the phrase as typed), {"state": "ok", "title", "format" (tab, folder or
// split), "searches": [{"query", "count"}], "fellBack"}. InstantLinksPage: Google's results page for a search;
// InstantLinksScript: what a hidden page runs there; InstantLinksResults: its answer as {"links": [...], "blocked"}.
// Empty without ArgoCore.
std::string InstantLinksRequest(const std::string& phrase);
std::string InstantLinksPlan(const std::string& output, const std::string& phrase);
std::string InstantLinksPage(const std::string& query);
std::string InstantLinksScript(int limit);
std::string InstantLinksResults(const std::string& json, int limit);

// 5-Second Previews (Arc Max's hover cards) with Windows' on-device model. LinkPreviewMayOpen: whether a rest on a
// link on `page` may open a card (the setting on, and Shift held or a site Arc previews on). LinkPreviewHoverScript:
// the page script for a rest at x, y (fractions of the view), answering {x, y, width, height, arc, href} or null.
// LinkPreviewKind: "summary", "link" (the small card) or "". LinkPreviewTarget: the address a fetch hop may ask for,
// "" when it may not (this PC, the local network). LinkPreviewRequest: argo-model.exe's request for the fetched
// page; LinkPreviewFake: the check's stand-in answer; LinkPreviewCard: the card for an answer, {"state": "ok" |
// "none", ...}; LinkPreviewPage: the card as HTML for "loading", "link", "none" or "ok". Empty without ArgoCore.
bool LinkPreviewMayOpen(const std::string& page, bool shift);
std::string LinkPreviewHoverScript(double x, double y, const std::string& page);
std::string LinkPreviewKind(const std::string& link, const std::string& page, bool shift, bool arc);
std::string LinkPreviewTarget(const std::string& raw, const std::string& base, bool https_only);
std::string LinkPreviewRequest(const std::string& url, const std::string& html, const std::string& page,
                               const std::string& language, bool compact);
std::string LinkPreviewFake(const std::string& html);
std::string LinkPreviewCard(const std::string& link, const std::string& title, const std::string& output);
std::string LinkPreviewPage(const std::string& page_state, const std::string& link, const std::string& card);

// The pop-up blocker (the Mac's Chromium one, ArgoCore BlockedPopups). PopupBlocked: whether a page's request for a
// new tab or window (CEF's WindowOpenDisposition) is held back: no click backs it and the site isn't always allowed.
// The shell keeps each page's list, oldest first. PopupsMenu: the button's help, the menu's heading, a row per
// address still waiting, Open All (two or more) and Always Allow (a web page); no rows when none waits. OpenPopups:
// the addresses to open as tabs for pop-up `id` (nullopt: all), in the page's order, taken off `list`. PopupOpened:
// the page opened `url` itself with a click, so its pop-ups leave `list`; true when one did.
struct BlockedPopup {
  int id = 0;
  std::string url;
};
struct PopupMenu {
  std::string button;
  std::string heading;
  std::vector<std::pair<int, std::string>> rows;  // a pop-up's id and its title
  std::string open_all;                           // empty for one
  std::string allow;                              // empty for a page without a site
};
bool PopupBlocked(bool user_gesture, int disposition, bool allowed);
PopupMenu PopupsMenu(const std::vector<BlockedPopup>& list, const std::string& page);
std::vector<std::string> OpenPopups(std::vector<BlockedPopup>& list, std::optional<int> id);
bool PopupOpened(std::vector<BlockedPopup>& list, const std::string& url);
// Always Allow: whether `page`'s site opens its pop-ups (settings.json's popupsAllowedSites, which
// ChangeSetting("popupsSite", page) toggles). Argo sets the engine's own pop-up setting to allow everywhere, so every
// pop-up reaches OnBeforePopup to be decided here.
bool PopupsAllowed(const std::string& page);

// Boosts (the Mac's per-site restyles, in boosts.json): what a page on `url` gets, its boosts' stylesheet (for Argo's
// own world) and script (for the page's); nullopt for none, with Boosts off, or without ArgoCore.
struct BoostPage {
  std::string css;
  std::string js;
};
std::optional<BoostPage> BoostsForPage(const std::string& url);
// New Boost: the id of the site's boost, made (and saved) when it has none; empty for a page that isn't a website.
std::string BoostForSite(const std::string& url);
// The editor page's state of boost `id`, a JSON object; empty for none.
std::string BoostEditorState(const std::string& id);
// The editor's change to boost `id` ("hue", "180"; "delete", "1"; ...), saved; false for none.
bool ChangeBoost(const std::string& id, const std::string& key, const std::string& value);
// Zap (the Mac's BoostZap): what runs in the page, in a world of Argo's own. kRun, again and again while it's on, answers
// with what was hidden since the last time (for ChangeBoost's "zapped"); kDim and kUndim follow the pointer on something
// hidden, in the editor; kState is what it shows, for the checks.
enum class ZapStep { kRun = 0, kStop = 1, kDim = 2, kUndim = 3, kState = 4 };
std::string BoostZapScript(ZapStep step);
// View Boosts…: every boost, by host.
struct BoostRow {
  std::string id;
  std::string name;
  std::string host;
  bool enabled = true;
};
std::vector<BoostRow> BoostList();

// Site Controls (the Mac's site control center, ⌘E; Ctrl+E here): for the page at `address`, its title, whether it
// came over HTTPS, the four actions (bar command ids), the site's boosts, the per-site switches and the More menu.
// Without ArgoCore only the actions and menu items that need no settings.
struct SiteSwitch {
  std::string key;  // a ChangeSetting key that takes the page as its value
  std::string title;
  std::string subtitle;
  bool on = false;
};
struct SiteControlsView {
  std::string title;
  bool secure = false;
  std::vector<std::pair<std::string, std::string>> actions;  // id, label
  std::vector<BoostRow> boosts;
  std::vector<SiteSwitch> rows;
  std::vector<std::pair<std::string, std::string>> more;     // id, label
};
SiteControlsView SiteControlsFor(const std::string& address);
// The Ad Blocking row: the page's host into or out of settings.json's pausedFilterHosts, and the blocker in use takes
// it at once. False without ArgoCore or for a page that isn't http(s).
bool ToggleFiltersOnSite(const std::string& page);
// Whether the blocker works on the page's host (the row's state); false without ArgoCore.
bool FiltersOnSite(const std::string& page);

// Join Meeting (the Mac's, from a Google Calendar pinned tab or favorite): the calendars to read, the shown space's
// first; the script a hidden page of each runs; and what its answer gives (state join with the call, none,
// signedOut or failed). Nothing without ArgoCore.
struct MeetingCalendar {
  std::string space;
  std::string embed;  // the calendar's embed page, read in the space's profile
};
std::vector<MeetingCalendar> MeetingCalendars(const std::string& shown_space);
std::string MeetingScript();
struct MeetingAnswer {
  std::string state = "failed";
  std::string url;
  std::string title;
};
MeetingAnswer MeetingFrom(const std::string& answer);

// Argo Speak (the Mac's on-device dictation): hold the right Ctrl key in a text field, talk and let go, or
// Ctrl+Shift+Space twice; argo-speak.exe hears it on this PC. SpeakKey: the key machine's next state ("idle",
// "waiting", "holding", "toggled") and action ("wait", "start", "finish", "cancel" or "") after an input
// ("holdKeyDown", "holdKeyUp", "otherKeyDown", "toggleKey", "escape", "waitEnded"). SpeakAllows: pages it types
// into. SpeakScript: the Mac's script of a kind ("capture", "recapture", "verify", "insert", "restore", "forget") for
// Argo's isolated world, with the token and words as data. SpeakTargetFrom: a capture's token and the capsule's
// place in the page. SpeakTidy: the words to type. SpeakPiece: the words for one of Argo's own fields after the
// character before its caret. SpeakOutcomeOf: argo-speak.exe's last line as the words heard or the message why not.
// SpeakSettingsRows: Settings ▸ Speak for the model's state. SpeakPage: the capsule's page, whose console lines
// start with `mark`; SpeakShow: the call that shows a state on it. Nothing without ArgoCore.
struct SpeakStep {
  std::string state;
  std::string action;
};
SpeakStep SpeakKey(const std::string& state, const std::string& input);
int SpeakHoldDelayMs();
bool SpeakAllows(const std::string& url);
std::string SpeakScript(const std::string& kind, const std::string& token, const std::string& text);
struct SpeakTarget {
  std::string token;
  double x = 0, y = 0, width = 0, height = 0;  // the capsule, in the page's points
};
std::optional<SpeakTarget> SpeakTargetFrom(const std::string& answer, double zoom, double width, double height);
std::string SpeakTidy(const std::string& heard, bool is_private);
std::string SpeakPiece(const std::string& words, const std::string& before);
struct SpeakOutcome {
  bool ok = false;
  std::string text;  // the words heard, or the message
};
SpeakOutcome SpeakOutcomeOf(const std::string& line);
std::string SpeakMessage(const std::string& error);
std::vector<SettingRow> SpeakSettingsRows(const std::string& model, double progress, const std::string& error);
std::string SpeakPage(const std::string& mark);
std::string SpeakShow(const std::string& readout, const std::string& words, bool can_cancel, bool can_restore);

// Open Task Manager: an engine task (CefTaskInfo), and the page's row for it.
struct EngineTask {
  long long id = 0;
  int type = 0;  // cef_task_type_t
  std::string title;
  double cpu = 0;
  int processors = 1;
  long long memory = -1;  // bytes, -1 for not known
  bool killable = false;
};
struct TaskRow {
  long long id = 0;
  std::string kind;
  std::string title;
  std::string memory;
  std::string cpu;
  bool killable = false;
};
// The page's line under its heading ("6 processes, 412.0 MB") and its rows: the browser first, then by memory.
std::pair<std::string, std::vector<TaskRow>> TaskManagerRows(const std::vector<EngineTask>& tasks);


// Argo Proof, the Mac's bundled writing checker (ArgoCoreC Proof.swift): where it works (a website outside incognito
// and Stronghold windows), Settings ▸ Argo Proof, the sites it checks by itself (settings.json proofSites), the script
// for Argo's world in a page (resources/proof: bridge.js, then the Mac's editor.js and rewrite.js), what a page's
// message asks, the page's answer and the words learned (proof-words.json). Nothing without ArgoCore.
bool ProofAllows(const std::string& url, bool is_private);
bool ProofOn();
bool ProofAutomatic(const std::string& page);
// The bar's Check Writing on This Site: the page's site in or out of proofSites; false when nothing was saved.
bool ToggleProofSite(const std::string& page);
std::string ProofPageScript(const std::filesystem::path& folder);
struct ProofRequest {
  std::string kind;  // "lint", "learn" or "instructionEnded"; empty for a message Proof doesn't take
  int id = 0;
  std::string detail;  // lint: the engine page's expression; learn: the word
};
ProofRequest ProofRequestFrom(const std::string& raw);
// Learn word: the word kept in proof-words.json; false when it wasn't.
bool ProofLearn(const std::string& word);
struct ProofReply {
  std::string summary;  // for the check log: the count and first change, never the paragraph
  std::string script;   // for Argo's world in the page; empty for a message Proof doesn't take
};
// `answer`: the engine's JSON for a lint (null: it failed). `state` 1: a newer paragraph took its place, 2: a learn
// saved, 3: a learn not saved.
ProofReply ProofReplyFor(const std::string& raw, const std::string* answer, int state);
std::string ProofCommandScript(const std::string& command);
// The notice for a command's answer (null: the page's world was gone), or empty for none.
std::string ProofNotice(const std::string& command, const std::string* answer);
// The menu of a right click on a page (ArgoCoreC PageMenu.swift): what the click was on, and the items by id, one with
// no id between groups, ">" and "<" around a submenu's. Empty without ArgoCore. `media`: 1 a picture, 2 a video, 3 sound.
struct PageMenuPlace {
  std::string page, link, source, selection;
  int media = 0;
  bool field = false;
  bool can_go_back = false;
  bool can_go_forward = false;
  bool is_private = false;
  bool shown_tab = false;  // the tab on screen, which the window's commands act on
  bool pins = false;       // it can be pinned
  bool pinned = false;
  bool favorite = false;
};
struct PageMenuRow {
  std::string id;
  std::string title;
  bool enabled = true;
};
std::vector<PageMenuRow> PageMenuRows(const PageMenuPlace& place);
// Where a link clicked with a key held or the middle button opens, by the engine's disposition: "page" (as any click),
// "behind", "front", "little", "save" or "nothing".
std::string LinkClick(int disposition, bool user_gesture, bool is_private);
// Before it: "split" or "little" for a link clicked with Ctrl and Alt, or with the middle button in a split of `panes`
// (`middle_age`: seconds since that button was let go, -1 for never); else empty.
std::string LinkPlace(const std::string& url, int disposition, bool ctrl_alt, int panes, double middle_age);
// Whether a Little Window unused for `idle` seconds closes (Settings > Little Window).
bool LittleWindowExpired(double idle);
// "Switch to links opened in new tabs": the menu's Open Link in New Tab shows the tab.
bool LinksOpenInFront();
// The file name a site's icon is kept under, empty for an address without a site.
std::string SiteIconFile(const std::string& url);
// Change Icon…'s Save: a fresh key and the emoji to draw for what was typed, or a key and no emoji for a picture
// (`picture`, when nothing was typed). No key for neither: the site's icon.
struct TabIconPick {
  std::string key;
  std::string emoji;
};
TabIconPick PickTabIcon(const std::string& typed, bool picture);
// The file name a tab's own icon is kept under, empty for a key that isn't one.
std::string TabIconFile(const std::string& key);
// The shown space's search engine's address for `words`.
std::string SearchFor(const std::string& words);

// What a page asks its browser for (ArgoCoreC PageAsks.swift): a permission by the engine's bits, the camera,
// microphone or screen, its server's sign-in, a link to another app. A question without a title isn't asked.
struct PageQuestion {
  std::string title;
  std::string detail;
  std::string yes;
  std::string no;
};
// Asked before Argo quits; nothing to quit at once.
std::optional<PageQuestion> QuitQuestion(bool downloads_running);
PageQuestion AskPermission(const std::string& origin, unsigned bits);
PageQuestion AskMedia(const std::string& origin, unsigned bits);
// `navigated`: the page last being opened in the tab; only its own server (or a proxy) may ask.
PageQuestion AskSignIn(const std::string& host, int port, bool is_proxy, const std::string& navigated,
                       const std::string& origin);
// "page" (the engine loads it), "ask", "open" (mail) or "refuse".
std::string AppLinkKind(const std::string& url);
PageQuestion AskOpenApp(const std::string& app, const std::string& page);
// The address as Windows gets it, empty for one it doesn't.
std::string AppLinkHanded(const std::string& url);
std::string FullScreenNotice(const std::string& page);
// A page whose process ended, by the engine's cef_termination_status_t, or that doesn't answer (kPageHung).
constexpr int kPageHung = -1;
PageQuestion AskPageTrouble(const std::string& url, int kind);
// Back's or Forward's menu from a Page.getNavigationHistory reply, nearest first. `earlier`: what Back led to before the
// tab slept, oldest first; those rows have ids from -1 down, -1 the newest.
struct PageBehind {
  int id = 0;
  std::string url;
  std::string title;
};
std::vector<PageBehind> PagesBehind(const std::string& history, bool forward, const std::vector<std::string>& earlier);

// Proof's writing desk (ArgoCoreC ProofDesk.swift): its page from resources/proof's files, empty when one is missing,
// and its message as the page's lint it stands for (for ProofRequestFrom and ProofReplyFor), empty for any other.
std::string ProofDeskPage(const std::filesystem::path& folder);
std::string ProofDeskMessage(const std::string& raw);
// Type or speak an instruction: its window's page, which reports as console lines starting with `mark`; the token in
// the editor's answer to "instruct" (empty: no selection held); the script that hands the editor one of the three
// styles for it (empty for another style); and the script that shows a speech state in the window.
std::string ProofInstructionPage(const std::filesystem::path& folder, const std::string& mark);
std::string ProofInstructionToken(const std::string& answer);
std::string ProofInstructionScript(const std::string& token, const std::string& style);
std::string ProofInstructionSpeech(const std::string& state, const std::string& detail);

// Agents in Argo (ArgoCoreC Agents): the server agents on this PC talk to, in the Mac's protocol. It runs on threads of
// its own and tells the shell what to do through `call`, on any of them (src/shell/agents.cc has the list); a request
// with an id is answered with AnswerAgents. `command` is the bridge an agent starts, `pipe` the pipe it is given.
// These may be called from any thread. False without ArgoCore, where the others do nothing.
#if defined(_WIN32)
using AgentsCall = void(__cdecl*)(const char* op, long long id, const char* json);
#else
using AgentsCall = void (*)(const char* op, long long id, const char* json);
#endif
bool StartAgents(const std::string& command, const std::string& pipe, AgentsCall call);
void AgentConnected(long long client, const std::string& signer, const std::string& via);
void AgentSaid(long long client, const std::string& line);  // an empty line: it has nothing more to say
void AgentLeft(long long client);
void AnswerAgents(long long id, bool ok, const std::string& json);
void AgentsPageEvent(long long page, const std::string& method, const std::string& params);
void ChangeAgents(const std::string& key, const std::string& value);

}  // namespace argo::core
