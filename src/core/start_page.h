// The page a new tab opens on: a greeting over Argo's start glow. It is built
// into the app as a data: address, so a new tab asks nothing of the network.
#pragma once

#include <string>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace argo::core {

// A greeting for the hour (0-23). `seed` picks among the hour's greetings so it
// changes each time.
std::string Greeting(int hour, unsigned seed);

// The start page for a greeting, as an address a tab can load.
std::string StartPageUrl(std::string_view greeting);

// True for an address StartPageUrl made. The address bar shows it as empty.
bool IsStartPage(std::string_view url);

// A page View History lists: its address, title and last visit (seconds since 1970).
struct HistoryRow {
  std::string url;
  std::string title;
  long long visited = 0;
};

// View History's page for `rows` (the latest first), built into the app as a
// data: address like the start page: grouped by day in the PC's own time, with a
// field that narrows it while typing. A page opens where it's clicked.
std::string HistoryPageUrl(const std::vector<HistoryRow>& rows);

// True for an address HistoryPageUrl made.
bool IsHistoryPage(std::string_view url);

// View Archive…'s page for `rows`, the tabs archive.json keeps (`visited`: when
// each was archived, the latest first), built like the history page.
std::string ArchivePageUrl(const std::vector<HistoryRow>& rows);

// True for an address ArchivePageUrl made.
bool IsArchivePage(std::string_view url);

// A row of the settings page, as ArgoCore's SettingsPage gives it.
struct SettingRow {
  std::string section;  // "Search", "Content blocking", ...
  std::string key;      // settings.json's key, or the button's action
  std::string kind;     // toggle, choice or button
  std::string value;    // "1"/"0", the chosen option, or empty
  std::string label;
  std::string detail;
  std::vector<std::pair<std::string, std::string>> options;  // value and label; a button's title
};

// Settings… (Ctrl+,): Argo's own page of `rows`, built into the app like the
// history page. A change goes back to Argo as the page's own fragment,
// "#argo:<token>:<n>:<key>=<value>", which only this page knows `token` for.
// Without rows (no ArgoCore) it says settings can't be changed in this build.
std::string SettingsPageUrl(const std::vector<SettingRow>& rows, std::string_view token);

// True for an address SettingsPageUrl made, with or without a fragment.
bool IsSettingsPage(std::string_view url);

// The change a settings page's address carries for `token` ({key, value}), or
// nullopt for none, another page or another token.
std::optional<std::pair<std::string, std::string>> SettingsPageChange(std::string_view url, std::string_view token);

// One of the Library's lists: its page (downloads, media, archive, spaces), its words, and its items.
struct LibraryItem {
  std::string title;
  std::string detail;  // a download's line, an archived tab's site
  std::string url;     // an archived tab's page, which a click opens (and takes out of the archive)
  std::string thumb;   // a picture's small copy as a data: address, or empty
  long long date = 0;  // seconds since 1970
  bool video = false;
};
struct LibraryList {
  std::string id;
  std::string title;
  std::string one;     // "file": the count's noun for one
  std::string many;    // "files"
  std::string prompt;  // "Search media"
  std::vector<LibraryItem> items;
};

// Open Library… and View Media…: Argo's own page of `lists`, built like the settings page, showing `start` first. What
// is pressed goes back to Argo as the page's own fragment, "#argo:<token>:<n>:<list><verb>=<index>" (verbs: open,
// reveal, hide, and for media preview and copy), which only this page knows `token` for.
std::string LibraryPageUrl(const std::vector<LibraryList>& lists, std::string_view start, std::string_view token);

// True for an address LibraryPageUrl made, with or without a fragment.
bool IsLibraryPage(std::string_view url);

// What Argo gives a library page's media preview for the item at `item`: its bigger copy (a data: URL, or "" for none)
// and the name of the app Open hands it to ("" for none). A script to run in the page.
std::string LibraryPreviewUpdate(int item, std::string_view picture, std::string_view app);

// New Boost's editor: Argo's own page of a boost's state (WindowsBoosts.editorState's JSON). Each change goes back at
// once as the page's own fragment, "#argo:<token>:<n>:<key>=<value>": a whole number, a case or font name, or text
// (name, css, js) as hex.
std::string BoostEditorPageUrl(std::string_view state, std::string_view token);
// Edit Theme Color…'s page, from SpaceThemeState; its changes come back through BoostEditorChange too.
std::string ThemeEditorPageUrl(std::string_view state, std::string_view token);
bool IsThemeEditorPage(std::string_view url);
// The text a page sent as hex; none when it isn't.
std::optional<std::string> FromHex(std::string_view hex);
// A live folder's page from LiveFolderState, and the one that adds one from LiveServices; changes as above.
std::string LiveFolderPageUrl(std::string_view state, std::string_view token);
std::string NewLiveFolderPageUrl(std::string_view services, std::string_view token);
bool IsLiveFolderPage(std::string_view url);
// Agents in Argo's page; `state` is what the agents' server last sent for it, and argoAgents(state) draws it again. Its
// changes come back through BoostEditorChange, their values as hex.
std::string AgentsPageUrl(std::string_view state, std::string_view token);
bool IsAgentsPage(std::string_view url);
// The text a page sent as hex; empty when it isn't.
std::string TextFromHex(std::string_view hex);
// Air Traffic Control's page, from LinkRoutesState; its changes come back through BoostEditorChange as well.
std::string LinkRoutesPageUrl(std::string_view state, std::string_view token);
bool IsLinkRoutesPage(std::string_view url);
// Settings > Shortcuts' page, from ShortcutsState; argoShortcuts(state) draws it again after a change.
// Settings > Block lists (core::BlockListsState's object); its changes are "on", "off", "add", "remove", "filters",
// "useFilters" and "update", each value as hex.
std::string BlockListsPageUrl(std::string_view state, std::string_view token);
bool IsBlockListsPage(std::string_view url);
// The first launch's welcome (core::WelcomeState's object), a step at a time. Its changes, each value as hex: "default",
// "import" (a browser's place), "sites" (places, by commas), "color" (group x index), "done", or a setting's key.
// argoWelcome({note}) says how an import went.
std::string WelcomePageUrl(std::string_view state, std::string_view token);
bool IsWelcomePage(std::string_view url);

// A folder's preview (core::FolderPreviewState): its tabs under a field to search them. `argoFolder(state)` draws it again. Its
// changes: "pick" a tab, "menu" "<tab>x<x>x<y>" for a right click, "held" once the person typed or used the arrows, "close".
std::string FolderPreviewPageUrl(std::string_view state, std::string_view token);
bool IsFolderPreviewPage(std::string_view url);
// Argo's menu (core::AppMenu's rows): {"dark", "zoom", "fullScreen", "rows": [{"id", "title", "enabled", "keys", "glyph",
// "icon"}]}. Its changes: "run" a row by its place, "zoom" "in", "out", "reset" or "full", "close", and "keys", whether it
// has them. `argoZoom("125%")` says a new size.
std::string AppMenuPageUrl(std::string_view state, std::string_view token);
bool IsAppMenuPage(std::string_view url);
std::string ShortcutsPageUrl(std::string_view state, std::string_view token);
bool IsShortcutsPage(std::string_view url);
bool IsBoostEditorPage(std::string_view url);
// The editor's change for `token`: {"hue", "180"}, or nullopt.
std::optional<std::pair<std::string, std::string>> BoostEditorChange(std::string_view url, std::string_view token);

// Ask About This Page's own page (the Mac's page assistant card): a question field, Find passages and Summarize, and
// the answer Argo gives as passages from the page. `summary` asks for the summary as soon as it opens. The page's
// requests come back as its fragment: ask=<question as hex>, summary=1, find=<passage's start as hex>. `model`: Windows'
// on-device model answers (Ask, and the model's answer with its quotes from the page), otherwise passages.
std::string AskPageUrl(std::string_view token, bool summary, bool model = false);
bool IsAskPage(std::string_view url);
// The page's request for `token`: {"ask", "<question>"}, {"summary", "1"} or {"find", "<text>"}, text decoded, or
// nullopt.
std::optional<std::pair<std::string, std::string>> AskPageRequest(std::string_view url, std::string_view token);
// The script that shows `answer` (core::Ask's JSON) on the Ask page.
std::string AskPageUpdate(std::string_view answer);

// A boost's stylesheet (WindowsBoosts' css) for Argo's own world of a page: the document adopts it, and a later one
// takes its place; an empty one clears what an earlier one put there.
std::string BoostSheetScript(std::string_view css);

// What a library page's address asks for `token`: {"mediaopen", 3}, or nullopt for none, another page or token.
std::optional<std::pair<std::string, int>> LibraryPageAction(std::string_view url, std::string_view token);

// Open Task Manager: Argo's own page, whose rows the window gives it as they change, by running
// argoTasks(summary, rows) in it (rows: [id, kind, title, memory, cpu, killable]). End Process goes back as the page's
// fragment, "#argo:<token>:<n>:end=<task id>".
std::string TaskManagerPageUrl(std::string_view token);
bool IsTaskManagerPage(std::string_view url);
// The script that gives the page its rows: each [id, kind, title, memory, cpu, killable ("1"/"0")].
std::string TaskManagerUpdate(std::string_view summary, const std::vector<std::vector<std::string>>& rows);
// The task End Process was pressed on for `token`, or nullopt.
std::optional<long long> TaskManagerEnd(std::string_view url, std::string_view token);

// Argo Proof's writing desk (ProofDeskPage's HTML) as an address of its own.
std::string ProofDeskPageUrl(std::string_view html);
bool IsProofDeskPage(std::string_view url);

// The start page, the history page, the archive page, the settings page, the library, the task manager or Proof's desk: Argo's own, not a page to save, archive,
// show in the address bar or copy.
bool IsBuiltInPage(std::string_view url);

}  // namespace argo::core
