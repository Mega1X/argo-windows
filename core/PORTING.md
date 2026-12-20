# ArgoCore on Windows

`core/Packages/ArgoCore` is the Mac app's ArgoCore package: the decisions Argo makes without a window or a page
(spaces and the sidebar, settings, command bar ranking, block lists, privacy rules), each with its tests. It is
copied from Argo at the commit in `UPSTREAM` and changed only as `windows-portability.patch` records, so that it
builds and its tests run with Swift on Windows (and Linux). The tests are the spec: when they pass here, those
decisions behave as they do on the Mac.

`core/resources/blocklist/filters.txt` and `core/engine/chromium/patches/cra-third-parties-wait.patch` are there
because two tests read them from the repository, at the same places as in Argo.

## Run the tests

```
swift test --package-path core/Packages/ArgoCore
```

Swift 6.2 or newer (swift.org has the Windows installer). CI runs this on Windows and Linux
(`.github/workflows/core-windows.yml`).

## Update from a newer Argo

```
core/sync-from-argo.sh /path/to/argo-browser
```

The Argo checkout is only read. If the patch no longer applies, make the new files build again by hand, then
`core/sync-from-argo.sh --record /path/to/argo-browser` rewrites the patch.

## What the patch changes

- `import CoreGraphics` becomes conditional. Foundation off Apple platforms already has CGFloat, CGPoint, CGSize
  and CGRect; `PortableGeometry.swift` adds the few members of CGVector and CGAffineTransform ArgoCore uses.
- `PortableFoundation.swift` adds an English RelativeDateTimeFormatter ("5 minutes ago"), which Foundation lacks
  off Apple platforms.
- `IPAddressText` reads IP addresses as inet_pton and inet_aton do, for Windows, whose C library lacks inet_aton
  (`SiteIcon`, `MobileLoadFailure`); elsewhere the C functions stay, and `IPAddressTextTests` checks the two agree.
  `JSONBoolean` tells JSON booleans from numbers without CoreFoundation, which Windows' Swift doesn't have.
- Small rewrites with the same result: a byte search in place of `memmem` (`CommandBarScore`), JSON equality in
  place of `isEqual` (`SettingsMerge`), a link pattern in place of NSDataDetector (`CalendarPreview`), and
  imports of FoundationNetworking, FoundationXML and CoreFoundation where those types live.
- Speak's rules (`ArgoSpeakRules`) split a spoken correction's sentence at its full stops, question and exclamation
  marks where Foundation can't enumerate sentences; its tests run on Windows too.
- Files that need an Apple-only API compile only on Apple platforms (`#if canImport(Darwin) // apple-only file`).
  None of them is in spaces, settings, ranking, blocking or privacy:
  - share links that compress with Foundation's zlib: `EaselShareLink`, `FolderShareLink`, `SharedBoost`
    (to bring back: zlib through a small C module);
  - page passages, which split text by sentences: `ArgoPagePassages`;
  - Mac process and pipe plumbing: `LiveFolderPluginProcess`, `LiveFolderPluginArchive`, `DevToolsPipeDescriptors`;
  - `LibraryGlyphMotion` (CGPath) and the iPhone's `MobileShareInbox`.
- Tests: the tests of those files go with them, and so do two that read the iPhone app's files. Three tests that
  run page JavaScript through JavaScriptCore run only on Apple platforms; the scripts get checked in the Windows
  browser instead. Three tests record a known difference off Apple platforms (`withKnownIssue`), so they still
  run and say so:
  - `ChromiumLocaleTests.followsMacOS`: no real `Bundle.preferredLocalizations`. Windows should choose Chromium's
    language from the system's preferred languages in the shell.
  - `WindowCoverageTests.pageHostWindowInFrontIsTheWindowsOwn`: reads macOS's window list.
  - `ArcThemeImportTests.vibrantLightGradient`: one number from Arc's JSON reads one bit (1 ulp) off; the test
    accepts exactly that.

## Results

Windows (GitHub's windows-latest): the build needs `-j 1`; with parallel compile jobs it stops with a bare
`fatalError` and no message. `core/.gitattributes` keeps files' line endings as Argo has them, because several tests
compare saved files byte for byte. `FavoritesLayout.columns` spells out one closure that Swift 6.3 timed out on.


Linux, Swift 6.2: 2,683 tests in 475 suites pass, 16 known issues in the 3 tests above.

## Next

1. Move what the Mac app still decides itself into a package beside ArgoCore: the sidebar's tree edits
   (`SidebarStore`), the command bar's `SuggestionEngine` and the key-binding table.
2. Give the shell more of ArgoCore through `ArgoCoreC` (below): the sidebar saved as Argo's `sidebar.json`, then
   the command bar's ranking, the blocker and the privacy rules.

## How the shell uses ArgoCore

`core/Packages/ArgoCoreC` builds ArgoCore into a library with a plain C interface (`include/argo_core.h`):
ArgoCoreC.dll on Windows. With `-DARGO_SWIFT_CORE=ON`, CMake builds it and copies it, with the Swift runtime's DLLs,
beside argo.exe. `src/core/argocore.cc` loads it at run time in the browser process only (never in the sandboxed
helpers), and the shell asks it what Enter in the address bar opens (with the search engine in `settings.json`) and
which tab shows after one closes. Without the library, the same calls fall back to the C++ rules in `src/core`, and
`tests/argocore_tests.cc` checks that the two agree. An installed (release) Argo loads only the ArgoCoreC beside it.
The Swift runtime needs the Visual C++ runtime, so CMake copies it too, from the compiler's redistributable folder
(`InstallRequiredSystemLibraries`); `scripts/check-dependencies.ps1` fails the Windows build if any file beside argo.exe
needs a Visual C++ DLL that isn't shipped with it. Argo logs `argocore: ...` at start, and the Windows build's website check fails if a shipped ArgoCoreC didn't load.

With ArgoCore, the window's tabs live in `sidebar.json` in the data folder, in the Mac's own format: they are the
first space's Today tabs (`TodayTabs.swift`). Opening, closing, navigating or a new title rewrites the file (through a
`.tmp` file, then a rename); closing the window leaves it as it was, so the next launch reopens those tabs. Pinned
tabs, favorites, folders and other spaces in the file are kept as they are. A page given at launch opens as a new tab
after them, and the start page only when there is nothing else. Without the library nothing is saved. The website
check's `restored` run starts Argo again on the typed run's data and expects example.com back.

The address field is the command bar. As you type, ArgoCore ranks the rows the way the Mac app's SuggestionEngine does
(`CommandBar.swift`): the window's other tabs, `history.json` and popular sites, one row per page with an open tab
standing for its page, and the site completion (the address typed most on a site, else the best row's host) selected
in the field. Up and Down choose a row, Enter opens it, Escape closes the rows. `history.json` is the Mac's format:
each page that loads adds a visit, and an address entered or a visited page picked adds to its typed count, so the
next time its site's first letters complete to it. The website check's `completed` run types "exam" on a history that has
example.com and expects example.com to open.

The bar also lists the commands the text names, scored as the Mac scores them (a name's start, a word's start, a
trigger, anywhere in the name; two letters at least), with the Mac's names and triggers for the ones Windows has: New
Tab, New Space, Close Tab, Duplicate Tab, Clear Today, Copy URL, Print, Refresh the Page, Force Refresh the Page, the
zooms, View Source and Developer Tools. A command the text names leads, above what was typed. The window shows one
space's Today tabs (the first space's at launch): "Switch to" another space saves these and shows that space's,
"Move Tab to" adds the shown tab to the end of another space's Today tabs, and New Space… adds one after the others
("Space 2") and opens the space editor. Clear Today sends the tabs to the archive. The website check's
`spaces` run types "new spa", Enter, a name and example.com, and `switched` starts again on its data and switches to
that space, whose example.com tab must load.

The space editor names a space, as the Mac's does (`SpaceEditorView`; on Windows its name, icon, colour, search engine and
profile): New Space…, Edit Space… and the space's name over its tabs open it in the
sidebar, Enter or Save keeps the name (trimmed, at most the Mac's length, "Space" for none) and Escape or Cancel leaves
it. The icon field takes an emoji (its first character; empty takes the emoji away, but a symbol or picture set on the
Mac stays), and the nine colours are Arc's bright swatches: one gives the space the theme a new space gets from it
(`Spaces.styling`). The sidebar takes the theme's light tint and the shown tab's row a lighter one (`Spaces.style`,
from the Mac's palette), and the space's name shows its emoji. The website check's `styled` run types W in the icon
field and expects the sidebar to show it. A space can search with its own engine (Google, DuckDuckGo, Bing or Kagi),
saved as `searchEngine` with the Chromium keyword the Mac writes (`Spaces.engine(of:)`, `settingEngine`): the bar's
"Search This Space With …" commands set it, and while the space is shown the address bar, the bar's search row and its
suggestions use it instead of the settings' engine. The website check's `engined` run picks DuckDuckGo and searches, and
`searched` starts again on its data and expects the same engine. The editor's Profile button goes through Default, the
profiles sidebar.json lists and New profile, which takes a name (`Profiles.setting`, as the Mac's New Profile… does);
the bar's New Profile for This Space… opens it there. A space's pages load in its profile's own engine context, with its
own cookies and site storage in the Mac's folder name (`Profile <id>`, `BrowserProfile.directoryName`) under Argo's
engine folder, and when the profile changes the pages open again in the new one. Settings ▸ Tabs ▸ "Share Favorites across Spaces with
the same profile" (`sharedFavorites`, off by default) is a bar command on Windows, which has no settings window: on,
sidebar.json is shaped as the Mac shapes it (`FavoritesSharing.share`, `profileFavorites`), each profile's spaces
showing one list; off, each space gets its own again, the first the favorites and the others copies (`unshare`). As on
the Mac this is redone at launch, when a space is added and when a space's profile changes (`SharedFavorites.swift`,
ABI 23), and a space coming back into view reads its favorites again, keeping the pages of those still listed. The
website check's `shared` run favorites a page in the first space, shares, then switches to Work and expects it there. The website check's `profiled` run makes a profile called Work and loads a
page in it. Besides an emoji, the icon can be a symbol or a picture, as on the Mac (`SpaceIcons`). The Mac's symbols
are SF Symbols, which only Apple's systems draw, so Windows shows each with the nearest glyph of its own icon font
(Segoe Fluent Icons, or Segoe MDL2 Assets on Windows 10); the editor offers the 24 first of those, and a symbol without
a glyph shows no icon. Choose picture… takes a PNG within the Mac's size (`Space.maxIconImageBytes`), kept in
`iconImage` and drawn 16 points wide. The website checks `symbol-shown` and `picture-shown` start on the typed run's data with
a symbol, then a picture, written in and expect the sidebar to show them. Delete
Space… asks first with the Mac's words, then sends every tab the space held to the archive (reason `spaceDeleted`),
removes it from sidebar.json with all it held (`Spaces.deleting`, keeping favorites another space shares) and shows
the next space; the only space stays. The website check's `spaces` run names the new space Work, and `switched` types
"work" to switch to it.

Favorites and pinned tabs sit above Today as on the Mac (`SidebarTabs.swift`): the sidebar lists favorites, then the
space's pinned tabs, a hairline, then Today, from sidebar.json's three containers. Pin/Unpin Tab moves the shown tab to
the end of the pinned tabs (keeping its page as its home, `makeCurrentPageHome`) or to the top of Today, and Add to
Favorites moves it to the favorites or back. At launch favorites and pinned tabs wait without a page until they're
shown; closing one closes its page but keeps it, and only Today tabs go to the archive or with Clear Today. The
website check's `pinned` run types example.com, then "pin" in the bar, and `kept` starts again on its data and must
list the pinned tab without loading it.

Folders hold favorites and pinned tabs as on the Mac (`SidebarTabs.swift` reads and writes sidebar.json's plain
folders, nested, a folder before what it holds; live folders and Today's groups stay as they are). A folder's row opens
and closes it, and a closed folder keeps only the shown tab in sight. New Folder… adds one at the end of the pinned
tabs and opens the editor to name it, Rename Folder… names the shown tab's folder (or the last one), and the bar's
"Move Tab to" lists the space's folders beside the other spaces. Which folders are open is kept as the Mac keeps it, in
windows.json's `expandedFolders` (`FolderState.swift`; Windows writes that key only): a folder is open only while
listed, and a new one starts open. The website check's `foldered` run makes a folder named Recipes and moves example.com into it,
and `folders` starts again on its data and must find the folder, still open.

Closed tabs go to the archive as on the Mac (`Archive.swift`): Close Tab and Clear Today put the page in the data
folder's `archive.json`, in the Mac's format (`ArchivedItem`, newest first, at most `ArchiveLimit.kept`), keeping its
sidebar.json item id and space; start pages aren't kept. Restore Last Closed Tab (Ctrl+Shift+T, and the command bar's
command of that name) opens the newest again in a new tab, and the bar lists archived tabs the text names, scored as
the Mac scores them, as "Restore" rows. Today tabs left unused go to the archive as on the Mac (`AutoArchivePass.swift`, on `AutoArchive.due`): each space by
its profile's "Archive tabs after" in settings.json (12 hours unless changed, or never), counted from when the tab was
last shown (`timeLastActiveAt`, which Windows now writes) or made; the shown tab, favorites, pinned tabs and what
folders hold stay. The pass runs at launch before any tab loads, then every ten minutes, over every space, with reason
`auto`. Once someone is at the window (it is active), the sidebar's foot says "Auto archived 3 tabs" for a few seconds,
the count adding up over passes until then (`AutoArchiveNotice`). The website check's `archived` run starts on the typed run's data with its
dates set back and expects the tab archived at launch and the notice for it. The
website check's `reopened` run starts with example.com in archive.json, presses Ctrl+Shift+T and expects it to load.

Find in page is the Mac's find bar (`FindBarView`, the `find`, `findNext` and `findPrevious` key actions): Ctrl+F (and
the bar's Find… command) opens it over the page's top right corner at the Mac's size and inset, it finds while typing
and always as a follow-up find, so the count reads "1/3" rather than "0/3", Enter and Shift+Enter go forward and back,
Esc closes it and clears the highlights, and the bar follows the page in front. Windows adds F3 and Shift+F3 beside
Ctrl+G and Ctrl+Shift+G. The count's words are in `src/core/find.h`. The website check's `found` run opens example.com,
presses F3, types "domain" and expects a match.
Zoom is the Mac's (`zoomIn`, `zoomOut`, `resetZoom` and `MainWindowController.zoom(by:)`): half a Chromium zoom level a
step, 0 for actual size, by Ctrl+=, Ctrl++, Ctrl+-, Ctrl+0 (and the number pad's) or the bar's commands, kept within
Chromium's 25% to 500% (`src/core/zoom.h`). Chromium keeps the level for the site in the space's profile, as it does on the
Mac. The website check's `zoomed` run zooms example.com in from the bar, and `zoom-kept` starts again on its data and
expects example.com at 110%.
Downloads are the Mac's (`DownloadFileName`, `DownloadList`, `DownloadRow`, `DownloadHistory`): each goes to the
person's Downloads folder (Windows' known folder) under a name with " (1)" before its extension while the name is
taken, without the characters Windows refuses in a name (`src/core/downloads.h`), without asking where. Finished ones
are kept in downloads.json in the Mac's format (newest last, at most 200, with the profile's Chromium folder;
`Downloads.swift`, ABI 22). The list at the sidebar's foot is the Mac's tray: the newest five rows, oldest first,
finished files still on disk with how long ago they finished, then what is still running with its progress and speed,
or failed or cancelled. It opens when a download starts, and with View Downloads… (the Mac's ⇧⌘J, and Ctrl+J). A name
opens its file, Show shows it in File Explorer, the cross cancels a running download or takes an ended
one away. Not on Windows yet: Pause and Resume, Move to Trash, asking where to save, and Library ▸ Downloads. The
website check's `downloaded` run opens a page on this PC that downloads a small file and expects it finished and kept.

The search engine's own suggestions fill the bar up to its five rows, as on the Mac (`SearchSuggestions.swift`):
the shell asks the engine's suggest endpoint (`SearchEngine.suggestURL`) for each keystroke, without cookies, and a
newer keystroke cancels the older request. ArgoCore reads the answer (Google's site suggestions become site rows, its
calculator answers are dropped), keeps the last answer on screen while the next loads, and lists them after what was
typed and above rows that only matched scattered letters. The row chosen stays chosen when they arrive. settings.json's
`searchSuggestions` (on by default) turns them off, and they're forgotten when the bar closes. The website check's
`suggested` run types "argo ship", waits, and opens the second row, which must be a suggestion.

Settings ▸ Privacy ▸ "Block third-party ads and trackers" works as on the Mac (`Blocker.swift`): Argo's own lists
(`core/resources/blocklist`: domains.txt from AdAway and Anudeep's list, see NOTICE.txt, and Argo's filters.txt)
ship in a `blocklist` folder beside argo.exe. `src/shell/request_filter.cc` asks ArgoCore before each request leaves
(CEF's OnBeforeResourceLoad), so a blocked request makes no DNS lookup and no connection: a listed domain unless the
request is first-party, and Argo's filters for loaders that change domains. A page's own document is never blocked;
the settings switch and `pausedFilterHosts` turn it off. What it stopped is counted by type only and logged when the
window closes; addresses are never kept. The website check's `blocked` run opens a page that loads a doubleclick.net
script and expects it stopped.

The downloaded lists work as on the Mac too (`BlockLists.swift`, `src/shell/block_lists.cc`): the lists switched
on in settings.json's `customBlocklists` (EasyList, EasyPrivacy and uBlock's filters, quick fixes and unbreak by
default) are fetched from their publishers without cookies, kept in the data folder's `Blocklists` folder in the
Mac's format (`CachedBlocklist`, named by `CustomBlocklist.cacheFileName`, so a Mac data folder's copies load), and
fetched again once a day old at launch or a week while Argo runs (`CustomBlocklist.isDue`, checked every six hours).
Their request rules and domains join Argo's own, and each keeps its own switch when "Block ads and trackers" is off.
Reading them takes a few seconds, so launch blocks with Argo's own lists and the kept copies follow from a file
thread; the blocker is swapped whole under a lock. The website check's `listed` run switches on EasyList and opens a
page that keeps asking for /pagead/conversion.js, which only EasyList lists, and expects it stopped.

The lists' hiding rules and scriptlets reach the page itself, as the Mac's page filter does (`PageFilterControl`):
`argo_core_page_filter` answers, for a page's address, the lists' hiding rules for its host (`DesktopHidingRules`,
simple selectors only) as a stylesheet to adopt and their scriptlets (`ScriptletRules`, the DOM, cookie and storage
kinds). The shell adds it through DevTools' `Page.addScriptToEvaluateOnNewDocument` in Argo's own isolated world as
each page starts loading, replacing the page before's, and again on every open page once a list is fetched. It runs
only in the top frame of a document on that host, and paused sites are left alone. The website check's `hidden` run
switches on EasyList, opens example.com, and has the page add an element EasyList hides (`.ad_banner`) and read its
display into its title: "none".

Settings ▸ Privacy ▸ "Always use secure connections" (on by default) is Chrome's HTTPS-Only Mode, as on the Mac:
the shell sets the engine's `https_only_mode_enabled` from settings.json's `httpsOnly` at launch
(`argo_core_settings_privacy`), so pages load over HTTPS, a public site without it gets Chrome's warning first, and
local-network addresses load as they are. The website check's `secure` run opens http://example.com/ and expects
https://example.com/.

Settings ▸ Privacy ▸ "Block cookie banners" (off by default) hides the consent banners the Mac hides (ArgoCore's
`CookieBanners`), the same way: a stylesheet each document adopts from Argo's own isolated world, never the page's
(`argo_core_cookie_banner_script`, run through DevTools' `Page.addScriptToEvaluateOnNewDocument` with `worldName`).
Paused sites are left alone. The website check's `banners` run turns it on and opens a page with a OneTrust banner,
which reads the banner's display into its title: "none".

The Mac's numbered and stepping shortcuts decide in ArgoCore too (`Shortcuts.swift`, `argo_core_shortcut_target`):
Go to Tab 1–8 counts the space's tabs in the sidebar's order and 9 is the last, as `ItemTable.numberedTab` does
(a test checks the two agree on a space with favorites, a folder, pinned tabs and Today); Go to Space N is the Nth
space; Next and Previous Space wrap (`WheelSpaceSwitch.menuTarget`, with no Library on Windows). Windows keys:
Ctrl+1–9 for ⌘1–9, Alt+1–9 for ⌃1–9 (Ctrl is taken, and Ctrl+Alt is AltGr), Ctrl+Alt+Right and Left for ⌥⌘→ and
⌥⌘←, Ctrl+Shift+C for Copy URL. The website check's `numbered` and `stepped` runs press Ctrl+1 and Ctrl+Alt+Right.

Hide Sidebar (the Mac's ⌘S, Ctrl+S here, and the bar's command) is kept where the Mac keeps it for new windows,
windows.json's `sidebarVisibleInNewWindows` (`SidebarShown`, `argo_core_windows_sidebar_shown`), so Argo opens the way
it was left. The Mac shows the command bar over the page while its sidebar is hidden; Windows' bar lives in the sidebar,
so the sidebar shows while the address field, the space editor or the downloads list is in use and hides again after.
The website check's `sidebar` and `sidebar-kept` runs hide it from the bar and expect the next launch to keep it hidden.

View History (the Mac's ⌘Y, `HistoryPage.action`, so the bar's command has the Mac's id and words) opens Chromium's
History page on the Mac. Windows' engine keeps no history Argo can show there, so Windows builds a page of its own from
history.json (`HistoryList`, `argo_core_history_list`: pages visited, not only typed, the latest first, at most 1,000),
built into the app as a data: address like the start page (`HistoryPageUrl`), grouped by day in the PC's time with a
field that narrows it. Like the start page it is never saved, archived or shown in the address bar. The website
check's `history` run presses Ctrl+Y and expects the page to list example.com.

Clear History… follows what the Mac's Clear Browsing Data takes from Argo (`BrowsingDataClear`): the Mac opens Chrome's
dialog and, when it deletes history, takes the pages last visited in its time out of history.json and the tabs closed
in it out of the archive. Windows asks for the time itself, in the space panel (Chrome's periods by their numbers,
`HistoryClear.choices`), and clears the same two (`argo_core_clear_history`). It doesn't clear the engine's cookies or
cache. The website check's `cleared` run opens example.com, clears the last hour and expects that visit gone.

Rename Tab… names the tab as the Mac's rename does (`SidebarStore.rename`): the item's own `title` in sidebar.json,
trimmed, none when nothing is left, shown in place of the page's title and kept while the page changes or the tab moves.
`argo_core_sidebar_tabs` and `set_tabs` carry it as an eighth field (ABI 28). The Mac renames in place on the row;
Windows names it in the space panel, opened from the bar. The website check's `renamed` run names example.com's tab
Docs.

Mute / Unmute Tab keeps `TabData.muted` in sidebar.json, as the Mac's `SidebarStore.setMuted` does, carried as a ninth
field of the sidebar tab lines (ABI 29). The engine mutes the page (`SetAudioMuted`) at once and each time the tab's page
is created again. The Mac's row shows a speaker for any tab playing sound; Windows shows only the muted mark, which
unmutes when pressed. The website check's `muted` run mutes example.com from the bar and expects the engine to say so.

Clear Cache and Refresh and Clear Cookies and Refresh are the Mac's `clearSiteDataAndReload` (SiteData.swift): DevTools'
`Network.clearBrowserCache`, or `Storage.clearDataForOrigin` with `storageTypes: cookies` for the page's origin
(`OriginOf`: scheme, host and a given port), then a reload once the engine answers. The bar lists them as the Mac's does
(ABI 30). The website check's `cookies` run clears example.com's cookies from the bar and expects the reload.

View Archive… shows the Mac's Library archive as a page of Argo's own, built like the history page from archive.json
(`Archive.list`, `argo_core_archive_list`: tabs, newest first, by when they were archived) and never saved or archived
itself. A tab opened from it comes back out of the archive (`RestoreArchived`), as a restore from the Library does.
Clear Archive empties it, as `SidebarStore.clearArchive` does (`argo_core_archive_clear`, ABI 31). The website check's
`archived` run opens the page on an archive with example.com and expects it listed.

Paste and Go is the Mac's ⌥⌘V (`PasteAndGo`, #610 there), Ctrl+Alt+V on Windows, and the bar's command of that name with
the Mac's triggers. `argo_core_paste_and_go` (ABI 32) answers paste, address, search or nothing; the C++ stand-in reads
the clipboard on one line the same way (`PasteLine`). Where the Mac asks Chromium whether a page's field has the keys,
Windows asks the page (DevTools `Runtime.evaluate` on `document.activeElement`, a frame counting as typing), and pastes
when it can't tell. AltGr+V, which types a character on some keyboards, is left alone. The website check's `pasted` and
`paste-bar` runs use `ARGO_TEST_CLIPBOARD`, read only while checking, in place of the PC's clipboard.

Copy URL as Markdown is the Mac's ⌥⇧⌘C (`copyURLMarkdown` in AppDelegate), Ctrl+Alt+Shift+C on Windows, and the bar's
command with the Mac's "markdown" trigger: `[displayTitle](CleanURL.withoutTrackers(url))`, where `displayTitle` is the
tab's own name, else its page's title, else the host (`argo_core_markdown_link`, ABI 33). The Mac's "Copied URL as
Markdown" toast has no Windows counterpart yet. The website check's `markdown` run presses the keys on example.com and
expects the link in the log.

The shield for sites the person doesn't know yet is ArgoCore's `SiteShield` (ArgoCoreC's `SiteShieldLog`, ABI 46). The
visit log is `site-visits.json`, the Mac's file and format, recorded with each history visit of a normal window,
seeded from history.json on the first launch with it (`SiteShield.seeded`) and forgetting with Clear History (the
range's `forgetting`). Pinned tabs and favorites of every space (sidebar.json) and `siteShieldOffSites` (settings.json)
open their sites; there is no global switch, as on the Mac. The engine side follows the Mac's `cra::ApplyShield`:
every profile Argo makes keeps Chromium's JavaScript JIT setting (`javascript-jit`, so no WebAssembly in a jitless
process) and the USB, HID and serial guards blocked by default. CEF can't clear a setting type's exceptions, so the
shell sets them navigation by navigation (`CefRequestHandler::OnBeforeBrowse`, every frame): an open site gets the
JIT allowed for its site and the guards back to asking for its origin, and a site that no longer opens goes back to
the default. WebGPU goes from a shielded site's process, as the Mac's engine patch means it to: the patch adds
`--disable-blink-features=WebGPU` to a renderer started with `--jitless`, but Chromium 156 no longer has that Blink
feature (WebGPU shipped, and `runtime_enabled_features.json5` lists only its sub-features), so on Windows the renderer
itself takes `navigator.gpu` out of each world as it's made (`HelperApp::OnContextCreated` in a renderer whose
`--js-flags` say `--jitless`; `RendererIsJitless` and `NoWebGpuScript` in the C++ core). A worker's own
`navigator.gpu` stays, since CEF gives no hook into worker contexts. Not on Windows: the site's own process,
which the Mac's engine patch does (Chromium's site isolation already gives each site its own process on Windows), and
Stronghold. The bar's Extra Protection on This
Site (`siteShieldSite`, the Mac's site menu row) turns the site off or on again; a page already open takes the change
when it next loads. The website check's `shield`, `shield-familiar` and `shield-off` runs read the engine's JIT
setting back for example.com, and the page's own WebAssembly and WebGPU (`check: page powers`).

Duplicate Tab follows the Mac's `SidebarStore.duplicateTab` (Arc's Duplicate, #600): the copy goes right after the tab
in the same list and folder, so a pinned tab's copy is pinned; a split pane's goes right after its split, not into it;
a favorite's copy is a Today tab where new tabs go (`DuplicatePlaceFor` in the C++ core). It stays in the background
and, never shown, isn't among Ctrl+Tab's recent tabs; a pinned copy loads when it's first shown, as pinned tabs do.
Reveal Tab in Sidebar is the Mac's `revealTab` (⌃Space), on Windows the bar's command with the Mac's "reveal" and
"find tab" triggers (Alt+Space is Windows' window menu): the shown tab's folders open and stay open (windows.json), a
hidden sidebar comes back as Hide Sidebar would bring it, and the tab's row (a pane's split row) takes the focus, which
scrolls the list to it. Windows has no collapsible pinned section yet. The website check's `duplicated` and `revealed`
runs expect both in the log.

Copy URL as Quote is the Mac's ⌃⇧⌘C (`copyURLQuote`, `PageCommands.copyURLAsQuote`), on Windows the bar's command
with the Mac's "quote" and "highlight" triggers; its keys would be Ctrl+Alt+Shift+C, which Copy URL as Markdown already
has. The shell asks the page for `getSelection().toString()` as the Mac does and ArgoCore's `CleanURL.quote` writes the
text (`argo_core_quote_link`, ABI 45): the words on one line in curly quotes, then the address without trackers and
with a text fragment, the first and last five words of a longer selection. The Mac's toasts ("Copied URL as Quote",
"Select Text to Copy as a Quote") show at the sidebar's foot. The C++ stand-in `QuoteLinkFor` writes the same without
removing trackers. The website check's `quote` run selects a local page's text and expects the fragment in the log.

Settings… is the Mac's ⌘, (Ctrl+, on Windows, and the bar's command with its triggers). Windows has no settings window:
it is a page of Argo's own in a tab, like the history page, with the settings Windows applies in the Mac's sections and
words (`SettingsPage`, `argo_core_settings_page` and `argo_core_settings_set`, ABI 34): the search engine, search
suggestions, Block ads and trackers (the Mac's `blocksAdsAndTrackers`, which also switches the default lists), Block cookie
banners, Always use secure connections, Share Favorites across Spaces and Clear browsing data. A change writes only the
keys it changed, so keys from a newer Argo stay. The page tells Argo of a change through its own fragment
(`#argo:<token>:<n>:<key>=<value>`), with a token made for each window, so no other address can change a setting. Cookie
banners apply to pages opened after the change (the Mac reloads its pages). The website check's `settings` and
`settings-switch` runs change the engine and a switch with the keyboard and expect them saved.

More than one window: New Window (⌘N, Ctrl+N) and Close Window (⇧⌘W, Ctrl+Shift+W), which Windows also lists in the bar as
it has no menu bar (ABI 35). The Mac lets two windows show one space and its tabs; Windows' tabs are pages each window
holds, so a space shows in one window at a time (`FreeSpace`): New Window opens on the first space no window shows, or on
a new space when every one is shown, where the Mac opens the last window's space. Switching to a space another window
shows brings that window forward; a space another window only keeps parked moves over, its pages there closing. Moving
a tab to a space another window shows opens it there. With shared favorites, each save has the other windows show the
list again, so none writes an older one over it. New windows go down and right of the one in front (`CascadedSpot`).
The website check's `windows` run presses Ctrl+N and expects the new window's space in the log.

Every window comes back at launch, as the Mac reopens windows.json's `windows` (WindowPrefs, one WindowSession each) while
Settings ▸ Advanced ▸ "When opening Argo, restore windows from previous session" is on (`restoreWindows`, on by default,
now on the settings page; off, one window comes back as `keepOnlyActiveWindow` leaves it). Each window opens on the
space it showed, where it was, with its sidebar shown or hidden (`WindowSessions`, `argo_core_windows_restore` and
`argo_core_windows_set_open`, ABI 36). The Mac's frame is AppKit's, "{{x, y}, {w, h}}" with y up from the bottom of the
main display; Windows turns it over with the main display's height, so one windows.json reads the same on both. A space
shows in one window at a time on Windows, so a window whose space an earlier one took gets the first free space, or
stays closed. A maximized window is kept as Windows' own `maximized` key, which the Mac leaves alone, with the frame it
had before; a window whose frame is no longer on a screen opens in the middle (`FrameShows`). The window used last is
first in the file and opens in front, with the page Argo was given. Closing a window on its own takes it out of the
list unless it's the last; the bar's Quit (the Mac's Quit Argo, ⌘Q) closes every window and keeps them all. The website
check's `windows-kept` run starts Argo again on the `windows` run's data and expects both windows back.

Split View is the Mac's (Arc's): Add Split View (⌃⇧=, Alt+Shift+= on Windows since Ctrl+Shift+= is Zoom In), Close this
Split Pane (⌃⇧-, Alt+Shift+-), Separate Page from Split View and Flip Split View Orientation, in the bar with the Mac's
triggers (ABI 37). A split is the Mac's split item in Today, its panes its children (`SidebarTabs` reads and writes it as a
`split` entry before its panes, keeping the item, its orientation, its focused pane and the Mac's pane widths), and a
split left with one pane goes, the pane taking its place (`collapseSplitIfNeeded`). Add Split View opens the new pane on the
start page after the one in front, with the address field ready, as Arc's empty pane; on a favorite or pinned tab the
split is made in Today from a copy of its page, as the Mac's `createSplit` does. A split holds four panes, or eight with
`splitMorePanes` (`SplitPaneLimit`). Panes share the page side equally with the Mac's 10 pt gap: dragging a divider and
Expand Current Split aren't on Windows yet, so the widths the Mac stored are kept but not shown. Clicking in a pane gives it
the keys (CefFocusHandler) and the address field. A start page pane isn't saved, so a split is written only while two of
its panes have pages. Favorites' and pinned splits (the Mac makes them by dropping a tab on a pinned one) stay in the file
as they are and aren't shown on Windows yet. The website check's `split` run adds a pane beside example.com and opens
example.org in it; `split-kept` expects the split back at the next launch.

Import Bookmarks… is the bookmarks part of the Mac's Import Browser Data… for the Chromium browsers there are on Windows
(Chrome, Brave, Edge, Opera, Opera GX, Vivaldi, Chromium, in the Mac's order; ABI 38). As the Mac's `ChromiumImporter`
plans it and `SidebarStore.apply` adds it, each profile that holds bookmarks (Bookmarks, and AccountBookmarks for a
Google account without Sync) becomes a new space named for the browser, "Chrome · Work" when there are several, a taken
name numbered ("Chrome 2"), with 🌐: its bookmarks bar as pinned tabs and folders, its other and synced bookmarks in an
"Other Bookmarks" folder, folders closed, each bookmark's name the tab's own and its date the tab's (`BookmarksImport`,
`argo_core_import_sources`, `argo_core_import_profiles`, `argo_core_import_bookmarks`). What `ImportedAddress` leaves out
stays behind, and a folder left empty with it. The shell finds the browsers' folders under %LOCALAPPDATA% and %APPDATA%,
asks which browser in the sidebar (pressed through, as Clear History's time), and shows the first new space. Not yet on
Windows: the Mac's open tabs (Sessions), favicons, history, passwords, the skipped list, and Firefox and other formats.
The website check's `imported` run gives Argo a Chrome profile of its own (`ARGO_TEST_LOCALAPPDATA`, read only while
checking) and expects its bookmark to come over.

Picture in Picture and Pause All Media are the Mac's View ▸ Picture in Picture and the bar's Pause All Media, in the bar
with the Mac's triggers (ABI 39). Picture in Picture runs the Mac's own expression for a Chromium page and the user's ask
(`PictureInPictureRequest.script(engine: .chromium, automatic: false, request: true)`) through Runtime.evaluate as a user
gesture, and logs the Mac's line for an answer that opened nothing. The Mac's engine then asks every frame for a player in
an iframe; CEF has no such request, so that step isn't on Windows. Pause All Media asks every loaded page of every window,
parked spaces included, never waking an unloaded favorite: the Mac's engine pauses the media session and then each frame
(Cra.pauseMedia); CEF has neither the session nor frames' isolated worlds, so each page runs the Mac's frame script in its
main world, reaching open shadow roots and same-origin frames, and answers [paused, resisted]. The outcome and the toast
are `MediaPause.outcome` and `Report.toast` ("Paused 2 Tabs"), shown at the sidebar's foot where the auto-archive notice
shows; the Mac's one-second check for sound afterwards and its Show button aren't on Windows yet. The website check's
`pip` and `paused` runs play a canvas's stream in a muted video on a page on this PC and run each command from the bar.

Save Page As is the Mac's ⇧⌘S (`PageCommands.savePageAs`), Ctrl+Shift+S on Windows and the bar's command with the Mac's
triggers (ABI 40). The dialog suggests the page's title as an `.mhtml` name in the Downloads folder (`SavePage.fileName`:
the Mac takes out "/" and ":", and Windows' names can't hold \ * ? " < > |, control characters or a trailing dot or space
either). The Mac's dialog has a format menu; CEF's save dialog can't say which filter was picked, so the name decides
(`SavePage.singleFile`): `.html` or `.htm` saves the page's HTML (Runtime.evaluate), anything else the whole page as MHTML
(Page.captureSnapshot), as the Mac sends them. The Mac's "Page Saved" and "Couldn’t Save the Page" toasts show at the
sidebar's foot. The website check's `saved` run presses the keys on example.com with `ARGO_TEST_SAVE_FOLDER` (read only
while checking) in place of the dialog, and expects the MHTML file there.

Collapse All Folders and Expand All Folders are the Mac's bar commands with its triggers (`collapseAllFolders`,
`expandAllFolders`): every folder of the shown space's pinned tabs, at every level, closes or opens, as
`SidebarStore.setAllFoldersExpanded` walks the pinned and Today containers (Windows has no folders in Today, and
favorites' folders stay as they are), and windows.json's `expandedFolders` keeps it once. The website check's `collapsed`
run closes the `foldered` run's Recipes folder and `folders-closed` expects it closed at the next launch.

New Incognito Window is the Mac's ⇧⌘N (`newIncognitoWindow`, triggers "incognito" and "private"), Ctrl+Shift+N on
Windows (ABI 41). As the Mac's `WindowSession.isIncognito`, the window shows a space of its own and saves nothing:
`SaveTabs`, the archive, history.json's visits, titles and typed counts and downloads.json are skipped for it, and
windows.json never has it (`WindowPrefs.withoutIncognito`), not even as the last window. Its pages load in one
CefRequestContext without a cache path, which Chromium keeps in memory; every incognito window shares it, as the Mac's
off-the-record profile, and it's let go when the last one closes. HTTPS-Only Mode is set on it as on the profiles'.
`IncognitoWindow.allows` (`argo_core_incognito_allows`) leaves out the bar's commands that edit or switch spaces, keep a
tab in the sidebar (pins, favorites, folders, splits), bring a closed tab back or import into a new space, and the shell
lists no closed tabs in its bar; the Mac's `isStandalone` likewise has no space switching. Its look is dark, as the
Mac's `SpaceTheme.incognito` (near-black, violet) is in its dark appearance, while every space is light on Windows
(ABI 42, `IncognitoWindow.look`): the sidebar a third of the way between the theme's two colours (#1B1922), the shown
tab's row its second colour lifted toward white, light text that keeps WCAG AA contrast over both, and a lighter
hairline. The shell sets them on the incognito window's sidebar rows and, as its theme colours, on its text fields,
with "Incognito" where a space's name goes and in the window's title. Not yet: extensions' incognito switch, and its start page's own words. The bar's history rows still list the person's history there, which
stays on this PC. The website check's `incognito` run opens example.org in an incognito window and expects history.json,
sidebar.json, windows.json and archive.json to have nothing of it.

Next Recent Tab and Previous Recent Tab are the Mac's ⌃Tab and ⌃⇧Tab, Ctrl+Tab and Ctrl+Shift+Tab on Windows (ABI 43,
`RecentTabs.target`, `argo_core_recent_tab`). The order is the Mac switcher's (`RecentTabOrder`): the tab on screen,
then the others by when each was last shown, a split as one card that opens its newest pane, a tab never shown left
out, and a pinned tab or favorite only while its page is loaded (`listsPane`). With Ctrl held, the press opens the
Mac's tab switcher (ABI 80, `WindowsTabSwitcher`, `argo_core_switcher_cards` / `argo_core_switcher_key`): up to five
cards in that order, on the next one (Ctrl+Shift+Tab: the last); Tab, Shift+Tab, Ctrl+`, Left and Right move, wrapping;
letting go of Ctrl, Enter or a click switches, Escape cancels (Ctrl+Escape is also Windows' Start). The panel waits
0.15 s, as Arc's, so a quick tap switches without it: Next goes to the tab shown before this one (a second press comes
back) and Previous to the one shown longest ago. Windows reads Ctrl's release and the other keys with
GetAsyncKeyState every 30 ms while it is open. Its cards show titles; the Mac's page pictures are not drawn yet, and
Ctrl+` keeps switching at once over every space. Website checks: `switcher`, `switcher-arrow`. Next Tab and Previous Tab move to the Mac's ⌥⌘↓ and ⌥⌘↑ (Ctrl+Alt+Down and Up) and to
Ctrl+Page Down and Up. The C++ stand-in `RecentTabFor` decides the same; the website check's `recent` run opens
example.org in a new tab and expects Ctrl+Tab to go back to example.com.

Next Recent Tab in All Spaces and its Previous are the Mac's ⌃⌥Tab and ⌃⌥⇧Tab (#467), Ctrl+` and Ctrl+Shift+` on Windows:
Ctrl+Alt+Tab is Windows' own window switcher. The same `RecentTabs.target` runs over every space this window holds, in
the spaces' order, the shown space's tabs and the parked spaces' (a space another window shows isn't parked here, and
one never shown this launch has no tab shown since it opened). A tab in another space switches to that space and shows
it; leaving a space now stamps its shown tab as last shown, so a second press comes back. No ArgoCoreC change. The
website check's `recent-spaces` run goes from example.org to the Work space and back with Ctrl+`.

Lookout, loading a page before the click (ArgoCore's `Lookout`), is ArgoCoreC's `LookoutLinks` (ABI 44). Windows sees
the link under the pointer through Chromium's status text (`CefDisplayHandler::OnStatusMessage`), so a rest is the only
trigger for that part; the press and the bar come below. A rest on a same-site link
(`Lookout.kind`, trigger `.rest`, `untilScript`) waits `untilScriptRestDelay` and adds the page to the page's plan
(`Lookout.Plan`, at most two, one under memory pressure), whose speculation rules the shell puts in the page with the
Mac's script (`Lookout.script`, a random attribute per launch); a link the pointer left goes after `leaveGrace`. Each
prerender_until_script has a prefetch of the same address in an element of its own, so an engine without that kind
still loads the page's HTML ahead and runs none of its code. The conditions are Windows': incognito windows (the Mac's
private space), battery saver (Low Power Mode), a metered connection (`INetworkCostManager`, Low Data Mode), and memory in
use, 90 % as the warning and 97 % as critical (`LookoutLinks.PC.memory`). Settings ▸ Speed ▸ "Load pages before you
click" (`lookout`) turns it off, and the bar's Load Pages Early on This Site (`lookoutSite`, the Mac's site menu row)
turns `lookoutOffHosts` on or off for the shown site. Without ArgoCoreC.dll nothing loads early. The website check's
`lookout` run rests the pointer on a link served by a small server on this PC and expects that server to be asked for
the linked page with `Sec-Purpose: prefetch`; `lookout-off` expects nothing ahead with the switch off.

Lookout's two other triggers are on Windows too (ABI 47). A press: a thread-local mouse hook (`WH_MOUSE` on the UI
thread, where the pages' windows live) sees each plain left button press before the page does, and the link under the
pointer (the status text again) gets `Lookout.kind` with trigger `.press` (`LookoutLinks.press`): a same-site page is
prerendered fully, another site's prefetched, within the page's plan as the rest's are. A press with Ctrl, Shift or Alt
opens elsewhere, so it starts nothing, as on the Mac. The address bar: on a new tab (the start page) with the field in
use, the bar's top row decides as the Mac's `lookoutTopRow` (`LookoutLinks.ahead`): a page from history opened at least
three times loads after 50 ms, a whole address typed (`Lookout.typedAddress`) after `typedPause`, each only where
Lookout's switches and the PC allow. It loads in a hidden, muted page of the space's profile, kept 30 seconds and
dropped a second after the bar closes or offers something else; Enter for the same page gives it to the new tab in
place of the start page, and only then is it recorded in history. The website check's `lookout-press` run clicks the
local server's link and expects the press's prerender in the log; `lookout-typed` types example.org on the start page,
waits and presses Enter, and expects the tab to take the page loaded ahead.

Reset Pinned Tab is the Mac's `resetTab` (Tabs ▸ Reset Pinned Tab, triggers "reset" and "home"), from the bar on
Windows: a pinned tab or favorite (`SidebarStore.isPinned`, in a folder too) goes back to its `savedURL` with its
`homeTitle` when it has one (`TabData.returnHome`; `PinnedHome`, `argo_core_sidebar_pinned_home`, ABI 48). A Today tab
has no home and nothing happens. The website check's `reset` run pins example.com, types example.org in its tab and
expects the reset to load example.com again.

Collapse / Expand Pinned Tabs is the Mac's `collapsePinned` (View menu; a click on the space's name there, which on
Windows opens the space editor, so the bar only), kept as the Mac keeps it in windows.json's `collapsedPinnedSpaces`
(`PinnedSection`, ABI 48) for every window. Collapsed, the space lists only the top-level pinned row of the open tab
and the one last open (`PinnedPeek.listed` through `argo_core_pinned_listed`; the peek is per window and space and not
saved, as Arc's `peekedPinnedSidebarItemID`). The Mac names the command for what it will do; Windows' bar has static
names, so it is "Collapse / Expand Pinned Tabs", as Mute / Unmute Tab. A ▸ after the space's name stands for the Mac's
turned chevron, and Reveal Tab in Sidebar expands the section for a pinned tab (`revealInSidebar`). The website check's
`collapse` run collapses pinned's section with example.org shown and expects no pinned row; `collapse-kept` expects the
next launch to keep it.

Reset all tabs in this Space is the Mac's `resetSpaceTabs` (`resetAllPinnedTabs`, triggers "reset all" and "reset
pinned"): the shown space's pinned tabs, in folders too, away from their home go back as Reset Pinned Tab takes one;
favorites stay. Website appearance is the Mac's View ▸ Appearance for websites (`appearanceAutomatic`,
`appearanceLight`, `appearanceDark`, settings.json's `websiteAppearance`): the bar's three commands and a choice on the
settings page (Windows has no menu bar), applied as the Mac's engine applies it, Chromium's colour mode on every
profile's context (`SetChromeColorScheme`, `WebsiteAppearance.chromiumMode` in the settings line `websiteAppearance=`,
ABI 49). Switch to Next / Previous Split View are the Mac's `nextSplitPane` and `previousSplitPane` (`cycleSplitPane`),
menu-only on the Mac and the bar's on Windows. Website checks: `reset-all`, `appearance` (the page's
prefers-color-scheme reads dark), `split-pane`.

Capture Full Page and Capture in Portrait Mode are the Mac's `captureFullPage` and `capturePortrait`
(`PageCommands`), from the bar: the same DevTools calls (Page.getLayoutMetrics, then Page.captureScreenshot beyond the
viewport, clipped at 16,384 pixels; or Emulation.setDeviceMetricsOverride at 390 × 844, 3x and mobile, a 600 ms wait,
the shot, and the override cleared), then the PNG on the clipboard as "PNG" and as a CF_DIB (`DibFromBgra` and
`FullPageCaptureParams` in the C++ core, with tests). The Mac's notices show at the sidebar's foot; its Save button
and capture sound aren't on Windows yet, nor the Capture… area picker. Go Back and Go Forward (`goBack`, `goForward`)
join the bar. Website checks: `capture`, `capture-portrait` (1170x2532), `back`.

Copy Split as Markdown is the Mac's `copySplitReferences` (Edit menu, triggers "copy split links", "copy citations",
"reference list", "copy pane links"), from the bar on Windows. The Mac keeps its rules in the app
(`Sources/Argo/Services/SplitReferences.swift`); Windows has them in ArgoCoreC's `SplitReferences` (ABI 50), with the
Mac's StoreTests fixture: a "- [title](<address>)" line per pane in the order shown, escaped titles, trackers removed,
and internal, local-network, credential, signed, fragment and sign-in or reset addresses left out; the notice says
"Copied N split links" or "Copied N of M split links", and nothing is copied when no pane may be. Never from an
incognito window. Website check: `split-copy`.

Expand Current Split is the Mac's `expandSplitPane` (View menu, triggers "expand", "expand split view", "maximize"). As
on the Mac (and Arc) it is not a mode: the split's width factors become 1 for the pane in front and 0 for the others,
and the layout's 220 pt minimum does the rest (`SplitPaneLengths` in the C++ core, after the Mac's
`SplitPaneLayout.compute` and `normalizedFactors`, with its tests, a stacked pane above a gap counting the gap). The
factors are the Mac's `SplitData.widthFactors` in sidebar.json, read and written by the tab lines' twelfth field (per
pane, comma separated, empty for a pane without one), so a split widened on the Mac lays out the same on Windows. The
Mac brings the panes back with a divider drag or a double-click on one; Windows has no dividers yet, so Expand on the
pane already expanded clears the factors (`ExpandedSplitWidths`). Website check: `split-expand`.

Stay On Top (`stayOnTop`, the Mac's Window menu, triggers "stay on top", "float", "always on top", "pin window") is
CefWindow::SetAlwaysOnTop on the window, not kept, as the Mac's window level. Reveal Browser Data (`revealData`) shows
the data folder selected in File Explorer (`explorer.exe /select,`), and Copy Browser Info (`copyAppInfo`) copies the
Mac's two kinds of line: Argo's version line (`VersionLine` and `EngineLabel` in the C++ core, after the Mac's
`ArgoVersion.line` and `EngineVersion.label`, with its tests) and the system, "Windows 11 (10.0.26100)" from
RtlGetVersion, with the Mac's notice "Copied Argo info". The version comes from the build (`ARGO_VERSION`,
`ARGO_BUILD` in CMake; "dev" without one). Placed last in the bar's list, as the Help menu is last, so "reveal" still
finds Reveal Tab in Sidebar first. Website checks: `on-top`, `reveal-data` (no Explorer window in a check), `info`.

Use Selection to Find (`useSelectionForFind`) and Jump to Selection (`jumpToSelection`), the Mac's Edit ▸ Find items,
are in the bar (Windows has no menu bar; the Mac keeps them out of its command bar). The first asks the page for
`getSelection().toString()`, trims it (`SelectionToFind` in the C++ core) and finds it in the find bar, only for the
page still in front and only with something selected; the second runs the Mac's `PageCommands.jumpToSelection` script.
The Mac's ⌘J for Jump to Selection is Ctrl+J, View Downloads, on Windows, so it has no shortcut here. Website checks:
`find-selection`, `jump-selection`.

Little Window, first part: New Little Window (`newLittleWindow`, Ctrl+Alt+N for the Mac's ⌥⌘N, left to AltGr where AltGr+N
types a letter) opens a window of one page (`LittleWindow` in the shell) at the Mac's 1400 × 900, made to fit the screen
and never under 480 × 360 (`LittleFrameIn`), with a bar: the address, shown as the Mac's pill shows it (`LittleHost`,
after `LittleAddress.host`, with its tests; `LittleInsecure` for plain http), and "Open in <space>" (Ctrl+O, the Mac's
⌘O), the space of the browser window used last. Open in opens the page again there as a Today tab in front (the window
showing the space, the one holding it, or a new one on it) and closes the Little Window; the Mac moves the live page,
which Windows doesn't yet. A link asking for a new tab or a Shift-click loads in the window itself, a Ctrl-click opens
another Little Window, and a sign-in window.open keeps a window of its own (`LoadsInLittleWindow`, after
`LittleWindowLinks`, with its tests). Ctrl+W closes it, Ctrl+L goes to its address, and Close Little Windows
(`closeLittleWindows`) closes them all, as Quit does. Argo goes on while a Little Window is open. Its pages use the
space's profile and the blocker; not yet on Windows: the Mac's strip colours from the page, its command bar, links from
hiding rules and history from it. Website check: `little`.

A Little Window opens at the size the last one was left at, as on the Mac: windows.json's `littleWindowSize` in
NSStringFromSize's form ("{1400, 900}"), read and written by ArgoCoreC's `LittleWindowSize` (ABI 51; the Mac's old
default 1000 × 700 reads as none, a size under 480 × 360 as that). Windows keeps it when the window closes, unless it
is maximized or at the size it opened at. Website check: `little-size`.

Links from other apps: Windows hands a link to a browser by starting it with the page, and Chromium's process singleton
gives a second launch on the same profile to the running Argo (`CefBrowserProcessHandler::OnAlreadyRunningAppRelaunch`,
where CEF's default would open a bare window of its own). Argo takes only the page from it, never a switch (the sealed
profile), and opens it where the Mac's Settings ▸ Links says (`AppSettings.destination(forExternalURL:)` through
ArgoCoreC's `ExternalLinks`, ABI 52): the first Air Traffic Control route that matches, else the default destination, a
Little Window in the space in use; the Mac seeds a route that opens Google Meet in the space in use. A launch without a
page brings the window used last forward. Windows has no settings for these yet; settings.json written by the Mac is
read as it is. Website checks: `link`, `link-meet`.

Privacy Snapshot: the Mac's View ▸ Privacy Snapshot, from the bar ("privacy snapshot"), as a sheet over the window
(a window-modal CefWindow) with ArgoCore's `ArgoPrivacySnapshot` rows (ArgoCoreC `PrivacySnapshot`, ABI 53). Windows
leaves out the rows it doesn't have yet: fingerprinting protection, and Global Privacy Control and the site-warning
note, which come from the Mac's own extensions. Website checks: `privacy`, `privacy-close`.

Join Meeting: the Mac's (Arc's "Join next video conference", ⌃⌘J; the bar only here, as Ctrl+Alt+J is the
JavaScript console), from the bar ("join", "meeting", "video call"). ArgoCoreC's `JoinMeeting` (ABI 81) finds each Google
Calendar pinned tab or favorite (`CalendarPreview.embedURL`), the shown space's first; the shell reads each in a hidden
page (`SearchPage`) of its embed in its space's profile with the Mac's `CalendarPreview.fetchScript`, and opens the call
`CalendarPreview.nextCall` picks. Not yet: the Mac's Live Calendar card, countdown and Join link on the favorite.
Website checks: `join-meeting` (a stand-in calendar page with a call on now), `join-meeting-none`.

Argo Proof: the Mac's bundled MV3 extension (resources/argo-proof), which Windows can't load: CEF 156 has no extension
API for Argo's Alloy-style tabs. Its engine runs as the Mac's NativeWorkspace `ProofHarper` runs it, in a hidden page of
Argo's own (`src/shell/proof_engine`) at https://argo-proof.invalid, which never reaches the network, with the compiled
engine from argo-proof://offline, the address `engine.js` takes. The page is at a web address because Chromium allows
the JIT (and so WebAssembly) only by web site, and the global profile's shield turns it off for new sites; it has a
profile of its own ("Proof Engine"), served only from the proof folder beside argo.exe, released after 45 seconds without work. The Mac's
`editor.js` and `rewrite.js` run unchanged in a world of Argo's own in the page's top frame (Page.createIsolatedWorld),
each given `resources/proof/bridge.js`'s `chrome`: a message waits there until the window's own Runtime.evaluate of
`argoProofBridge.next()` takes it, and the answer goes back through `argoProofBridge.answer`, so the page's own world
never sees either. ArgoCoreC's `Proof` (ABI 83) decides the rest as the Mac's worker does: websites only, never
incognito or Stronghold; only "lint" (8,192 characters at most) and "learn" (one word) are taken; the engine's
suggestions are checked against the paragraph (UTF-16 offsets), the learned words dropped, 24 at most; a newer
paragraph from the page makes the waiting one stale. Learn word writes proof-words.json; settings.json keeps
`argoProofOff` and `proofSites`, which the Mac's Argo reads past. Keys: Alt+Shift+P and Alt+Shift+R, as the Mac's
⌥⇧P and ⌥⇧R; the bar has Check This Draft, Fix Selected Text, Check Writing on This Site and Proof Settings. Not yet:
the popup's spoken instruction (it uses Chrome's on-device speech) and the writing desk page. Website checks: `proof`,
`proof-auto`, `proof-site`, `proof-off`, `proof-rewrite`.
Argo Speak: the Mac's on-device dictation with its Whisper Tiny English engine (`ArgoSpeak`, `ArgoWhisperModel`,
`ArgoWhisperRecording`). The Mac's Right Option held and Option-Space are the right Ctrl key held and
Ctrl+Shift+Space here (AltGr is the right Alt key on many keyboards, and Alt+Space opens a window's menu). ArgoCoreC's
`WindowsSpeak` (ABI 82) gives the shell the Mac's `SpeakKeyMachine`, its `SpeakFieldFilter` scripts (run in Argo's own
isolated world, with the words as JSON data), the capsule's place and page (the Mac's `SpeakReadout` card), the words
tidied by `SpeakTidy.localCleanup` (as heard in an incognito or Stronghold window), Settings ▸ Speak and the Mac's
messages. argo-speak.exe (src/speak) records the microphone (waveIn, 16 kHz mono, at most five minutes, in memory) and
runs whisper.cpp v1.9.5, the release the Mac builds, on the CPU; it downloads the model the Mac pins from Hugging Face
once, when Settings asks, and checks its size and SHA-256 before every use. The Mac's Apple engine (live words while
speaking) and its vocabulary, which only that engine reads, have no Windows counterpart. Website checks: `speak`,
`speak-hold`, `speak-address`, `speak-cancel`, `speak-secret`, `speak-no-model`; the `speak` CI job checks
argo-speak.exe alone (download, a sentence in Windows' voice, silence, a damaged model).

Site Controls: the Mac's site control center (`SiteControlCenter`, ⌘E, whose bar trigger is "site controls"), as
Ctrl+E and the bar's Site Controls: a window-modal sheet at the window's top left (src/shell/site_controls) built from
ArgoCoreC's `SiteControls` (ABI 79): the Mac's four actions (Windows captures the full page and the page in portrait
for the Mac's Capture and Capture Full Page), its Boosts section, its Settings rows with the Mac's words, the
connection, and its More menu (Privacy Snapshot for All Site Settings). Windows leaves out what it doesn't have:
extensions, Automatic Picture-In-Picture and Safari's Engine. The Ad Blocking row is new on Windows: it toggles
settings.json's `pausedFilterHosts` (`AppSettings.toggleFilters`) and the blocker in use takes it at once
(`Blocker.pausing`, `argo_core_blocker_pause`). Website checks: `site-controls`, `site-controls-block`.

Essential Keyboard Shortcuts: the Mac's Help ▸ Essential Keyboard Shortcuts, from the bar ("shortcuts", "keyboard
shortcuts", "hotkeys"): a small window at the top right of the screen, above the others, with the Mac's five rows
(`core::EssentialShortcuts`) and their keys on Windows. Ctrl+T opens a start page here, so its line says so in place
of the Mac's "Open the Command Bar". Windows has no shortcut settings yet, so there's no "View All" and the keys are
the built-in ones. Website checks: `essentials`, `essentials-close`.

Show App in File Explorer: the Mac's Help ▸ Troubleshooting ▸ Show App in Finder, in Windows' words, from the bar
("show app", "app folder"): Explorer opens Argo's folder with argo.exe selected. Website check: `show-app`.

Little Window's "Open in" menu: the Mac's Show Little Window "Open In" Menu (⇧⌘O, here Ctrl+Shift+O) and the chevron
by "Open in": a menu of every space in the sidebar's order (`core::OpenInMenu`), the one "Open in" names ticked;
picking one opens the page there. The Mac's menu is a panel with a search field; Windows uses the system menu.
Website checks: `little-menu`, `little-menu-pick`.

Move Tab to Space 1 to 9: the Mac's ⌃⌘1–9 (moveTabToSpace, Go to Space's keys with ⌘), here Go to Space's Alt+1–9
with Ctrl. The shown tab moves to that space's Today and the window follows it there (the Mac's moveTabAndFollow); a
space another window shows comes forward with the tab. AltGr makes characters with the digits on some keyboards, so,
as with Ctrl+Alt+N, AltGr+digit types and the field keeps those keys. Website check: `move-to-space`.

Lookalike sign-in guard: the Mac's SignInGuard with ArgoCore's LookalikeGuard (ArgoCoreC `SignInGuard`, ABI 54). The
sites the person uses are the history held and every pinned tab and favorite, as the Mac's are its history and pins.
On a loaded http(s) page of a normal window whose site looks like one of them (LookalikeGuard.verdict), Argo leaves a
watch in a world of its own in the top frame (Page.createIsolatedWorld, then Runtime.evaluate there), which settles
when a password field takes focus; then a sheet over the window (once a run for each site) offers "Go to <site>" or
"Stay here". Website check: `sign-in-guard` (paypal.lvh.me against paypal.com in history.json).

Password reuse check: the Mac's SignInGuard with ArgoCore's PasswordReuse (ArgoCoreC `PasswordChecks`, ABI 55). The
watch is now on every http(s) page of a normal window (LookalikeGuard.passwordWatchExpression, with the focus half
only on a lookalike) and is set again after each answer. A password of 8 or more characters typed on a site the shield
leaves open (asked on the UI thread, as the Mac asks SiteShieldControl) is kept as a salted PBKDF2 hash with its site,
one per site and at most 200, in password-checks.json, written as the Mac writes it; typed elsewhere, it's checked
against them and a match brings a one-button sheet ("You use this password on <site>", once a run for each pair). The
hashing runs on TID_FILE_USER_BLOCKING; nothing logs the password. Clear History… for all time deletes the hashes and
the file. Website check: `password-reuse` (127.0.0.1, local and so familiar, then reuse.lvh.me).

Manage Spaces: the Mac's Spaces ▸ Manage Spaces… (ArgoCoreC `Spaces.moving`, ABI 56, as SidebarStore.moveSpace;
bar command `manageSpaces` with the Mac's triggers). Windows shows it as a window-modal sheet (src/shell/spaces_window)
in place of the Mac's Library page of space cards: a row per space with its icon, name (the shown one marked), tab
count, up and down arrows that move it at once, Edit and Delete (which switch to the space, or bring forward the
window showing it, then open the space editor or Delete Space), and New Space. Website check: `manage-spaces`.

Third parties wait: the Mac's Settings ▸ Privacy ▸ Speed ▸ "Load the page first" with ArgoCore's ThirdPartyWait
(ArgoCoreC `ThirdParties`, ABI 57; settings thirdPartiesWait and thirdPartiesWaitOffHosts as the Mac stores them). The
request filter cancels a sub-frame request for another site's known embed (ThirdPartyWait.heldEmbed) while the page's
host waits, before anything leaves; the Mac's box (placeholderScript) runs in Argo's own world with the page filter and
lets an embed go by adding the release key, which the filter takes off (request->SetURL) before the request leaves.
The bar's "Load the Page First on This Site" is the Mac's site menu row (thirdPartiesSite) and reloads the page. Not yet
on Windows: other sites' async scripts waiting for the first largest paint (the Mac's Blink patch). Website check:
`page-first`.

Developer tools: the Mac's Developer Tools (⌥⌘I), JavaScript Console (⌥⌘J) and Inspect Elements (⌥⌘C), with
ArgoCore's DevToolsFrontendCalls for what the frontend runs (ArgoCoreC `DevTools`, ABI 58). Windows' keys: F12 and
Ctrl+Alt+I, Ctrl+Alt+J, Ctrl+Alt+C (Ctrl+Shift+J and Ctrl+Shift+C are View Downloads and Copy URL, as on the Mac;
AltGr is let through). src/shell/devtools keeps each page's frontend (its own CefClient): Developer Tools toggles,
the console closes DevTools when it already shows, Inspect arms the element picker; the script runs once the
frontend has loaded and InspectorFrontendAPI is there. Website checks: `devtools-console`, `devtools-inspect`.

Installer and Set as Default Browser: the Mac's App ▸ Set as Default Browser (ArgoCoreC `DefaultBrowser`, ABI 59).
Windows lets only the person choose a default browser, and lists only registered ones, so installer/argo.iss (Inno
Setup 6, per user with no administrator prompt, into %LOCALAPPDATA%\Programs\Argo) registers Argo: the ArgoHTML
class, Software\Clients\StartMenuInternet\Argo with its Capabilities (http, https, .htm, .html, .xhtml) and
RegisteredApplications. The bar's command reads that registration and the https UserChoice (UserChoiceLatest on
Windows 11 24H2) and opens ms-settings:defaultapps?registeredAppUser=Argo, or says to install Argo. A Windows path as
the argument (a page file Windows opens) becomes its file:// address (FileUrlForPath). CI builds ArgoSetup.exe
(scripts/build-installer.ps1) and scripts/check-installer.ps1 installs it, checks the registration, opens a page file
through it, runs the command and uninstalls it. Website check: `default-browser`.

Check for Updates (ABI 60): the Mac's Sparkle feed and banner become ArgoCoreC's `WindowsUpdate` (Updates.swift). A
release publishes argo-update.json (version, setup, sha256) beside ArgoSetup.exe (.github/workflows/release.yml,
scripts/write-update-feed.ps1). `argo_core_update_check` trusts only a numbered version, a 64-digit SHA-256 and an
installer on the feed's own host over HTTPS (plain HTTP only on loopback); `argo_core_update_downloaded` keeps the
download only when its SHA-256 matches; `argo_core_update_due` is the daily check. src/shell/updates.cc fetches with no
cookies, hashes with BCrypt, keeps the installer in the data folder's Updates folder and runs it /SILENT /CURRENTUSER
after CefShutdown (with /relaunch=1 for Restart to Update; installer/argo.iss then starts Argo). Website checks:
`update-ready`, `update-mismatch`, `update-current`, `update-source`.

Blank Window (ABI 61): the Mac's File ▸ Blank Window. `argo_core_blank_window_look` gives "This Window" and
`BlankWindow.theme`'s tint; the bar command is newBlankWindow. The shell's window has a space of its own
("blank:<id>") that sidebar.json never has, as the incognito window's, so its tabs are kept nowhere (`own_space_`),
but in the person's own profile. Its bar's "Switch to" a space is the Mac's Move to…: its pages go to that space
(the shown one last) and it closes. Unlike the Mac, a Blank Window isn't reopened at the next launch. Website check:
`blank-window`.

Stronghold (ABI 63, `StrongholdWindow`) is a window on Windows: the bar's "New Stronghold Window" (`openStronghold`,
triggers "stronghold", "private window", "locked window") opens an incognito window whose look is the Mac's Midnight
(`argo_core_stronghold_look`) and whose pages load in a CefRequestContext of its own, in memory and apart from the
incognito windows' one, released when the last Stronghold window closes. As the Mac's `SiteShield.decide(stronghold:)`,
every site there is shielded whatever its history (`argo_core_stronghold_shields`): the profile blocks the JIT and the
device guards for every site, never opened per site, and HTTPS-only is always on in it. It keeps nothing, as an
incognito window. Not yet: the Mac's space lock (Windows Hello before a locked space shows) and Stronghold's own start page.

The Library (ABI 64, `WindowsLibrary`) is Argo's own page on Windows, which has no sidebar Library: Open Library…
(`openLibrary`, Ctrl+Shift+L, the Mac's ⇧⌘L) and View Media… (`viewMedia`) open it at Downloads or Media, with the
Mac's `LibraryPage` titles, counts and search prompts for the pages Windows has (Downloads, Media, Archived tabs,
Spaces; no Boosts). Media is `MediaLibrary.shown` over the top of settings.json's `mediaFolders` (Windows' known
folders Documents, Desktop, Screenshots and Downloads), without `mediaHidden`, which Hide from Library adds to
(`argo_core_settings_set` key "mediaHide"). Pictures show the small copy Windows' thumbnail cache makes
(IShellItemImageFactory, encoded with WIC). As on the Mac, a picked archived tab comes out of the archive. A press goes
back as the page's fragment with its own token, as the settings page's does. Not yet: the Mac's Show media folder menu,
Copy Image and the preview window.

Open Task Manager (ABI 65, `TaskManager`; the Mac's `taskManager`, which runs the engine's own IDC_TASK_MANAGER) is Argo's
own page on Windows, where CEF has no task manager window: the window reads CefTaskManager's tasks every two seconds
while the page is open and gives the page `argo_core_task_manager_rows`' summary and rows (the browser first, then by
memory, titles without the engine's "Tab: " prefix, memory 1000-based). End Process goes back as the page's fragment
and runs CefTaskManager::KillTask; the browser's own process has none.
