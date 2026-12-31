import ArgoCore
import Foundation

/// The command bar's rows for typed text, ranked as the Mac app's SuggestionEngine ranks them: the
/// window's open tabs, history.json's pages and popular sites, scored by CommandBarScore with recency
/// (CommandBarRanking), one row per page (CommandBarDedupe), and the site completion Chromium makes
/// (TypedCompletion) or the best row's host; and the commands, space switches and tab moves the text names
/// (SuggestionEngine.actionRows), then the search engine's own suggestions up to the bar's five rows
/// (SearchSuggestions); and archive.json's closed tabs (Archive). The Mac app's folders aren't on Windows yet, so
/// they aren't here.
public enum CommandBar {
    public enum Kind: String, Sendable {
        case navigate, search, tab, history, site
        /// A tab in the archive, to restore (url: its address).
        case archived
        /// A command (url: its id), "Switch to" a space and "Move Tab to" one (url: the space's id).
        case command, space, move
    }

    /// A command the Windows window can run: the Mac's id, name and triggers (Sources/Argo/App/KeyBindings.swift),
    /// for the ones Windows has. Windows' space editor edits the name only, so Edit Space… has the triggers that name it.
    public struct Command: Equatable, Sendable {
        public var id: String
        public var name: String
        public var triggers: [String] = []
    }

    public static let commands: [Command] = [
        Command(id: "newTab", name: "New Tab", triggers: ["new tab"]),
        Command(id: "settings", name: "Settings…", triggers: ["preferences", "settings", "options"]),
        // The Mac keeps these in its File menu; Windows has no menu bar, so the bar lists them.
        Command(id: "newWindow", name: "New Window", triggers: ["window"]),
        Command(id: "newIncognitoWindow", name: "New Incognito Window", triggers: ["incognito", "private"]),
        // The Mac's File ▸ New Stronghold Window, with its triggers.
        Command(id: "openStronghold", name: "New Stronghold Window", triggers: ["stronghold", "private window", "locked window"]),
        // The Mac's File ▸ Blank Window.
        Command(id: "newBlankWindow", name: "New Blank Window", triggers: ["blank window", "standalone window", "this window"]),
        // The Mac's File ▸ New Little Window (⌥⌘N) and Window ▸ Close Little Windows.
        Command(id: "newLittleWindow", name: "New Little Window", triggers: ["little window", "small window"]),
        Command(id: "closeLittleWindows", name: "Close Little Windows", triggers: ["close little"]),
        Command(id: "closeWindow", name: "Close Window"),
        // The Mac's Argo ▸ Quit Argo (⌘Q), named without "Argo" so typing "argo" never offers it: every window
        // closes, and each opens again at the next launch.
        Command(id: "quit", name: "Quit", triggers: ["quit", "exit", "quit argo"]),
        // Arc's View ▸ Add Split View (⌃⇧=), Close this Split Pane (⌃⇧-), Separate Page from Split View and Flip Split
        // View Orientation, as the Mac names them.
        Command(id: "addSplitView", name: "Add Split View", triggers: ["split", "split view", "add split"]),
        Command(id: "closeSplitPane", name: "Close this Split Pane", triggers: ["close split", "close pane"]),
        Command(id: "separateFromSplit", name: "Separate Page from Split View", triggers: ["separate", "unsplit"]),
        // The Mac's View ▸ Switch to Next / Previous Split View (menu only there; Windows has the bar).
        Command(id: "nextSplitPane", name: "Switch to Next Split View", triggers: ["next pane", "next split"]),
        Command(id: "previousSplitPane", name: "Switch to Previous Split View", triggers: ["previous pane", "previous split"]),
        // The Mac's View ▸ Expand Current Split: the pane in front takes the split, the others keep the minimum.
        Command(id: "expandSplitPane", name: "Expand Current Split", triggers: ["expand", "expand split view", "maximize"]),
        Command(id: "flipSplitOrientation", name: "Flip Split View Orientation",
                triggers: ["vertical split", "horizontal split", "flip split"]),
        // The Mac's Import Browser Data… (importData), bookmarks only on Windows so far.
        Command(id: "importBookmarks", name: "Import Bookmarks…", triggers: ["import", "bookmarks", "import bookmarks"]),
        Command(id: "newSpace", name: "New Space…", triggers: ["space"]),
        Command(id: "editSpace", name: "Edit Space…", triggers: ["edit space", "rename space"]),
        // The Mac's Settings ▸ Links ▸ Air Traffic Control….
        Command(id: "linkRoutes", name: "Air Traffic Control…", triggers: ["link routes", "links from other apps"]),
        // The Mac's Settings ▸ Advanced ▸ Agents.
        Command(id: "agents", name: "Agents…", triggers: ["agents", "mcp"]),
        // The Mac's Edit Theme Color…, from a space's menu there.
        Command(id: "editTheme", name: "Edit Theme Color…", triggers: ["theme", "space color", "edit theme"]),
        Command(id: "deleteSpace", name: "Delete Space…", triggers: ["delete space", "remove space"]),
        // The Mac's Spaces ▸ Manage Spaces…, with its triggers: every space, to put in order, edit or delete.
        Command(id: "manageSpaces", name: "Manage Spaces…", triggers: ["manage spaces", "reorder spaces"]),
        Command(id: "closeTab", name: "Close Tab", triggers: ["close", "archive tab"]),
        Command(id: "duplicateTab", name: "Duplicate Tab", triggers: ["duplicate"]),
        // The Mac's Tabs ▸ Reveal Tab in Sidebar (⌃Space), from the bar only: Alt+Space is Windows' window menu.
        Command(id: "revealTab", name: "Reveal Tab in Sidebar", triggers: ["reveal", "find tab"]),
        Command(id: "renameTab", name: "Rename Tab…", triggers: ["rename"]),
        // The Mac's Change Icon… and Use Site Icon, from a tab's menu there.
        Command(id: "changeTabIcon", name: "Change Icon…", triggers: ["change icon", "tab icon"]),
        Command(id: "useSiteIcon", name: "Use Site Icon", triggers: ["site icon", "remove icon"]),
        Command(id: "muteTab", name: "Mute / Unmute Tab", triggers: ["mute", "mute tab", "unmute tab", "unmute"]),
        Command(id: "pinTab", name: "Pin/Unpin Tab", triggers: ["pin tab", "unpin tab", "pin", "unpin"]),
        // The Mac's Tabs ▸ Reset Pinned Tab: a pinned tab or favorite goes back to the page it was pinned on.
        Command(id: "resetTab", name: "Reset Pinned Tab", triggers: ["reset", "home"]),
        // Tidy Tabs (Settings ▸ Max), as the Tidy button under the divider runs it.
        Command(id: "tidyTabs", name: "Tidy Tabs", triggers: ["tidy tabs", "group tabs", "organize tabs"]),
        Command(id: "resetSpaceTabs", name: "Reset all tabs in this Space", triggers: ["reset all", "reset pinned"]),
        Command(id: "favoriteTab", name: "Add to Favorites", triggers: ["favorite", "top app"]),
        // Arc's Join Meeting (⌃⌘J on the Mac, the bar here): the call on now, else today's next, from a Google Calendar
        // pinned tab or favorite.
        Command(id: "joinNextMeeting", name: "Join Meeting", triggers: ["join", "meeting", "video call", "join next video conference"]),
        Command(id: "newFolder", name: "New Folder…", triggers: ["folder"]),
        // The Mac's Live Folders ▸ GitHub, GitLab…, Jira… and Azure DevOps…, on a page of their own.
        Command(id: "newLiveFolder", name: "New Live Folder…",
                triggers: ["live folder", "pull requests", "merge requests", "jira folder", "devops folder"]),
        // The space editor with New profile chosen (Space ▸ Profile on the Mac).
        Command(id: "newProfile", name: "New Profile for This Space…", triggers: ["profile"]),
        // The space's own engine (Space ▸ Search Engine on the Mac).
        Command(id: "spaceEngine:", name: "Search This Space With the Default Engine", triggers: ["search engine", "default engine"]),
        Command(id: "spaceEngine:google", name: "Search This Space With Google", triggers: ["search engine", "google"]),
        Command(id: "spaceEngine:duckduckgo", name: "Search This Space With DuckDuckGo", triggers: ["search engine", "duckduckgo"]),
        Command(id: "spaceEngine:bing", name: "Search This Space With Bing", triggers: ["search engine", "bing"]),
        Command(id: "spaceEngine:kagi", name: "Search This Space With Kagi", triggers: ["search engine", "kagi"]),
        Command(id: "renameFolder", name: "Rename Folder…", triggers: ["rename folder"]),
        // The shown space's pinned folders, every level, as the Mac's SidebarStore.setAllFoldersExpanded.
        Command(id: "collapseAllFolders", name: "Collapse All Folders", triggers: ["collapse folders", "close folders"]),
        Command(id: "expandAllFolders", name: "Expand All Folders", triggers: ["expand folders", "open folders"]),
        // The Mac's View ▸ Collapse Pinned Tabs / Expand Pinned Tabs, which it names for what it will do; Windows' bar
        // names both, as Mute / Unmute Tab.
        Command(id: "collapsePinned", name: "Collapse / Expand Pinned Tabs", triggers: ["collapse pinned", "expand pinned"]),
        Command(id: "reopenClosedTab", name: "Restore Last Closed Tab", triggers: ["reopen", "undo close", "restore"]),
        Command(id: "clearToday", name: "Clear Today", triggers: ["clear", "tidy"]),
        Command(id: "find", name: "Find…", triggers: ["find", "search page"]),
        // The Mac's Edit ▸ Find ▸ Use Selection to Find and Jump to Selection.
        Command(id: "useSelectionForFind", name: "Use Selection to Find", triggers: ["find selection", "use selection"]),
        Command(id: "jumpToSelection", name: "Jump to Selection", triggers: ["jump to selection", "scroll to selection"]),
        Command(id: "viewDownloads", name: "View Downloads…", triggers: ["downloads"]),
        Command(id: HistoryPage.action, name: "View History", triggers: HistoryPage.triggers),
        Command(id: "taskManager", name: "Open Task Manager", triggers: ["task manager", "memory", "processes"]),
        Command(id: "openLibrary", name: "Open Library…", triggers: ["library", "files", "saved files"]),
        Command(id: "viewMedia", name: "View Media…", triggers: ["media", "screenshots", "photos"]),
        // The Mac's New Boost: the site's restyle, made when it has none (Boosts.swift).
        Command(id: "newBoost", name: "New Boost", triggers: ["boost", "restyle"]),
        Command(id: "viewBoosts", name: "View Boosts…", triggers: ["boosts"]),
        Command(id: "showArchive", name: "View Archive…", triggers: ["archive", "archived tabs", "closed tabs"]),
        Command(id: "clearArchive", name: "Clear Archive", triggers: ["clear archive"]),
        Command(id: "clearHistory", name: "Clear History…", triggers: ["clear history", "delete history"]),
        // The Mac's App ▸ Clear Browsing Data… (⇧⌘⌫), with its triggers: history, cookies and cached files.
        Command(id: "clearBrowsingData", name: "Clear Browsing Data…",
                triggers: ["clear browsing data", "delete browsing data", "clear cookies and cache"]),
        // The Mac's Spaces ▸ Change Profile: the space's editor, where its profile is chosen.
        Command(id: "changeProfile", name: "Change Profile", triggers: ["profile", "change profile", "set profile"]),
        // The Mac's File ▸ Share…: Windows' Share window, with the page's link.
        Command(id: "share", name: "Share…", triggers: ["share", "send link", "send page"]),
        // The Mac's Language Settings: the languages websites are asked for, in this space's profile.
        Command(id: "languageSettings", name: "Language Settings",
                triggers: ["language", "languages", "preferred language", "accept language"]),
        // Settings ▸ Tabs ▸ Share Favorites, which Windows has no settings window for: the bar turns it on and off.
        Command(id: "shareFavorites", name: "Share Favorites across Spaces with the Same Profile",
                triggers: ["share favorites", "shared favorites"]),
        Command(id: "copyURL", name: "Copy URL", triggers: ["copy link"]),
        Command(id: "copyURLMarkdown", name: "Copy URL as Markdown", triggers: ["markdown"]),
        // The Mac's Edit ▸ Copy Split as Markdown: the shown split's panes as a list of links.
        Command(id: "copySplitReferences", name: "Copy Split as Markdown",
                triggers: ["copy split links", "copy citations", "reference list", "copy pane links"]),
        // The Mac's Edit ▸ Copy URL as Quote (⌃⇧⌘C), from the bar only: Ctrl+Alt+Shift+C is Copy URL as Markdown's.
        Command(id: "copyURLQuote", name: "Copy URL as Quote", triggers: ["quote", "highlight"]),
        Command(id: "pasteAndGo", name: "Paste and Go", triggers: ["paste and go", "paste clipboard", "open clipboard"]),
        // The Mac's File ▸ Capture… (⇧⌘2): a part of the page, clicked or dragged around, on the clipboard.
        Command(id: "capturePage", name: "Capture Part of the Page", triggers: ["capture", "capture area", "snip"]),
        // The Mac's File ▸ Capture Full Page and Capture in Portrait Mode: the page as a picture on the clipboard.
        Command(id: "captureFullPage", name: "Capture Full Page", triggers: ["full page", "screenshot"]),
        Command(id: "capturePortrait", name: "Capture in Portrait Mode", triggers: ["portrait", "mobile screenshot"]),
        Command(id: "savePageAs", name: "Save Page As", triggers: ["save page", "download page"]),
        // The Mac's site menu row "Load pages early" (Lookout's per-site switch); Windows has no site menu yet.
        Command(id: "lookoutSite", name: "Load Pages Early on This Site", triggers: ["load early", "lookout", "preload"]),
        // The Mac's site menu row "Page first".
        Command(id: "thirdPartiesSite", name: "Load the Page First on This Site",
                triggers: ["page first", "load embeds", "third parties", "embeds"]),
        // The Mac's site menu row "Turn off extra protection" / "Turn on extra protection" (SiteShield).
        Command(id: "siteShieldSite", name: "Extra Protection on This Site", triggers: ["extra protection", "shield", "protection"]),
        // The Mac's Settings ▸ Tabs ▸ Always keep these sites active, for the site on screen.
        Command(id: "keepActiveSite", name: "Keep This Site Active", triggers: ["keep active", "never sleep", "stay awake"]),
        // The Mac's pop-up button menu (BlockedPopups): Open All and Always Allow, from the bar too.
        Command(id: "openBlockedPopups", name: "Open Blocked Pop-ups", triggers: ["blocked pop-ups", "blocked popups", "popups"]),
        Command(id: "popupsSite", name: "Allow Pop-ups on This Site", triggers: ["allow pop-ups", "allow popups"]),
        Command(id: "print", name: "Print"),
        Command(id: "reload", name: "Refresh the Page", triggers: ["refresh", "reload"]),
        // The Mac's History ▸ Go Back and Go Forward (Alt+Left and Alt+Right here too).
        Command(id: "goBack", name: "Go Back"),
        Command(id: "goForward", name: "Go Forward"),
        Command(id: "hardReload", name: "Force Refresh the Page"),
        // Arc's command bar (1.171), as the Mac lists them: "clear" lists both, cache first.
        Command(id: "clearCache", name: "Clear Cache and Refresh"),
        Command(id: "clearCookies", name: "Clear Cookies and Refresh"),
        Command(id: "resetZoom", name: "Zoom to Actual Size", triggers: ["reset zoom"]),
        Command(id: "zoomIn", name: "Zoom In"),
        Command(id: "zoomOut", name: "Zoom Out"),
        Command(id: "viewSource", name: "View Source"),
        // View ▸ Ask About This Page and Summarize This Page (the Mac's argoAskPage, argoSummarizePage).
        Command(id: "argoAskPage", name: "Ask About This Page", triggers: ["ask page", "ask about this page", "question", "matching passages"]),
        Command(id: "argoSummarizePage", name: "Summarize This Page", triggers: ["summarize", "summary", "key passages"]),
        Command(id: "toggleDeveloperMode", name: "Toggle Developer Mode for this Site", triggers: ["developer mode", "dev mode"]),
        // The Mac's View ▸ Page Lens, with its words.
        Command(id: "pageLens", name: "Page Lens", triggers: ["page lens", "magnify", "magnifier", "loupe", "reading glass"]),
        // The Mac's Edit ▸ Open Argo Speak Guide (without "Argo", which the bar keeps for what is typed): Settings, Speak
        // here, where the guide and the model are.
        Command(id: "argoSpeakGuide", name: "Open Speak Guide", triggers: ["dictation", "voice", "microphone", "speak"]),
        Command(id: "devTools", name: "Developer Tools", triggers: ["devtools", "inspect", "console"]),
        // View ▸ Picture in Picture, and the bar's Pause All Media (every page, every window), as the Mac lists them.
        Command(id: "pictureInPicture", name: "Picture in Picture", triggers: ["pip", "picture in picture", "pop out", "popout", "video"]),
        Command(id: "pauseAllMedia", name: "Pause All Media",
                triggers: ["pause", "pause all", "stop music", "stop video", "media", "silence"]),
        // The Mac's View ▸ Appearance for websites, with its names and triggers.
        Command(id: "appearanceAutomatic", name: "Switch to Automatic Appearance",
                triggers: ["switch automatic mode", "automatic mode", "system appearance", "website appearance"]),
        Command(id: "appearanceLight", name: "Switch to Light Mode", triggers: ["switch light mode", "light mode", "light websites"]),
        Command(id: "appearanceDark", name: "Switch to Dark Mode", triggers: ["switch dark mode", "dark mode", "night mode", "dark websites"]),
        Command(id: "toggleSidebar", name: "Hide Sidebar", triggers: ["sidebar", "hide sidebar", "show sidebar"]),
        Command(id: "toggleToolbar", name: "Hide / Show Toolbar", triggers: ["toolbar", "hide toolbar", "show toolbar"]),
        // The Mac's Window ▸ Stay On Top, and its Help menu's Reveal Browser Data and Copy Browser Info, last as there.
        Command(id: "stayOnTop", name: "Stay On Top", triggers: ["stay on top", "float", "always on top", "pin window"]),
        Command(id: "revealData", name: "Reveal Browser Data", triggers: ["data folder", "reveal data"]),
        Command(id: "exportSpaces", name: "Export Spaces…", triggers: ["export spaces", "export bookmarks", "export pinned tabs"]),
        Command(id: "copyAppInfo", name: "Copy Browser Info", triggers: ["version", "copy info"]),
        // The Mac's Show App in Finder, in Windows' words.
        Command(id: "revealApplication", name: "Show App in File Explorer", triggers: ["show app", "app folder", "program folder"]),
        // The Mac's App ▸ Set as Default Browser, with its trigger.
        Command(id: "setDefaultBrowser", name: "Set as Default Browser", triggers: ["default browser"]),
        // The Mac's App ▸ Check for Updates…, and its update banner's Restart.
        Command(id: "checkForUpdates", name: "Check for Updates", triggers: ["update", "check for updates", "new version"]),
        // The Mac's Argo ▸ About Argo, named without "Argo" as Quit is.
        Command(id: "about", name: "About This Browser", triggers: ["about", "about argo"]),
        Command(id: "restartToUpdate", name: "Restart to Update", triggers: ["restart to update", "install update"]),
        // The Mac's Help ▸ Essential Keyboard Shortcuts, with its triggers.
        Command(id: "essentialShortcuts", name: "Essential Keyboard Shortcuts",
                triggers: ["shortcuts", "keyboard shortcuts", "hotkeys"]),
        // The Mac's Settings ▸ Shortcuts.
        Command(id: "editShortcuts", name: "Change Keyboard Shortcuts…", triggers: ["change shortcuts", "edit shortcuts", "customize shortcuts"]),
        // The Mac's site control center (⌘E, its "Open Extensions" with the trigger "site controls"): Ctrl+E here.
        Command(id: "siteControls", name: "Site Controls", triggers: ["site controls", "site settings", "site menu"]),
        // The Mac's View ▸ Enter Full Screen: F11 here.
        Command(id: "toggleFullScreen", name: "Enter / Exit Full Screen", triggers: ["full screen", "fullscreen"]),
        // What the site was allowed or blocked (camera, location, notifications) is asked again.
        Command(id: "resetSitePermissions", name: "Reset Permissions for This Site", triggers: ["reset permissions", "site permissions", "permissions"]),
        // The Mac's View ▸ Privacy Snapshot, with its triggers.
        Command(id: "privacySnapshot", name: "Privacy Snapshot",
                triggers: ["privacy", "privacy snapshot", "privacy report", "site privacy", "tracking protection"]),
        // Argo Proof, the Mac's bundled writing checker: its Alt+Shift+P and Alt+Shift+R, the popup's "Enable
        // automatically on this site" and Argo Proof Settings (whose name here leaves out "Argo", as every command's).
        Command(id: "proofCheck", name: "Check This Draft", triggers: ["proofread", "grammar", "spelling", "check writing"]),
        Command(id: "proofRewrite", name: "Fix Selected Text", triggers: ["rewrite", "fix just this", "proofread selection"]),
        Command(id: "proofSite", name: "Check Writing on This Site", triggers: ["writing", "always proofread"]),
        // The Mac popup's "Type or speak an instruction" and "Open writing desk".
        Command(id: "proofInstruct", name: "Rewrite with an Instruction",
                triggers: ["type or speak an instruction", "instruction", "speak an instruction", "make warmer"]),
        Command(id: "proofDesk", name: "Open Writing Desk", triggers: ["writing desk", "desk", "check a draft"]),
        Command(id: "proofSettings", name: "Proof Settings", triggers: ["writing", "draft", "grammar settings"]),
    ]

    /// A space of sidebar.json, as the window gives them. An id that starts "folder:" is one of the shown space's
    /// folders, which the shown tab can move into and nothing switches to.
    public struct SpaceEntry: Equatable, Sendable {
        public var id: String
        public var title: String

        public init(id: String, title: String) {
            self.id = id
            self.title = title
        }
    }

    /// How well the text names an action (SuggestionEngine.actionRows' nameScore): the name's start, a word's
    /// start, a trigger's start, anywhere in the name.
    static func nameScore(_ q: String, name: String, triggers: [String]) -> Double {
        if q.isEmpty { return 1 }  // the actions scope with nothing typed: every one, in this order
        let n = name.lowercased()
        if n.hasPrefix(q) { return 80 }
        if n.split(separator: " ").contains(where: { $0.hasPrefix(q) }) { return 68 }
        if triggers.contains(where: { $0.hasPrefix(q) }) { return 70 }
        if n.contains(q) { return 50 }
        return 0
    }

    /// Commands, switches to the other spaces and moves of the shown tab to them, for two letters or more.
    static func actionRows(_ q: String, spaces: [SpaceEntry], shownSpace: String?, hasTab: Bool,
                           all: Bool = false, ranking: RankingData = RankingData()) -> [Row] {
        guard all || q.count >= 2 else { return [] }
        var out: [Row] = []
        for c in commands {
            let s = nameScore(q, name: c.name, triggers: c.triggers)
            if s > 0 { out.append(Row(id: "cmd:\(c.id)", kind: .command, title: c.name, subtitle: "Command", url: c.id, score: s)) }
        }
        // The profile's "New documents" app as one command, "New Google Doc".
        for space in spaces where space.id.hasPrefix("document:") {
            guard let app = NewDocumentApp(rawValue: String(space.id.dropFirst("document:".count))) else { continue }
            let s = nameScore(q, name: app.commandName, triggers: app.triggers)
            if s > 0 {
                out.append(Row(id: "cmd:\(NewDocumentApp.commandID)", kind: .command, title: app.commandName, subtitle: "Command",
                               url: NewDocumentApp.commandID, score: s))
            }
        }
        // With nothing typed the list stays in its own order.
        if !q.isEmpty, !ranking.commandUsage.isEmpty { out = CommandRanking.byUse(out, ranking: ranking) }
        for space in spaces where space.id != shownSpace && !space.id.hasPrefix("document:") {
            if space.id.hasPrefix("folder:") {
                let m = hasTab ? nameScore(q, name: "Move Tab to \(space.title)", triggers: ["move", space.title.lowercased()]) : 0
                if m > 0 {
                    out.append(Row(id: "move:\(space.id)", kind: .move, title: "Move Tab to \(space.title)", subtitle: "Folder",
                                   url: space.id, score: m - 5))
                }
                continue
            }
            let s = nameScore(q, name: "Switch to \(space.title)", triggers: [space.title.lowercased()])
            if s > 0 {
                out.append(Row(id: "space:\(space.id)", kind: .space, title: "Switch to \(space.title)", subtitle: "Space",
                               url: space.id, score: s))
            }
            if hasTab {
                let m = nameScore(q, name: "Move Tab to \(space.title)", triggers: ["move"])
                if m > 0 {
                    out.append(Row(id: "move:\(space.id)", kind: .move, title: "Move Tab to \(space.title)", subtitle: "Space",
                                   url: space.id, score: m - 5))
                }
            }
        }
        return out
    }

    public struct Row: Equatable, Sendable {
        public var id: String
        public var kind: Kind
        public var title: String
        public var subtitle: String
        public var url: String
        /// For a tab row, its place among the tabs given.
        public var tab: Int? = nil
        var score: Double
        var loose = false
    }

    /// An open tab: its place in the window, title, address and seconds since it was last shown.
    public struct Tab: Equatable, Sendable {
        public var title: String
        public var url: String
        public var age: TimeInterval?
        /// Its item in sidebar.json, empty for one not saved yet.
        public var id: String

        public init(title: String, url: String, age: TimeInterval?, id: String = "") {
            self.title = title
            self.url = url
            self.age = age
            self.id = id
        }
    }

    public struct Result: Equatable, Sendable {
        public var rows: [Row] = []
        /// What the typed text completes to ("github.com"), nil for nothing.
        public var completion: String?
        /// What Tab scopes the bar to from here, nil for nothing.
        public var scope: Scope?
    }

    /// Below this a text score means only scattered letters matched.
    static let looseBelow = 50.0

    public static func rows(for rawQuery: String, tabs: [Tab], shown: Int?, history: [HistoryEntry],
                            engine: SearchEngine, spaces: [SpaceEntry] = [], shownSpace: String? = nil,
                            suggestions: Bool = false, ranking: RankingData = RankingData(), now: Date = Date()) -> Result {
        let query = rawQuery.trimmingCharacters(in: .whitespaces)
        let q = query.lowercased()
        guard !q.isEmpty else { return Result() }
        let scored = CommandBarScore.Query(q)
        let openURLs = Set(tabs.map(\.url))
        var pages: [String: [String]] = [:]  // row id → dedupe keys
        var items: [Row] = []

        for (n, tab) in tabs.enumerated() where n != shown {
            let key = searchable(title: tab.title, url: tab.url)
            var score = CommandBarScore.score(scored, key)
            let named = tab.title.lowercased().hasPrefix(q)
            let loose = score < looseBelow && !named
            if named { score += 40 }
            if score < 30 { continue }
            score += CommandBarRanking.recencyBoost(age: tab.age) + CommandRanking.switched(to: tab.id, ranking: ranking, now: now)
            let id = "tab:\(n)"
            pages[id] = CommandBarDedupe.keys(id: id, url: tab.url, title: tab.title)
            items.append(Row(id: id, kind: .tab, title: tab.title.isEmpty ? humanURL(tab.url) : tab.title,
                             subtitle: humanURL(tab.url), url: tab.url, tab: n, score: score, loose: loose))
        }

        for (row, keys) in Archive.rows(scored, now: now) {
            pages[row.id] = keys
            items.append(row)
        }

        var typedPages: [TypedCompletion.Page] = []
        var typedEntries: [String: HistoryEntry] = [:]
        for h in history {
            if let n = h.typedCount, n > 0, let page = TypedCompletion.Page(url: h.url, typedCount: n) {
                typedPages.append(page)
                typedEntries[h.url] = h
            }
            guard !openURLs.contains(h.url) else { continue }
            let text = CommandBarScore.score(scored, searchable(title: h.title, url: h.url))
            var score = text * 0.8
            if score < 30 { continue }
            score += min(Double(h.visitCount), 20) * 1.5 + CommandBarRanking.recencyBoost(age: now.timeIntervalSince(h.lastVisit)) * 0.6
            let id = "hist:\(h.url)", title = h.title.isEmpty ? humanURL(h.url) : h.title
            pages[id] = CommandBarDedupe.keys(id: id, url: h.url, title: title)
            items.append(Row(id: id, kind: .history, title: title, subtitle: humanURL(h.url), url: h.url,
                             score: score, loose: text < looseBelow))
        }

        if !q.contains(" ") {
            for (i, d) in PopularDomains.list.enumerated() {
                let bare = d.hasPrefix("www.") ? String(d.dropFirst(4)) : d
                guard bare.hasPrefix(q) || d.hasPrefix(q) else { continue }
                let url = "https://\(d)/", id = "top:\(d)"
                pages[id] = CommandBarDedupe.keys(id: id, url: url, title: bare)
                items.append(Row(id: id, kind: .site, title: bare, subtitle: "Open URL", url: url, score: 72 - Double(i) * 0.1))
            }
        }

        items += actionRows(q, spaces: spaces, shownSpace: shownSpace, hasTab: shown != nil, ranking: ranking)
        // The page picked for this text before.
        items = CommandRanking.lifted(items, for: q, ranking: ranking)

        // One row per page: the open tab's if there is one, with the group's best score.
        let kept = CommandBarDedupe.kept(items.map {
            CommandBarDedupe.Row(keys: pages[$0.id] ?? [$0.id], score: $0.score, isOpenTab: $0.kind == .tab)
        })
        items = kept.map { var row = items[$0.index]; row.score = $0.score; return row }

        // The row that completes the text first, then what was typed, then the rest.
        let typed = typedRow(query, engine: engine)
        var result = Result()
        // A command named exactly in more than one word ("check for updates") comes first, whatever was visited or
        // searched with the same words: a past search for them would otherwise sit above it and Enter would search
        // again. One word ("google", "photos") may as well be a site, so it ranks as before.
        // The best-ranked command then leads, which is the one named unless another's name fits better.
        let namesOne = q.contains(" ") && items.contains { row in
            row.kind == .command && commands.contains { $0.id == row.url && names(q, exactly: $0) }
        }
        let exact = namesOne ? items.firstIndex { $0.kind == .command } : nil
        let completion = exact != nil ? nil
            : typedCompletion(q, items: &items, pages: pages, typedPages: typedPages, typedEntries: typedEntries)
                ?? inlineCompletion(q, candidates: items)
        if let exact {
            let c = items.remove(at: exact)
            items.insert(c, at: 0)
            items.insert(typed, at: 1)
        } else if let completion, let idx = items.firstIndex(where: { $0.id == completion.candidateID }) {
            let c = items.remove(at: idx)
            items.insert(c, at: 0)
            items.insert(typed, at: 1)
        } else if let top = items.first, top.kind == .command, top.score >= 68 {
            // A command the text names comes above it too: "dupl" → Duplicate Tab.
            items.insert(typed, at: 1)
        } else {
            items.insert(typed, at: 0)
        }
        // The engine's suggestions make up what the tabs, history and commands don't fill of the five rows, above
        // the rows that only matched scattered letters.
        if suggestions {
            let at = items.firstIndex(where: \.loose) ?? items.count
            if at < CommandBarRowWindow.visibleRows {
                items.insert(contentsOf: SearchSuggestions.rows(query, engine: engine, after: items)
                    .prefix(CommandBarRowWindow.visibleRows - at), at: at)
            }
        }
        result.rows = Array(items.prefix(CommandBarRowWindow.maxSuggestions))
        result.completion = completion?.text
        result.scope = TabSearchScope.isOffered(by: query) ? .tabs
            : SiteSearch.match(q, completion: completion?.text, keywords: keywords).map(Scope.site)
        return result
    }

    /// Whether lowercased `q` is the command's whole name (without its "…") or one of its triggers.
    static func names(_ q: String, exactly command: Command) -> Bool {
        let name = command.name.lowercased().replacingOccurrences(of: "\u{2026}", with: "")
        return q == name || command.triggers.contains(q)
    }

    static func typedRow(_ query: String, engine: SearchEngine) -> Row {
        if TypedURL.looksLikeURL(query) {
            return Row(id: "typed", kind: .navigate, title: query, subtitle: "Open URL", url: TypedURL.fromInput(query), score: 1000)
        }
        return Row(id: "typed", kind: .search, title: query, subtitle: "Search \(engine.label)",
                   url: engine.searchURL(query), score: 1000)
    }

    static func typedCompletion(_ q: String, items: inout [Row], pages: [String: [String]],
                                typedPages: [TypedCompletion.Page], typedEntries: [String: HistoryEntry]) -> (text: String, candidateID: String)? {
        guard !TypedURL.looksLikeURL(q) || !q.contains("/") else { return nil }
        guard !typedPages.isEmpty, let lead = TypedCompletion.lead(for: q, pages: typedPages) else { return nil }
        let page = CommandBarDedupe.comparableURL(lead.url)
        func on(_ r: Row) -> Bool { pages[r.id]?.first == page }
        if let tab = items.first(where: { $0.kind == .tab && on($0) }) { return (lead.completion, tab.id) }
        if let row = items.first(where: { $0.kind == .history && on($0) }) { return (lead.completion, row.id) }
        guard let entry = typedEntries[lead.url] else { return nil }
        let row = Row(id: "hist:\(entry.url)", kind: .history, title: entry.title.isEmpty ? humanURL(entry.url) : entry.title,
                      subtitle: humanURL(entry.url), url: entry.url, score: 100)
        items.append(row)
        return (lead.completion, row.id)
    }

    static func inlineCompletion(_ q: String, candidates: [Row]) -> (text: String, candidateID: String)? {
        guard !q.contains(" "), q.count >= 2, !TypedURL.looksLikeURL(q) || !q.contains("/") else { return nil }
        func completion(_ c: Row) -> String? {
            guard c.score >= 90 || c.kind == .site, let host = URL(string: c.url)?.host?.lowercased() else { return nil }
            let bare = host.hasPrefix("www.") ? String(host.dropFirst(4)) : host
            if bare.hasPrefix(q) && bare != q { return bare }
            if host.hasPrefix(q) && host != q { return host }
            return nil
        }
        guard let best = candidates.lazy.compactMap({ c in completion(c).map { (text: $0, candidateID: c.id) } }).first else { return nil }
        // An open tab on the completed host leads, and completes to its whole address.
        if let tab = candidates.first(where: { $0.kind == .tab && completion($0) == best.text }) {
            let address = CommandBarDedupe.completionAddress(tab.url)
            return (address.lowercased().hasPrefix(q) && address.count > q.count ? address : best.text, tab.id)
        }
        return best
    }

    static func searchable(title: String, url: String) -> CommandBarScore.Key {
        CommandBarScore.Key(title: title.lowercased(), url: humanURL(url).lowercased(), host: (URL(string: url)?.host ?? "").lowercased())
    }

    /// An address as the bar shows it: no scheme, `www.` or trailing slash, at most 70 characters.
    public static func humanURL(_ url: String) -> String {
        var s = url
        for p in ["https://www.", "http://www.", "https://", "http://"] where s.hasPrefix(p) { s = String(s.dropFirst(p.count)); break }
        if s.hasSuffix("/") { s.removeLast() }
        if s.count > 70 { s = String(s.prefix(67)) + "…" }
        return s
    }

    /// The result as text: the completion on the first line (empty for none), followed by what Tab scopes the bar to
    /// ("\tid\tname\t#RRGGBB") when it does, then a line per row,
    /// "kind\ttab\turl\ttitle\tsubtitle" (tab: the tab's place, or -1).
    public static func lines(_ result: Result) -> String {
        func clean(_ s: String) -> String { s.replacingOccurrences(of: "\t", with: " ").replacingOccurrences(of: "\n", with: " ") }
        var out = [clean(result.completion ?? "")]
        if let scope = result.scope { out[0] += "\t" + [scope.id, scope.name, scope.color ?? ""].map(clean).joined(separator: "\t") }
        for r in result.rows {
            out.append([r.kind.rawValue, String(r.tab ?? -1), clean(r.url), clean(r.title), clean(r.subtitle)].joined(separator: "\t"))
        }
        return out.joined(separator: "\n")
    }

    /// Tabs as the shell gives them: a line each, "age\tid\turl\ttitle", age in seconds or -1 for never shown.
    public static func tabs(_ text: String) -> [Tab] {
        text.split(separator: "\n", omittingEmptySubsequences: true).map { line in
            let parts = line.split(separator: "\t", maxSplits: 3, omittingEmptySubsequences: false).map(String.init)
            let age = parts.first.flatMap(Double.init).flatMap { $0 < 0 ? nil : $0 }
            return Tab(title: parts.count > 3 ? parts[3] : "", url: parts.count > 2 ? parts[2] : "", age: age, id: parts.count > 1 ? parts[1] : "")
        }
    }
}

/// Sites the bar offers before they're visited (the Mac app's PopularDomains).
enum PopularDomains {
    static let list: [String] = [
        "google.com", "youtube.com", "github.com", "gmail.com", "mail.google.com", "docs.google.com", "drive.google.com",
        "calendar.google.com", "maps.google.com", "chatgpt.com", "claude.ai", "x.com", "twitter.com", "reddit.com",
        "wikipedia.org", "en.wikipedia.org", "amazon.com", "apple.com", "developer.apple.com", "netflix.com", "linkedin.com",
        "facebook.com", "instagram.com", "notion.so", "figma.com", "slack.com", "app.slack.com", "discord.com", "zoom.us",
        "vercel.com", "stackoverflow.com", "npmjs.com", "medium.com", "nytimes.com", "bbc.com", "spotify.com",
        "open.spotify.com", "dr.dk", "tv2.dk", "jysk.com", "jysk.dk", "stripe.com", "dashboard.stripe.com", "cloudflare.com",
        "aws.amazon.com", "console.cloud.google.com", "linear.app", "trello.com", "asana.com", "dropbox.com",
        "icloud.com", "twitch.tv", "pinterest.com", "ebay.com", "booking.com", "airbnb.com", "paypal.com",
        "convex.dev", "supabase.com", "openai.com", "platform.openai.com", "anthropic.com", "huggingface.co",
        "producthunt.com", "news.ycombinator.com", "arc.net", "tryspook.com", "kildahl.dk", "localhost:3000",
    ]
}

@_cdecl("argo_core_command_bar")
public func argo_core_command_bar(_ query: UnsafePointer<CChar>?, _ tabs: UnsafePointer<CChar>?, _ shown: Int,
                                  _ e: UnsafePointer<CChar>?, _ spaces: UnsafePointer<CChar>?,
                                  _ shownSpace: UnsafePointer<CChar>?, _ suggestions: Int32,
                                  _ scope: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let entries = string(spaces).split(separator: "\n").compactMap { line -> CommandBar.SpaceEntry? in
        let parts = line.split(separator: "\t", maxSplits: 1, omittingEmptySubsequences: false)
        guard parts.count == 2, !parts[0].isEmpty else { return nil }
        return CommandBar.SpaceEntry(id: String(parts[0]), title: String(parts[1]))
    }
    let shownID = string(shownSpace)
    if let scope = CommandBar.Scope(id: string(scope)) {
        return returned(CommandBar.lines(CommandBar.rows(for: string(query), in: scope, tabs: CommandBar.tabs(string(tabs)),
                                                         shown: shown >= 0 ? shown : nil, spaces: entries,
                                                         shownSpace: shownID.isEmpty ? nil : shownID)))
    }
    let result = CommandBar.rows(for: string(query), tabs: CommandBar.tabs(string(tabs)), shown: shown >= 0 ? shown : nil,
                                 history: History.newestFirst(), engine: engine(e), spaces: entries,
                                 shownSpace: shownID.isEmpty ? nil : shownID, suggestions: suggestions != 0,
                                 ranking: CommandRanking.data)
    return returned(CommandBar.lines(result))
}
