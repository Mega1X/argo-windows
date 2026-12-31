/* ArgoCore's decisions, for the Windows shell and any other C or C++ caller.
 *
 * Every string is UTF-8 and ends in a NUL. A function that returns char* gives a new string that the caller hands
 * back to argo_core_free; it never returns NULL. Nothing here keeps state between calls, and every function can be
 * called from any thread.
 *
 * Load the library at run time (LoadLibrary / dlopen) and look the functions up by name: the shell then still runs,
 * on its own C++ rules, where the library is missing. ARGO_CORE_ABI is the version of this list of functions. */
#ifndef ARGO_CORE_H
#define ARGO_CORE_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ARGO_CORE_ABI 21

/* ARGO_CORE_ABI as the library was built. */
int argo_core_abi(void);

/* Frees a string the library returned. NULL is ignored. */
void argo_core_free(char *string);

/* The Argo commit ArgoCore was copied from, as in core/UPSTREAM ("7780b48"). */
char *argo_core_upstream(void);

/* What Enter in the address bar opens for the typed text (TypedURL, SearchEngine): the address it names, with a
 * scheme added when it has none, or the engine's search for it. engine is "google", "duckduckgo", "bing" or "kagi";
 * anything else means Google. Empty when the text is only spaces. */
char *argo_core_navigation_for(const char *typed, const char *engine);

/* 1 when the typed text is an address rather than a search (TypedURL.looksLikeURL), else 0. */
int argo_core_looks_like_url(const char *typed);

/* The engine's results page for a query (SearchEngine.searchURL). */
char *argo_core_search_url(const char *engine, const char *query);

/* The tab shown after the shown one closes (CloseSuccessor): the index, in a list of count tabs shown top to bottom,
 * of the tab to show, or -1 for none. closing is the closing tab's index; previous is the index of the tab shown
 * just before it, or -1 when there is none or it has no page. */
ptrdiff_t argo_core_close_successor(ptrdiff_t closing, ptrdiff_t previous, ptrdiff_t count);

/* The address without tracking parameters (utm_* and click ids), for copying a link (CleanURL.withoutTrackers). */
char *argo_core_clean_url(const char *url);

/* 1 when Lookout may load the address before a click: a plain http(s) page that doesn't look like it changes
 * anything (signing out, deleting, paying, a token in its query). Else 0. */
int argo_core_lookout_is_safe(const char *url);

/* sidebar.json as Argo loads and saves it: the given file's text read the way the Mac reads it (older shapes
 * included) and written back the way the Mac writes it. A fresh sidebar (one space, nothing in it) when json is NULL
 * or can't be read; *ok is then 0, else 1 (ok may be NULL). */
char *argo_core_sidebar_normalized(const char *json, int *ok);

/* The window's tabs as sidebar.json holds them: space's Today tabs (space an id from argo_core_sidebar_spaces;
 * NULL, empty or unknown: the first space's), top to bottom, one line each, "id<TAB>url<TAB>title" (tabs and line
 * breaks in a title are spaces). Empty when there are none; a missing or unreadable file (json NULL) has none. */
char *argo_core_sidebar_today_tabs(const char *json, const char *space);

/* sidebar.json with space's (as above) Today tabs replaced by tabs, given in the form above. A line whose id is one
 * of the Today tabs keeps that tab (with the new address and title); a line with an empty id is a new tab. Today
 * tabs that aren't listed leave the file. Pinned tabs, favorites, folders and other spaces stay as they are. A
 * missing or unreadable file (json NULL) starts from a fresh sidebar. Read the tabs back with
 * argo_core_sidebar_today_tabs to learn the new tabs' ids. */
char *argo_core_sidebar_set_today_tabs(const char *json, const char *space, const char *tabs);

/* The spaces of sidebar.json in the sidebar's order, a line each: "id<TAB>title<TAB>emoji<TAB>sidebar<TAB>shown<TAB>swatch"
 * (ABI 15 added all after title): the space's emoji (empty for a symbol, a picture or none), the sidebar's colour and
 * the shown tab row's as "#RRGGBB" (the theme's light tint), and the editor's swatch the theme came from, or -1. */
char *argo_core_sidebar_spaces(const char *json);

/* sidebar.json with the editor's icon and colour for space (ABI 15): emoji's first character becomes its emoji, an
 * empty one takes an emoji away (not a symbol or picture), and swatch 0-8 (Arc's bright colours) gives it that
 * colour's theme; -1 keeps the theme. */
char *argo_core_sidebar_style_space(const char *json, const char *space, const char *emoji, int swatch);

/* (ABI 19) sidebar_spaces' lines end with a seventh field: the space's own search engine (google, duckduckgo, bing,
 * kagi), empty for the default. space_engine: sidebar.json with space searching with engine ("" for the default),
 * saved as its Chromium keyword as the Mac writes it. */
char *argo_core_sidebar_space_engine(const char *json, const char *space, const char *engine);

/* (ABI 20) sidebar_spaces' lines end with an eighth field: the Chromium folder of the space's profile ("Profile <id>"),
 * empty for Default. sidebar_profiles: "id\tname\tfolder" lines, Default first with an empty id and folder.
 * space_profile: sidebar.json with space in profile ("" for Default), or in a new profile called new_name when it
 * isn't empty; a name of only spaces or an unknown profile changes nothing. */
char *argo_core_sidebar_profiles(const char *json);
char *argo_core_sidebar_space_profile(const char *json, const char *space, const char *profile, const char *new_name);

/* (ABI 21) sidebar_spaces' lines end with three more fields: the space's SF Symbol, Windows' glyph for it (a private
 * use character of Segoe Fluent Icons, empty when there's none) and 1 when it has a picture. space_symbols: the
 * editor's symbols, "symbol\tglyph" lines. space_symbol: sidebar.json with that symbol as the space's icon (one with
 * a glyph). space_picture: the space's picture, base64 PNG, empty for none. set_space_picture: sidebar.json with a
 * picture (base64 PNG within the Mac's size limit). */
char *argo_core_space_symbols(void);
char *argo_core_sidebar_space_symbol(const char *json, const char *space, const char *symbol);
char *argo_core_sidebar_space_picture(const char *json, const char *space);
char *argo_core_sidebar_set_space_picture(const char *json, const char *space, const char *base64);

/* Archiving tabs left unused (ABI 16): the Today tabs of every space idle longer than its profile's "Archive tabs
 * after" in settings (settings.json's text, NULL for the defaults: 12 hours), counted from when each was last shown or
 * made, as "space\tid\turl\ttitle" lines. selected: the ids of tabs shown in a window, a line each, which stay. now:
 * seconds since 1970, 0 for now. sidebar_remove: sidebar.json without the items ids (a line each). */
char *argo_core_auto_archive_due(const char *json, const char *settings, const char *selected, double now);
char *argo_core_sidebar_remove(const char *json, const char *ids);
/* The notice once someone is at the window after passes archived count tabs (ABI 18), "Auto archived 3 tabs"; ""
 * for none. */
char *argo_core_auto_archive_notice(int count);

/* Open folders (ABI 17), as the Mac keeps them in windows.json's expandedFolders: a folder is open only while listed.
 * expanded_folders: the ids, a line each (none for json NULL or unreadable). set_expanded_folders: json (NULL: no file
 * yet) with that key set to ids (a line each), every other key kept. */
char *argo_core_windows_expanded_folders(const char *json);
char *argo_core_windows_set_expanded_folders(const char *json, const char *ids);

/* The editor's swatches, a "#RRGGBB" line each, in order (ABI 15). */
char *argo_core_space_swatches(void);

/* sidebar.json with a new space at the end ("Space 2", ...), as the Mac makes one; it's the last space listed. */
char *argo_core_sidebar_add_space(const char *json);

/* sidebar.json with a tab for url added at the end of space's Today tabs (Move Tab to a space). An unknown space
 * leaves the file as it is. */
char *argo_core_sidebar_add_today_tab(const char *json, const char *space, const char *url, const char *title);

/* A space's favorites, pinned tabs and Today tabs together (ABI 13; folders ABI 14), as
 * "section\tid\turl\ttitle\tkind\tfolder" lines, section one of favorite, pinned, today, kind tab or folder (a
 * folder's url empty, its title its name) and folder the id of the folder it is in: favorites first, then pinned, then
 * Today, each top to bottom with a folder before what it holds. set_tabs writes them back the same way: a tab or
 * folder keeps its item when it moves, a newly pinned tab takes its page as the pinned page, a new folder takes the id
 * it brings, and live folders and Today's groups stay after the rest. */
char *argo_core_sidebar_tabs(const char *json, const char *space);
/* (ABI 16) Each tab line ends with a seventh field, lastActive: when the tab was last shown, in whole seconds since
 * 1970, empty for never. set_tabs keeps it as the tab's timeLastActiveAt, which the archive clock counts from. */
/* (ABI 28) And an eighth, name: a tab's own name from Rename Tab… (the item's title, trimmed), empty for none, which
 * set_tabs keeps as the Mac's rename does. (ABI 29) And a ninth, muted: "1" for a tab Mute / Unmute Tab muted
 * (TabData.muted), empty otherwise. */
/* (ABI 37) Split View: kind "split" for a Today split (the Mac's split item), its url and title empty and its name in
 * the eighth field, with a tenth, "horizontal" or "vertical", and an eleventh, the place among its panes of the one with
 * the keys. Its panes follow it, each naming it as folder. set_tabs keeps a split's item and its panes' widths; a split
 * left with one pane or none goes, the pane taking its place. Favorites' and pinned splits stay as they are. */
char *argo_core_sidebar_set_tabs(const char *json, const char *space, const char *tabs);

/* Manage Spaces (ABI 56): sidebar.json with `space` at `index` of the spaces' order (clamped). */
char *argo_core_sidebar_move_space(const char *json, const char *space, int index);

/* The space editor and Delete Space (ABI 12). rename_space: sidebar.json with space named title (trimmed, at most
 * the Mac's length, "Space" for none). space_tabs: every tab space holds (favorites another space doesn't share,
 * pinned, folders, Today) as "id\turl\ttitle" lines, for the archive. delete_space: sidebar.json without space and
 * all it held, or "" when it can't go (the only space, or unknown). */
char *argo_core_sidebar_rename_space(const char *json, const char *space, const char *title);
char *argo_core_sidebar_space_tabs(const char *json, const char *space);
char *argo_core_sidebar_delete_space(const char *json, const char *space);

/* settings.json the same way: Argo's settings as the Mac reads and writes them, the defaults when json is NULL or
 * can't be read. */
char *argo_core_settings_normalized(const char *json, int *ok);

/* Settings > Privacy's switches the shell applies, from settings.json's text (NULL: the defaults), as "name=0" or
 * "name=1" lines: httpsOnly ("Always use secure connections"), blockCookieBanners, blockAdsAndTrackers,
 * searchSuggestions (the search engine's suggestions in the command bar); and (ABI 37) "splitPanes=4" or "=8", the most
 * panes a split holds (SplitPaneLimit, eight with splitMorePanes). */
char *argo_core_settings_privacy(const char *json);

/* Settings > Privacy > "Block cookie banners": the script to run at the start of every document in Argo's own
 * isolated world (never the page's), which adopts the Mac's stylesheet hiding consent banners. Empty when the switch
 * is off (the default). Sites in pausedFilterHosts are left alone. */
char *argo_core_cookie_banner_script(const char *json);

/* Settings' search engine ("google", "duckduckgo", "bing" or "kagi") from settings.json's text, or "google". */
char *argo_core_settings_search_engine(const char *json);

/* history.json, the visited pages the command bar suggests, held by the library between calls. load replaces what
 * it holds with the file's text (NULL or unreadable: nothing). record notes a page: kind 0 a visit (a page loaded,
 * with its title if known), 1 a title for a page already visited, 2 an address entered in the command bar (not a
 * search). argo_core_history_json is the text to write back to history.json. */
void argo_core_history_load(const char *json);
void argo_core_history_record(const char *url, const char *title, int kind);
char *argo_core_history_json(void);

/* The command bar's rows for query, as the Mac app ranks them, from the window's tabs, the history held above,
 * popular sites, the commands Windows has and the spaces. tabs: a line per tab in window order, "age\tid\turl\ttitle"
 * (seconds since it was shown, -1 never; its item in sidebar.json or ""). shown: the shown tab's place (left out), or -1. engine: as
 * argo_core_navigation_for. spaces: as argo_core_sidebar_spaces gives them; shown_space: the id of the space the
 * window shows (no "Switch to" it). The answer's first line is what the query completes to (empty for nothing);
 * then a line per row, best first: "kind\ttab\turl\ttitle\tsubtitle", kind one of navigate, search, tab,
 * history, site, archived (a closed tab to restore), command (url: the command's id), space (Switch to; url: the space's id) and move (Move Tab to;
 * url: the space's id), and tab the tab's place for a tab row, else -1. The row for the completion comes first;
 * Enter with nothing chosen opens the first row. */
char *argo_core_command_bar(const char *query, const char *tabs, ptrdiff_t shown, const char *engine,
                            const char *spaces, const char *shown_space, int suggestions);

/* The search engine's own suggestions (ABI 10), as the Mac asks for them. suggest_url answers the address to fetch
 * for query, without cookies, or "" for none: on 0 (searchSuggestions off), nothing typed, an address with a
 * scheme, or an answer already in. answered hands over the fetched body (NULL when the fetch failed) and returns
 * how many suggestions the query now has. argo_core_command_bar with suggestions 1 lists them as search rows (or
 * history rows for a site) to fill the bar's five rows. reset forgets them when the bar closes. */
char *argo_core_search_suggest_url(const char *query, const char *engine, int on);
int argo_core_search_suggestions_answered(const char *query, const char *engine, const char *body);
void argo_core_search_suggestions_reset(void);

/* archive.json, the Mac's archive of closed tabs (ABI 11), held in memory: load replaces it with the file's text
 * (NULL: empty), add puts a closed tab first (id: its item in sidebar.json or ""; space: its space's id or "";
 * reason "manual" for Close Tab, "clear" for Clear Today, "spaceDeleted" for Delete Space; a page that isn't http(s) isn't kept), restore_last takes
 * the newest back out as "url\ttitle" ("" for none), restore takes the newest for url back out (1, or 0 for
 * none), and json is the text to write back. argo_core_command_bar lists archived tabs as "archived" rows (url:
 * the address; restore it when one is picked) and Restore Last Closed Tab as the command reopenClosedTab. */
void argo_core_archive_load(const char *json);
void argo_core_archive_add(const char *url, const char *title, const char *id, const char *space, const char *reason);
char *argo_core_archive_restore_last(const char *settings, const char *space);
int argo_core_archive_restore(const char *url);
char *argo_core_archive_json(void);
/* View Archive… and Clear Archive (ABI 31). archive_list: the archived tabs, newest first, at most limit, as
 * "url\ttitle\tarchivedAt" lines (whole seconds since 1970). archive_clear: empties the archive (SidebarStore.clearArchive)
 * and answers how many entries went; write archive_json back after it. */
char *argo_core_archive_list(int limit);
int argo_core_archive_clear(void);

/* Settings > Privacy > "Block third-party ads and trackers". load reads Argo's lists (domains.txt and filters.txt's
 * text), settings.json (the switch, the downloaded lists switched on, and pausedFilterHosts) and the downloaded
 * lists kept in list_folder (the data folder's Blocklists; NULL or empty for none), and returns a line for the log.
 * Load again after a list is kept: the new rules replace the old whole. verdict may be called from any thread: 0 lets the request go, 1 stops it as a listed
 * domain (only when it isn't first-party), 2 as one of Argo's filters. page is the top-level page's address (NULL or
 * empty for none); type a Chromium resource type name ("script", "image", "main_frame", ...): the page's own
 * document is never stopped. */
char *argo_core_blocker_load(const char *domains, const char *filters, const char *settings, const char *list_folder);
int argo_core_blocker_verdict(const char *url, const char *page, const char *type);

/* What the downloaded lists do to the page at url itself (ABI 9): a script for the engine to run in Argo's own
 * isolated world at the start of each document, which adopts the lists' hiding rules for the page's host as a
 * stylesheet and runs their scriptlets, in the top frame of a document on that host only. Empty when nothing
 * applies (no lists loaded, a paused site, a page that isn't http or https). */
char *argo_core_page_filter(const char *url);

/* The downloaded lists (EasyList, EasyPrivacy and uBlock's filters unless settings.json says otherwise), kept in
 * folder in the Mac's format. due answers the addresses to fetch now, one a line: those without a copy and those
 * whose copy is old (a day at launch, a week while running: at_launch 1 or 0; 2 gives every list switched on). store keeps a list's text as
 * fetched and answers a line for the log; a list without usable rules isn't kept. */
char *argo_core_block_lists_due(const char *settings, const char *folder, int at_launch);
char *argo_core_block_list_store(const char *folder, const char *address, const char *text);

/* Downloads (ABI 22), kept in downloads.json as the Mac keeps them (newest last, at most 200). add: json (NULL: no
 * file yet) with a finished download at path added, from the profile whose Chromium folder is profile ("Default" for
 * NULL or empty). hide: json without the entry id. tray: the newest limit entries whose files are still there, oldest
 * first, as "id\tpath\tsubtitle" lines, subtitle how long ago it finished ("2 minutes ago"). subtitle: the line under a
 * download Chromium still reports on (state 0 running, 1 paused, 2 failed, 3 cancelled; bytes_per_second 0 while
 * unmeasured): "1.2 MB of 3 MB — 400 KB/s", "Failed to Download". */
char *argo_core_downloads_add(const char *json, const char *path, const char *profile);
char *argo_core_downloads_hide(const char *json, const char *id);
char *argo_core_downloads_tray(const char *json, int limit);
char *argo_core_download_subtitle(int state, long long received, long long total, double bytes_per_second);

/* Settings > Tabs > "Share Favorites across Spaces with the same profile" (ABI 23). settings_shared_favorites: 1 when
 * settings.json's text (NULL: none) has sharedFavorites on. settings_set_shared_favorites: that text with the switch set,
 * every other key kept. sidebar_share_favorites: sidebar.json shaped for the switch, as the Mac shapes it: on, each
 * profile's spaces show one list (profileFavorites) that their own favorites join; off, each space showing a list gets
 * its own, the first the favorites and the others copies. */
int argo_core_settings_shared_favorites(const char *settings);
char *argo_core_settings_set_shared_favorites(const char *settings, int on);
char *argo_core_sidebar_share_favorites(const char *json, int on);

/* The Mac's numbered and stepping shortcuts (ABI 24). kind 0: Go to Tab `number` (1-8, 9 the last) among `count` tabs
 * in the sidebar's order (favorites, pinned, Today; a folder's tabs where it sits); kind 1: Go to Space `number` among
 * `count`; kind 2: Next (`number` 1) or Previous (-1) Space from the one at `index`, wrapping. The place shown, from 0,
 * or -1 for none. */
ptrdiff_t argo_core_shortcut_target(int kind, ptrdiff_t number, ptrdiff_t index, ptrdiff_t count);

/* Hide Sidebar (ABI 25), kept as the Mac keeps it for new windows: windows.json's sidebarVisibleInNewWindows.
 * sidebar_shown: 1 unless the text (NULL: no file) says hidden. set_sidebar_shown: the text with it set, other keys kept. */
int argo_core_windows_sidebar_shown(const char *json);
char *argo_core_windows_set_sidebar_shown(const char *json, int shown);

/* View History (ABI 26): history.json's visited pages, the latest first, at most `limit`, as
 * "url\ttitle\tseconds since 1970" lines. */
char *argo_core_history_list(int limit);

/* Clear History… (ABI 27), what the Mac's "Delete browsing data" takes from Argo (BrowsingDataClear). choices:
 * "period\tname" lines, Chrome's time periods. clear_history: takes the pages last visited and the tabs closed in
 * `period` out of the history and archive held (write both files after); how many pages went, -1 for no such period. */
char *argo_core_clear_history_choices(void);
ptrdiff_t argo_core_clear_history(int period);

/* Paste and Go (ABI 32), the Mac's ⌥⌘V: what Ctrl+Alt+V does with `clipboard` (NULL: no text on it), `typing` 1 when a
 * text field has the keys. "paste" (paste there), "address\t<line>" or "search\t<line>" (open it in a new tab), or
 * "nothing". */
char *argo_core_paste_and_go(int typing, const char *clipboard);

/* Copy URL as Markdown (ABI 33), the Mac's ⌥⇧⌘C: "[title](address)" for a tab named `name` (empty or NULL: none)
 * showing `title` at `url`, the title as the sidebar names the tab and the address without trackers. */
char *argo_core_markdown_link(const char *name, const char *title, const char *url);

/* Copy URL as Quote (ABI 45), the Mac's ⌃⇧⌘C: the page's selection in curly quotes on one line, a line break, then
 * `url` without trackers and with a text fragment (#:~:text=) that scrolls to the selection; "" when nothing is
 * selected (CleanURL.quote). */
char *argo_core_quote_link(const char *selection, const char *url);

/* Reopening windows (ABI 36), kept as the Mac keeps them in windows.json's windows (WindowSessions). Each window is a
 * line "id\tspace\tx\ty\twidth\theight\tsidebar\tmaximized": the frame's top left and size on Windows' screen (four
 * empty fields for none), sidebar and maximized "1" or "0". windows_restore: the windows to open at launch, the one in
 * front first, never none, for windows.json's and settings.json's text (NULL: none), the sidebar's space ids (one a
 * line) and the main display's height. windows_set_open: windows.json's text with these windows, other keys kept. */
char *argo_core_windows_restore(const char *windows, const char *settings, const char *spaces, double primary_height);
char *argo_core_windows_set_open(const char *json, const char *windows, double primary_height);

/* Picture in Picture and Pause All Media (ABI 39). picture_in_picture_script: the Mac's expression for the user's ask in a
 * Chromium page, run as a gesture; it answers "ok", "none" or the page's refusal. picture_in_picture_note: the log's line
 * for that answer (NULL: none came), empty when the video went out. pause_media_script: what each loaded page runs, which
 * answers [paused, resisted]. pause_media_toast: the Mac's toast for the pages' answers, "paused\tresisted" a line each
 * (any other line: a page that didn't answer). */
char *argo_core_picture_in_picture_script(void);
char *argo_core_picture_in_picture_note(const char *answer);
char *argo_core_pause_media_script(void);
char *argo_core_pause_media_toast(const char *answers);

/* Save Page As (ABI 40), the Mac's ⇧⌘S. save_page_name: the file name the dialog suggests for a page titled `title`
 * ("Page.mhtml" for none), without characters Windows' names can't hold. save_page_single_file: 1 when `path` saves the
 * whole page as MHTML (Page.captureSnapshot), 0 for a .html or .htm name, which saves the page's HTML only. */
char *argo_core_save_page_name(const char *title);
int argo_core_save_page_single_file(const char *path);

/* New Incognito Window (ABI 41), the Mac's ⇧⌘N. incognito_allows: 1 when such a window runs the command `id` (the bar's
 * ids), 0 for what edits or switches spaces, keeps a tab in the sidebar, brings back a closed tab or imports into a new
 * space. incognito_look (ABI 42): "title\tsidebar\tshown\tink\tsecondary\tdivider", the window's name and its colours,
 * dark as the Mac's incognito theme (SpaceTheme.incognito). */
int argo_core_incognito_allows(const char *id);
char *argo_core_incognito_look(void);

/* Next Recent Tab and Previous Recent Tab (ABI 43), the Mac's ⌃Tab and ⌃⇧Tab: `tabs` has a line per tab in sidebar
 * order, "age\tsplit\tpinned\tloaded" (milliseconds since it was last shown, -1 for never; its split, 0 for none; pinned
 * and loaded 0 or 1), `current` is the tab on screen and `step` 1 for Next, -1 for Previous. Returns the tab to show,
 * from 0, or -1 for none (RecentTabOrder). */
ptrdiff_t argo_core_recent_tab(const char *tabs, ptrdiff_t current, int step);

/* Lookout (ABI 44), loading a page before the click, decided on this PC. lookout_rest: what a rest on `link` in `page`
 * starts, "kind\tlimit" (prerender_until_script, and the speculations the page may hold), or "" for nothing; `settings`
 * is settings.json's text, `flags` 1 incognito, 2 battery saver, 4 metered connection, `memory_load` the percentage of
 * memory in use. lookout_plan: a page's plan ("kind\turl" lines, oldest first) with `url` added as `kind` within `limit`,
 * or taken out when `kind` is empty. lookout_script: the script that makes the page's speculation rules match a plan,
 * its elements marked with `attribute`. lookout_site_on: 1 when Lookout runs on `page`. Settings' "lookout" switch and
 * "lookoutSite" (a page, whose site it turns off or on again) go through settings_set. */
char *argo_core_lookout_rest(const char *settings, const char *page, const char *link, int flags, int memory_load);
char *argo_core_lookout_plan(const char *plan, const char *kind, const char *url, int limit);
char *argo_core_lookout_script(const char *plan, const char *attribute);
int argo_core_lookout_site_on(const char *settings, const char *page);
/* Lookout's other triggers (ABI 47). lookout_press: what a plain left press on `link` in `page` starts before the click
 * lands, "kind\tlimit" (prerender for the same site, prefetch for another) or "". lookout_ahead: the page the address bar
 * would open, to load ahead for a new tab, "url\tmilliseconds to wait", or "" (`row_kind` and `row_url` are the bar's
 * top row, "history" or "navigate"; visits come from the history loaded). Arguments otherwise as lookout_rest. */
char *argo_core_lookout_press(const char *settings, const char *page, const char *link, int flags, int memory_load);
char *argo_core_lookout_ahead(const char *settings, const char *typed, const char *row_kind, const char *row_url, int flags,
                              int memory_load);

/* The shield for sites the person doesn't know yet (ABI 46, ArgoCore's SiteShield). shield_load: site-visits.json's
 * text (NULL: none); returns 1 when the log was seeded from the history loaded and should be written. shield_refresh:
 * sidebar.json's and settings.json's text (pinned tabs and favorites in every space, siteShieldOffSites).
 * shield_visit: a normal window's page loaded at `time` (seconds since 1970); 1 when the log changed. shield_decide:
 * "shielded\tsite" or "open\treason\tsite" (familiar, pinned, local, internal or siteOff). shield_json: the log's text.
 * clear_history forgets visits as it forgets history. The bar's "siteShieldSite" (a page) goes through settings_set. */
int argo_core_shield_load(const char *json);
void argo_core_shield_refresh(const char *sidebar, const char *settings);
int argo_core_shield_visit(const char *url, double time);
char *argo_core_shield_decide(const char *url);
char *argo_core_shield_json(void);

/* Pinned tabs (ABI 48). sidebar_pinned_home: "url\ttitle", the home of the pinned tab or favorite `item` (sidebar.json's
 * savedURL, and homeTitle or empty), or "" for a Today tab or none (Reset Pinned Tab). windows_collapsed_pinned and
 * windows_set_collapsed_pinned: windows.json's collapsedPinnedSpaces, one space id per line, every other key kept.
 * pinned_listed: what a collapsed section lists of `rows` (top-level pinned rows, one per line): the open tab's row and
 * the peeked one, in order (PinnedPeek.listed); empty `open` or `peek` for none. */
char *argo_core_sidebar_pinned_home(const char *json, const char *item);
char *argo_core_windows_collapsed_pinned(const char *json);
char *argo_core_windows_set_collapsed_pinned(const char *json, const char *ids);
char *argo_core_pinned_listed(const char *open, const char *peek, const char *rows);

/* Copy Split as Markdown (ABI 50): `panes` one "name\ttitle\turl" line per pane in the order shown. Returns
 * "notice\ntext" (the Mac's "Copied 2 split links", then one "- [title](<address>)" line per pane that may be shared),
 * or "" when nothing may be copied. */
char *argo_core_split_references(const char *panes);

/* Little Window's size (ABI 51): windows.json's littleWindowSize ("{1400, 900}", the Mac's form) as "width\theight",
 * or "" for none (or the Mac's old default); set_little_size returns `json` with it set, every other key kept. */
char *argo_core_windows_little_size(const char *json);
char *argo_core_windows_set_little_size(const char *json, int width, int height);

/* A link from another app (ABI 52): where `url` opens by `settings` (settings.json, NULL for none): "little\t<space or
 * empty>" (a Little Window, by default), "space\t<id>" or "recent" (the space in use), Air Traffic Control first. */
char *argo_core_link_destination(const char *settings, const char *url);

/* Privacy Snapshot (ABI 53): the host on the first line, then "d\t<label>\t<value>" for the page and
 * "p\t<label>\t<value>" for its privacy preferences, by `settings` (settings.json, NULL for none). */
char *argo_core_privacy_snapshot(const char *settings, const char *address, int is_private);

/* The lookalike sign-in guard (ABI 54): "" for `host` if it's a site in the history or pins held or looks like none;
 * else "<real site>\t<title>\t<words>\t<go>\t<stay>". */
char *argo_core_signin_lookalike(const char *host);

/* The expression that settles with "focus" when a password field takes focus, for Argo's own world of a page. */
char *argo_core_signin_watch(void);

/* The password reuse check (ABI 55): load password-checks.json's text (NULL: none). */
void argo_core_password_load(const char *json);

/* A password typed on `url` (8 or more characters). On a familiar site (`familiar`: the shield leaves it open) its
 * salted hash is kept and the answer is "saved"; elsewhere "reuse\t<other site>\t<title>\t<words>\t<ok>" when it's
 * a password kept for another site; else "". Runs PBKDF2: call it off the UI thread. */
char *argo_core_password_typed(const char *url, const char *password, int familiar);

/* What password-checks.json holds: the salted hashes, never a password. */
char *argo_core_password_json(void);

/* Forgets every hash (Clear History… for all time does it too). */
void argo_core_password_clear(void);

/* The watch for Argo's own world of a page: settles with "typed:<password>" when a password field of 8 or more
 * characters loses focus and, when `watch_focus` is set, with "focus" when one takes focus. */
char *argo_core_password_watch(int watch_focus);

/* Third parties wait (ABI 57). on: 1 when embeds wait on `page` by `settings` (settings.json, NULL for none). held: the
 * embed a frame at `address` is on `page` (its name), "" when it loads at once. released: `address` without the box's
 * release key, "" when it has none. script: the box, for Argo's own world of the page. All but script are pure and
 * safe on any thread. */
int argo_core_third_parties_on(const char *settings, const char *page);
char *argo_core_third_parties_held(const char *address, const char *page);
char *argo_core_third_parties_released(const char *address);
char *argo_core_third_parties_script(void);

/* Developer tools (ABI 58): the script the DevTools frontend runs for `action` ("console", "network", "elements",
 * "inspect"), now when `frontend_up`, else once it has loaded; "" for none. */
char *argo_core_devtools_script(const char *action, int frontend_up);

/* Set as Default Browser (ABI 59): "step\tnotice\tsettings address" (step: already, install or choose; the address of
 * Windows' Default apps page for Argo only for choose), by whether the installer registered Argo and whether it
 * already opens web links. */
char *argo_core_default_browser(int registered, int is_default);

/* Check for Updates (ABI 60). check: "step\tversion\tsetup\tsha256\tnotice" (step: newer, current, source or
 * unreadable) for the feed's text ("" when it couldn't be fetched), the feed's address and this copy's version.
 * downloaded: "step\tnotice" (ready, mismatch or failed) for the feed's SHA-256 and the downloaded file's ("" when it
 * didn't download). due: 1 when Argo checks on its own, a day after the last check (times in ms since 1970). */
char *argo_core_update_check(const char *feed, const char *feed_address, const char *current);
char *argo_core_update_downloaded(const char *version, const char *expected, const char *actual);
int argo_core_update_due(long long last_checked, long long now);

/* Blank Window (ABI 61): "title\tsidebar\tshown", its header ("This Window") and its light tint as #RRGGBB. */
char *argo_core_blank_window_look(void);

/* Language Settings (ABI 62). clean: the typed codes as Chromium keeps intl.accept_languages ("da,en-GB"), "" when
 * none is left. summary: the codes' English names, comma-separated. */
char *argo_core_languages_clean(const char *typed);
char *argo_core_languages_summary(const char *codes);

/* New Stronghold Window (ABI 63). look: "title\tsidebar\tshown\tink\tsecondary\tdivider", as the incognito look.
 * shields: 1 when Stronghold shields `url` (every http(s) site). */
char *argo_core_stronghold_look(void);
int argo_core_stronghold_shields(const char *url);

/* Open Library… and View Media… (ABI 64). library_pages: the pages, "id\ttitle\tone\tmany\tsearch prompt" a line
 * (downloads, media, archive, spaces). library_folders: the media folders settings.json picks, a line each (documents,
 * desktop, screenshots, downloads). library_media: of `files` ("path\tseconds" lines), the pictures and videos shown,
 * newest first, without settings.json's mediaHidden, at most `limit`, as "path\tseconds\tvideo (1/0)" lines.
 * settings_set takes "mediaHide" with a path for Hide from Library. */
char *argo_core_library_pages(void);
char *argo_core_library_folders(const char *settings);
char *argo_core_library_media(const char *files, const char *settings, int limit);

/* Open Task Manager (ABI 65): of the engine's tasks, "id\ttype (cef_task_type_t)\ttitle\tcpu %\tprocessors\tmemory
 * bytes (-1 unknown)\tkillable (1/0)" lines, the page's summary line ("6 processes, 412.0 MB") then its rows, the
 * browser first and the rest by memory: "id\tkind\ttitle\tmemory\tcpu\tkillable (1/0)". */
char *argo_core_task_manager_rows(const char *tasks);

/* Import Browser Data (ABI 66): sidebar.json's text with a new space `title` holding a Chromium profile's bookmarks
 * (Bookmarks and AccountBookmarks text, either NULL) and its last session's open tabs in Today (`session`, `length`
 * bytes of a Sessions/Session_* file, NULL for none). `count` gets the bookmarks that came over, `tabs` the open tabs;
 * empty text when neither did. */
char *argo_core_import_profile(const char *json, const char *title, const char *local, const char *account,
                               const unsigned char *session, int length, int *count, int *tabs);

/* Pop-up blocker (ABI 76). popup_blocks: 1 when a page's new tab or window (CEF's disposition) is held back: no click
 * (`user_gesture` 0), a new tab or window, the site not always allowed. `list` is the page's held-back pop-ups,
 * "id\turl" lines, oldest first. popups_menu: "b\t<button help>", "h\t<heading>", "p\t<id>\t<title>" each, "a\t<Open
 * All…>" for two or more and "s\t<Always Allow…>" for a web page; "" when none waits. popups_open: pop-up `id` (-1:
 * all): "o\t<url>" to open, then "r\t<id>\t<url>" left. popups_opened: `list` without `url`, which the page opened. */
int argo_core_popup_blocks(int user_gesture, int disposition, int allowed);
char *argo_core_popups_menu(const char *list, const char *page);
char *argo_core_popups_open(const char *list, int id);
char *argo_core_popups_opened(const char *list, const char *url);

/* The spaces that show their dark side now (ABI 97): "id\tsidebar\tshown\tink\tsecondary\tdivider" lines, the Blank
 * Window's under the id "blank"; `system_dark`: Windows shows apps dark, which a space on Auto follows. */
char *argo_core_dark_spaces(const char *json, int system_dark);

/* Settings > Sync (ABI 98): the sidebar, settings and shortcuts through a folder a service syncs. Load sync.json's and
   sync-history.json's texts (NULL: none) with the PC's name and what tells it from others; give each file's text for
   the next action, "local/<name>" or "folder/<name>" (NULL: not there; arriving: still on its way); then act. "write"
   or "apply" say argo_core_sync_take holds files to write, "folder/<name>" or "local/<name>"; act "written" or
   "applied" after, with what went wrong or "". take also answers "sync" (the folder, "" while off), "status" and, after
   an apply, "forget": ids for argo_core_archive_forget, which takes tabs sync brought back out of the archive. */
void argo_core_sync_load(const char *state, const char *history, const char *device, const char *seed);
void argo_core_sync_file(const char *name, const char *text, int arriving);
char *argo_core_sync_act(const char *action, const char *argument, double now);
char *argo_core_sync_take(const char *name);
int argo_core_archive_forget(const char *ids);
/* Settings > Shortcuts (ABI 99). `shell`: the window's own actions, "id<TAB>name<TAB>modifiers,key ..." to a line
   (Ctrl 1, Shift 2, Alt 4; virtual-key codes); `json`: shortcuts.json's text or NULL. The keys to listen for, the
   editor page's state, and a change from it: a note for the person, a line break, the file's new text or nothing. */
char *argo_core_shortcuts(const char *shell, const char *json);
char *argo_core_shortcuts_state(const char *shell, const char *json, const char *note);
char *argo_core_shortcuts_change(const char *shell, const char *json, const char *key, const char *value);
/* The rest of the Mac's tab, download and block list settings (ABI 100). `json`: settings.json's text or NULL;
   `profile`: a profile's folder name, "" for Default. argo_core_settings_page takes the profile too, and
   argo_core_archive_restore_last the settings and the space it's asked in.
   Where downloads go: "1" (ask for each) or "0", a tab, the folder or nothing for Downloads. */
char *argo_core_download_location(const char *json, const char *profile);
/* Asked before Argo quits: "title<TAB>detail<TAB>yes<TAB>no", or "" to quit at once. */
char *argo_core_quit_question(const char *json, int downloads_running);
/* The value the settings page has for `key`, "" for none. */
char *argo_core_setting_value(const char *json, const char *key);
/* Settings > Block lists' page: its state, and a change from it (the note, a line break, settings.json's new text or
   nothing). `folder`: the Blocklists folder. */
char *argo_core_block_lists_state(const char *json, const char *folder, const char *note, int busy);
char *argo_core_block_lists_change(const char *json, const char *folder, const char *key, const char *value);
/* The sidebar with the mouse (ABI 101). menu: for what was right-clicked (SidebarMenu.Place as JSON), "id<TAB>title<TAB>
   flags" lines, "-" a line, ">" and "<" around a submenu, flags "d" dimmed and "c" ticked. drop: where the tab or folder
   `dragged` lands at `y` among the rows on screen ("key, kind, section, parent, group, depth, open, top, height" by tabs,
   one a line), "section, folder, group, before, line, depth" by tabs or "". resize: a drag of the edge from `width`, then
   the width for how far it went (0: hidden). windows_*: windows.json's sidebarWidth, 0 for none kept. */
char *argo_core_sidebar_menu(const char *place);
char *argo_core_sidebar_drop(const char *rows, const char *dragged, double y);
void argo_core_sidebar_resize_begin(double width);
double argo_core_sidebar_resize_move(double translation, double speed);
double argo_core_windows_sidebar_width(const char *json);
char *argo_core_windows_set_sidebar_width(const char *json, double width);
/* The first launch's welcome (ABI 102). due: 1 until settings.json's hasSeenImportPrompt (the setting "welcomed"), for a
   sidebar with two tabs at most. state: its page's object, from "name<TAB>profiles" lines of browsers. may_change: 1 for a
   setting and value the page may give. imported: what an import brought, as a sentence. sidebar_welcome_favorites:
   sidebar.json's text with the picked sites (their places, by commas) in the space's favorites; `offered`: the lines
   argo_core_welcome_sites gave, when the page showed those (ABI 107). */
int32_t argo_core_welcome_due(const char *settings, const char *sidebar);
char *argo_core_welcome_state(const char *settings, const char *browsers, int32_t offers_default);
int32_t argo_core_welcome_may_change(const char *key, const char *value);
char *argo_core_welcome_imported(int32_t bookmarks, int32_t tabs, const char *browser);
char *argo_core_sidebar_welcome_favorites(const char *json, const char *space, const char *picked, const char *offered);
/* Firefox's bookmarks and open tabs, and the sites visited most (ABI 107). Rows of a database come as text: fields between
   U+001F, rows between U+001E. firefox_profiles: where the default profile may be, best first, from profiles.ini, as
   "path<TAB>relative (1/0)" lines. import_firefox: argo_core_import_profile with places.sqlite's rows (id, type, parent,
   title, guid, dateAdded, url, page title) and a .jsonlz4 session store. welcome_sites: the welcome's sites from rows of
   url, title and visits, as "name<TAB>url<TAB>visited (1/0)" lines. */
char *argo_core_firefox_profiles(const char *ini);
/* Arc's spaces (ABI 107): sidebar.json's text with every space of a StorableSidebar.json. `count` gets the favorites and
   pinned tabs that came over, `tabs` the ones in Today; empty text when there were none. */
char *argo_core_import_arc(const char *json, const char *arc, const char *local_state, int *count, int *tabs);
/* ABI 110. import_arc's `local_state`: Arc's User Data's Local State, for its profiles' names. settings_import_arc:
   settings.json's text with the routes of a StorableLinkRouting.json, "" when nothing changes; `sidebar` and `spaces` as
   archive_import_arc takes them. */
char *argo_core_settings_import_arc(const char *settings, const char *routing, const char *sidebar, const char *spaces);
/* ABI 108. archive_import_arc: a StorableArchiveItems.json into the archive held, by date; how many tabs came over.
   `spaces`: the ids of the spaces import_arc made from `sidebar`, one a line. import_zen: Zen's spaces from its
   zen-sessions.jsonlz4, or with that NULL from `store`, Firefox's session store, and zen_workspaces' rows (uuid, name, icon,
   theme_colors, theme_opacity, theme_texture); `bookmarks` as import_firefox takes them. */
int32_t argo_core_archive_import_arc(const char *archive, const char *sidebar, const char *spaces);
char *argo_core_import_zen(const char *json, const unsigned char *session, int session_length, const unsigned char *store,
                           int store_length, const char *workspaces, const char *bookmarks, int *count, int *tabs);
char *argo_core_import_firefox(const char *json, const char *title, const char *bookmarks, const unsigned char *session,
                               int length, int *count, int *tabs);
char *argo_core_welcome_sites(const char *visited);
/* Several tabs at once and pinned pages (ABI 103). pick: the picked tabs, one a line, once `id` was clicked with Ctrl or
   (`range`) Shift; `rows` (the tabs listed, from the top) and `picked` are ids one a line, `open` the tab on screen, `anchor`
   the last one clicked. sidebar_set_pinned_home: sidebar.json's text with the pinned tab or favorite `item` opening on the
   address typed, or with NULL on the page it shows; "" when nothing changes. */
char *argo_core_sidebar_pick(const char *id, int32_t range, const char *rows, const char *picked, const char *open,
                             const char *anchor);
char *argo_core_sidebar_set_pinned_home(const char *json, const char *item, const char *typed);
/* Folder previews and Export Spaces (ABI 104). folder_preview: the preview's page state for {"title", "dark", "now", "tabs":
   [{"id", "title", "url", "used", "icon"}]} (seconds since 1970), "" without tabs. sidebar_export: sidebar.json's favorites and
   pinned tabs as a bookmarks file, with `date` in its heading. */
char *argo_core_folder_preview(const char *json);
char *argo_core_sidebar_export(const char *json, const char *date);
/* What the bar learned (ABI 105): commandbar.json in and out; ranking_record: `value` was picked for `query`, or, with a null
   query, the command `value` ran. history_delete: the page leaves history and what was learned for it, 1 when it was there.
   link_place: "split", "little" or "" for a link clicked with Ctrl and Alt or the middle button (`middle_age`: seconds since it,
   -1 for never; `panes`: in the page's split). little_window_expired: whether one unused for `idle` seconds closes. */
void argo_core_ranking_load(const char *json);
char *argo_core_ranking_json(void);
void argo_core_ranking_record(const char *query, const char *value);
int32_t argo_core_history_delete(const char *url);
char *argo_core_link_place(const char *settings, const char *url, int32_t disposition, int32_t ctrl_alt, int32_t panes, double middle_age);
int32_t argo_core_little_window_expired(const char *settings, double idle);
/* Folder icons (ABI 105): "folder\tsymbol\temoji" lines of sidebar.json; and the file with a folder's symbol, "" for none, or ""
   when nothing changes. */
char *argo_core_sidebar_folder_icons(const char *json);
char *argo_core_sidebar_set_folder_icon(const char *json, const char *folder, const char *symbol);
/* ABI 106. ranking_shown: the tab with this item id was switched to, which command_bar's tabs ("age\tid\turl\ttitle") count.
   recent_pages: the page state of the card beside a favorite or pinned tab {"url", "title", "dark", "now", "icon"} with the
   pages visited on its site, "" for a site without a card or with recentPagesPreviews off. */
void argo_core_ranking_shown(const char *id);
char *argo_core_recent_pages(const char *settings, const char *json);
/* The cards beside Gmail and Google Calendar (ABI 108). site_card_source: where the card of a tab at `url` is read,
   "feed<TAB>address", "page<TAB>address<TAB>script", or "" for none. site_card: its page state from recent_pages' JSON with
   the "status" and "body" that came, "" for none. */
char *argo_core_site_card_source(const char *settings, const char *url);
char *argo_core_site_card(const char *settings, const char *json);
/* ABI 109. new_document: the "New documents" app of a profile (its folder's name), "id<TAB>command's name<TAB>address", or "".
   command_bar lists its command for a space line whose id is "document:<id>". */
char *argo_core_new_document(const char *settings, const char *profile);
/* ABI 110. site_card_source may answer "outlook<TAB>address": a hidden page of it, whose requests (DevTools'
   Network.requestWillBeSent) go to outlook_script until it gives the script to run there; outlook_signed_out: 1 once the page
   is at `url` to sign in. calendar_watched: where the countdown on a calendar tab is read, as site_card_source;
   calendar_countdown: "12m", "Now" or "" from that script's answer. */
char *argo_core_outlook_script(const char *params);
int32_t argo_core_outlook_signed_out(const char *url);
char *argo_core_calendar_watched(const char *settings, const char *url);
char *argo_core_calendar_countdown(const char *answer);
/* ABI 111. A Little Window's profile, kept per site in windows.json. little_space: the space a link from another app opens
   one for, "" for `last_used`. little_remember: windows.json's text with the profile's id ("" Default) picked for `url`'s
   site, "" when nothing changes. little_reload: the address to load again in another profile. */
char *argo_core_little_space(const char *sidebar, const char *windows, const char *url, const char *last_used);
char *argo_core_little_remember(const char *windows, const char *url, const char *profile);
char *argo_core_little_reload(const char *opened, const char *shown, int32_t went_on);
/* ABI 112. What the blocker kept from loading: `counts` ("8=12 16=3", the resource type bits of the Mac's engine) added to
   blocking-savings.json's text (NULL: no file yet). Answers the settings page's line ("" until something was blocked), a
   newline, and the file's new text ("" when it stays as it is). `now` is in seconds since 1970. */
char *argo_core_blocked_savings(const char *json, const char *counts, double now);

#ifdef __cplusplus
}
#endif

#endif /* ARGO_CORE_H */
