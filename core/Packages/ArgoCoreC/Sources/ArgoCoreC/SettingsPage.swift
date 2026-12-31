import ArgoCore
import Foundation

/// Windows' settings page (the Mac's Settings window, ⌘,): the settings Windows applies, in the Mac's sections, words
/// and order, each read from settings.json as the Mac loads it (AppSettings) and changed as the Mac's switch changes
/// it. A change keeps every other key of the file, including ones this Argo doesn't know.
public enum SettingsPage {
    public enum Kind: String, Sendable { case toggle, choice, button }

    public struct Row: Equatable, Sendable {
        public var section: String
        public var key: String
        public var kind: Kind
        /// "1" or "0" for a switch, the chosen option's value for a choice, empty for a button.
        public var value: String
        public var label: String
        public var detail: String
        /// A choice's options (value, label), or a button's title as its one option's label.
        public var options: [(String, String)] = []

        public static func == (a: Row, b: Row) -> Bool {
            a.section == b.section && a.key == b.key && a.kind == b.kind && a.value == b.value && a.label == b.label
                && a.detail == b.detail && a.options.map { "\($0.0)=\($0.1)" } == b.options.map { "\($0.0)=\($0.1)" }
        }
    }

    static func bit(_ on: Bool) -> String { on ? "1" : "0" }

    /// The page's rows for settings.json's text (nil: no file yet, the Mac's defaults).
    /// `sync` gives Settings ▸ Sync's, `profile` the folder of the profile whose downloads the page sets.
    public static func rows(_ json: String?, sync: SettingsSyncing = SettingsSyncing(), profile: String = "") -> [Row] {
        let s = settingsLoaded(json).settings
        let profileID = DownloadLocations.profileID(profile)
        let downloads = s.downloadLocation(profileID: profileID)
        let first: [Row] = [
            Row(section: "Search", key: "searchEngine", kind: .choice, value: s.searchEngine.rawValue,
                label: "Search engine", detail: "", options: SearchEngine.allCases.map { ($0.rawValue, $0.label) }),
            Row(section: "Search", key: "searchSuggestions", kind: .toggle, value: bit(s.searchSuggestions),
                label: "Include search engine suggestions",
                detail: "While you type in the address bar, what you type goes to the search engine for its suggestions."),
            Row(section: "Content blocking", key: "blockAdsAndTrackers", kind: .toggle, value: bit(s.blocksAdsAndTrackers),
                label: "Block ads and trackers",
                detail: "Ads and trackers are stopped before they leave your PC, so pages load less and sooner."),
            Row(section: "Content blocking", key: "adBlockingLevel", kind: .choice,
                value: s.adBlockingLevel == .strict ? "strict" : "standard", label: "Blocking",
                detail: "Strict also hides overlays and social widgets and stops less common trackers. It can break some sites.",
                options: [("standard", "Standard"), ("strict", "Strict")]),
            Row(section: "Content blocking", key: "blockCookieBanners", kind: .toggle, value: bit(s.blockCookieBanners),
                label: "Block cookie banners",
                detail: "Cookie banners from the common consent tools are hidden on pages you open after the change."),
            Row(section: "Content blocking", key: "blockListsOpen", kind: .button, value: "", label: "Block lists",
                detail: "Pick lists one by one, add a list by its address or write your own filters.",
                options: [("", "Advanced…")]),
            Row(section: "Connection security", key: "httpsOnly", kind: .toggle, value: bit(s.httpsOnly),
                label: "Always use secure connections",
                detail: "Pages load over HTTPS. Before opening a public site that doesn’t support it, Argo warns you first. "
                    + "Addresses on your own network, such as 192.168… or a .local name, load as they are."),
            Row(section: "Speed", key: "lookout", kind: .toggle, value: bit(s.lookout),
                label: "Load pages before you click",
                detail: "When you rest on a link, its page starts loading early. Argo decides on this PC and sends nothing "
                    + "anywhere. It never runs in incognito windows, on links that sign out, delete or pay, or while your PC "
                    + "saves battery or data. Turn it off for one site with Load Pages Early on This Site in the address bar."),
            Row(section: "Speed", key: "thirdPartiesWait", kind: .toggle, value: bit(s.thirdPartiesWait),
                label: "Load the page first",
                detail: "Videos, maps and posts from other sites wait as a quiet box until you click them or the page has "
                    + "settled. Turn it off for one site with Load the Page First on This Site in the address bar."),
            Row(section: "Tabs and Favorites", key: "sharedFavorites", kind: .toggle, value: bit(s.sharedFavorites),
                label: "Share Favorites across Spaces",
                detail: "Spaces on the same profile show the same Favorites. Turning it on combines their Favorites; "
                    + "turning it off gives each Space its own copy."),
            Row(section: "Tabs and Favorites", key: "openLinksInForeground", kind: .toggle, value: bit(s.openLinksInForeground),
                label: "Switch to links opened in new tabs",
                detail: "Switch to the new tab when you choose Open Link in New Tab. You can still Ctrl-click to open a "
                    + "link in the background or Ctrl+Shift-click to switch to it."),
            Row(section: "Tabs and Favorites", key: "reopenClosedTabCurrentSpaceOnly", kind: .toggle,
                value: bit(s.reopenClosedTabCurrentSpaceOnly), label: "Reopen tabs from this Space only",
                detail: "Restore Last Closed Tab brings back the tab you closed last in the Space you’re in."),
            // The Mac's Settings ▸ Links ▸ Peek.
            Row(section: "Links", key: "peekOnShiftClick", kind: .toggle, value: bit(s.peekOnShiftClick),
                label: "Open a Peek window when clicking on links with Shift held",
                detail: "Peek is a way to preview a link without opening a new tab. Esc closes it, and Ctrl+O opens it as a tab."),
            Row(section: "Links", key: "peekLinksToOtherSites", kind: .toggle, value: bit(s.peekLinksToOtherSites),
                label: "Open a Peek window when clicking on links to other sites",
                detail: "This only affects Favorites and Pinned tabs."),
            Row(section: "Links", key: "peekInEveryTab", kind: .toggle, value: bit(s.peekInEveryTab),
                label: "Peek at links to other sites in every tab",
                detail: "Today tabs peek too, while the switch above is on."),
            Row(section: "Links", key: "peekExpandInSourceTab", kind: .toggle, value: bit(s.peekExpandInSourceTab),
                label: "Ctrl-click Open as Tab to stay in the tab",
                detail: "The page you’re peeking at opens in the tab you peeked from. Back takes that tab to where it was."),
            Row(section: "Links", key: "autoHidePeekToolbar", kind: .toggle, value: bit(s.autoHidePeekToolbar),
                label: "Hide the Peek toolbar until you need it",
                detail: "Move the pointer to the top of a Peek to bring it back."),
            Row(section: "Links", key: "backgroundTabsBelowCurrent", kind: .toggle, value: bit(s.backgroundTabsBelowCurrent),
                label: "Open background tabs below the current tab",
                detail: "A link you Ctrl-click or middle-click opens right below the tab you’re reading, in the order you open "
                    + "them, instead of with your other new tabs. Links from pinned tabs and favorites still open with your new tabs."),
            // The Mac's Settings ▸ Tabs ▸ Memory; its Sites… list is the bar's Keep This Site Active here.
            Row(section: "Links", key: "linkRoutesOpen", kind: .button, value: "", label: "Links from other apps",
                detail: "Choose the space or window they open in, for each site.", options: [("", "Air Traffic Control…")]),
            Row(section: "Memory", key: "tabSleepTimerEnabled", kind: .toggle, value: bit(s.tabSleepTimerEnabled),
                label: "Free memory from unused tabs",
                detail: "A tab you haven’t used for a while is forced out of memory and reloads when you open it. Tabs "
                    + "playing sound, recording or holding text you typed stay in memory."),
            Row(section: "Memory", key: "tabSleepAfter", kind: .choice, value: s.tabSleepAfter.rawValue,
                label: "After", detail: "From 4 hours on, the 10 tabs you used last stay in memory too.",
                options: TabSleepThreshold.allCases.map { ($0.rawValue, $0.label) }),
            Row(section: "Memory", key: "tabSleepOnMemoryPressure", kind: .toggle, value: bit(s.tabSleepOnMemoryPressure),
                label: "Free memory when the PC runs short",
                detail: "While Windows is short of memory, the tabs hidden longest are forced out of it, a few at a time. "
                    + "Keep This Site Active in the address bar keeps a site’s tabs in memory."),
            // The Mac's View ▸ Appearance for websites (Arc's), which Windows has no menu bar for.
            Row(section: "Appearance", key: "websiteAppearance", kind: .choice, value: s.websiteAppearance.rawValue,
                label: "Website appearance",
                detail: "Pages that offer light and dark looks show the one picked here; Automatic follows Windows.",
                options: WebsiteAppearance.allCases.map { ($0.rawValue, $0.title) }),
            // The Mac's Settings ▸ Tabs: the window's layout in a mirror (SidebarSide). Windows keeps its own buttons
            // where every window has them.
            Row(section: "Appearance", key: "sidebarOnRight", kind: .toggle, value: bit(s.sidebarSide == .right),
                label: "Sidebar on the right", detail: "The sidebar sits on the right of the window, and pages on its left."),
            // The Mac's Settings ▸ Tabs ▸ Address bar, and its toolbar that hides (ToolbarAutoHide).
            Row(section: "Appearance", key: "showToolbar", kind: .toggle, value: bit(s.showToolbar),
                label: "Toolbar above the page",
                detail: "The address bar, Back, Forward, Reload and the menu sit above the page instead of in the sidebar."),
            Row(section: "Appearance", key: "autoHideToolbar", kind: .toggle, value: bit(s.autoHideToolbar),
                label: "Hide the toolbar until you need it",
                detail: "Move the pointer to the top of the page to bring it back, or press Ctrl+L to edit the address. "
                    + "Needs the toolbar above the page."),
            // Settings ▸ Max: off until turned on. Without an on-device model Argo answers with the page's own passages.
            Row(section: "Max", key: "askOnPage", kind: .toggle, value: bit(s.askOnPage),
                label: "Ask About This Page",
                detail: "Ask about a page, or summarize it, from the menu or a right-click. Pinch a page inward on a "
                    + "touchpad to summarize it. Argo shows the passages from the page "
                    + "that answer it. It reads the page on this PC and sends nothing anywhere."),
            Row(section: "Max", key: "instantLinks", kind: .toggle, value: bit(s.instantLinks),
                label: InstantLinks.settingsTitle, detail: InstantLinks.settingsDetail),
            Row(section: "Max", key: "fiveSecondPreviews", kind: .toggle, value: bit(s.fiveSecondPreviews),
                label: "5-Second Previews",
                detail: "Instant summaries appear when you hover over links on certain websites. Or hold Shift while "
                    + "hovering to preview any link."),
            Row(section: "Max", key: "tidyTabs", kind: .toggle, value: bit(s.tidyTabs),
                label: "Tidy Tabs",
                detail: "Press Tidy under your pinned tabs to let your Sidebar organize itself whenever you have six or "
                    + "more Today Tabs."),
            Row(section: "Max", key: "tidyTabTitles", kind: .toggle, value: bit(s.tidyTabTitles),
                label: "Tidy Tab Titles",
                detail: "Have your tabs automatically renamed with tidier, shorter titles when you Pin them."),
            Row(section: "Max", key: "tidyDownloads", kind: .toggle, value: bit(s.tidyDownloads),
                label: "Tidy Downloads",
                detail: "Keep your many files more organized with smartly renamed downloads, and make them a little "
                    + "easier to find later."),
        ]
        let last: [Row] = [
            Row(section: "Data", key: "clearHistory", kind: .button, value: "", label: "Clear browsing data",
                detail: "Delete the pages you visited and the tabs you closed in a time you choose.",
                options: [("", "Clear…")]),
            Row(section: "Data", key: "exportSpaces", kind: .button, value: "", label: "Export spaces and pinned tabs",
                detail: "Save every space’s favorites, pinned tabs and folders as a bookmarks file that Chrome, Edge, Firefox and "
                    + "other browsers can import.", options: [("", "Export…")]),
            Row(section: "Advanced", key: "restoreWindows", kind: .toggle, value: bit(s.restoreWindows),
                label: "When opening Argo, restore windows from previous session",
                detail: "Every window open when Argo closed opens again, each on its space, where it was."),
            Row(section: "Advanced", key: "startOnNewTab", kind: .toggle, value: bit(s.startOnNewTab),
                label: "Start on a new tab",
                detail: "When Argo opens, it starts on a new tab instead of the tab you used last."),
            Row(section: "Advanced", key: "warnBeforeQuitting", kind: .toggle, value: bit(s.warnBeforeQuitting),
                label: "Warn before quitting",
                detail: "Argo asks before Quit, or its last window closing, ends it."),
            Row(section: "Advanced", key: "autoPictureInPicture", kind: .toggle, value: bit(s.autoPictureInPicture),
                label: "Enable Picture in Picture when you leave a video tab",
                detail: "A video playing with sound goes on in a small window over your other tabs, and comes back when its "
                    + "tab does. Site Controls (Ctrl+E) turns it off for one site."),
            Row(section: "Downloads", key: "downloadFolderOpen", kind: .button, value: "", label: "Download location",
                detail: DownloadLocations.shown(downloads).map { "Files are saved in \($0)." } ?? "Files are saved in your Downloads folder.",
                options: [("", "Change…")]),
            Row(section: "Downloads", key: "downloadAsk", kind: .toggle, value: bit(downloads.askWhereToSave),
                label: "Ask where to save each file",
                detail: "Both are for the profile of the space you’re in."),
            Row(section: "Today tabs", key: "autoArchive", kind: .choice, value: archiveChoice(s.autoArchive(profileID: profileID)),
                label: "Archive tabs after",
                detail: "Tabs you haven’t used for this long leave Today for the archive, in the profile of the space you’re in.",
                options: AutoArchiveThreshold.allCases.map { ($0.rawValue, $0.label) } + [("never", "Never")]),
            Row(section: "Split View", key: "splitMorePanes", kind: .toggle, value: bit(s.splitMorePanes),
                label: "More than four panes in a split", detail: "Up to eight."),
            Row(section: "Split View", key: "splitMiddleClickAddsPane", kind: .toggle, value: bit(s.splitMiddleClickAddsPane),
                label: "Middle-click a link in a split to add a pane",
                detail: "The link opens beside the page. Outside a split it still opens a tab behind the page."),
            // The Mac's Settings ▸ Links ▸ Little Window, ⌥⌘ in Windows' keys.
            Row(section: "Little Window", key: "littleWindowOnOptionCommandClick", kind: .toggle,
                value: bit(s.littleWindowOnOptionCommandClick), label: "Open a Little Window when clicking a link with Ctrl+Alt held",
                detail: "Off, a Ctrl+Alt click opens the link in Split View."),
            Row(section: "Little Window", key: "littleWindowArchiveAfter", kind: .choice, value: s.littleWindowArchiveAfter.rawValue,
                label: "Close Little Windows after", detail: "One you haven’t used for this long closes.",
                options: LittleWindowArchive.allCases.map { ($0.rawValue, $0.label) }),
            Row(section: "Little Window", key: "autoHideLittleWindowToolbar", kind: .toggle, value: bit(s.autoHideLittleWindowToolbar),
                label: "Hide the Little Window toolbar until you need it",
                detail: "Move the pointer to the top of the window to bring it back, or press Ctrl+L to edit the address."),
            // The Mac's Settings ▸ General ▸ Show Previews.
            Row(section: "Previews", key: "folderPreviews", kind: .toggle, value: bit(s.folderPreviews),
                label: "Show what’s in a folder",
                detail: "Rest the pointer on a closed folder to search its tabs and go to one."),
            Row(section: "Previews", key: "recentPagesPreviews", kind: .toggle, value: bit(s.recentPagesPreviews),
                label: "Show recent pages on Linear, Notion and Figma",
                detail: "Rest the pointer on a favorite or pinned tab of theirs. The list comes from your history on this PC."),
            Row(section: "Previews", key: "favoritePreviews", kind: .toggle, value: bit(s.favoritePreviews),
                label: "Show new mail from Gmail",
                detail: "Rest the pointer on a Gmail tab. Argo asks Gmail then, with your sign-in there."),
            Row(section: "Previews", key: "calendarHoverPreview", kind: .toggle, value: bit(s.liveCalendar && s.calendarHoverPreview),
                label: "Show today from Google Calendar",
                detail: "Rest the pointer on a Google Calendar tab to see what’s left of today and join a call."),
            Row(section: "Previews", key: "notionCalendarPreviews", kind: .toggle, value: bit(s.notionCalendarPreviews),
                label: "Show today from Notion Calendar",
                detail: "The same on a Notion Calendar tab, whose events come from your Google Calendar."),
            Row(section: "Previews", key: "calendarTimeToNextMeeting", kind: .toggle, value: bit(s.liveCalendar && s.calendarTimeToNextMeeting),
                label: "Show the time to your next meeting",
                detail: "On a Google Calendar favorite or pinned tab. Argo asks Google every five minutes, with your sign-in there."),
            Row(section: "Previews", key: "outlookMailPreviews", kind: .toggle, value: bit(s.outlookMailPreviews),
                label: "Show new mail from Outlook",
                detail: "Rest the pointer on an Outlook tab. Argo asks Outlook then, with your sign-in there."),
            Row(section: "Previews", key: "outlookCalendarPreviews", kind: .toggle, value: bit(s.outlookCalendarPreviews),
                label: "Show today from Outlook Calendar", detail: "The same on an Outlook Calendar tab."),
            Row(section: "Command bar", key: "newDocument", kind: .choice, value: s.newDocumentApp(profileID: profileID)?.rawValue ?? "none",
                label: "New documents",
                detail: "The command bar gets a command that makes one, in the profile of the space you’re in.",
                options: [("none", "None")] + NewDocumentApp.allCases.map { ($0.rawValue, $0.name) }),
            Row(section: "Command bar", key: "commandBarCurrentSpaceOnly", kind: .toggle, value: bit(s.commandBarCurrentSpaceOnly),
                label: "Only this space’s tabs",
                detail: "The command bar finds open tabs in the space you’re in, not in all your spaces."),
            // The Mac's bundled Argo Proof, on by default as its extension is; nothing is checked until asked or a site
            // is turned on.
            Row(section: "Argo Proof", key: "argoProof", kind: .toggle, value: bit(Proof.on(settings: json)),
                label: "Check writing with Argo Proof",
                detail: "Press Alt+Shift+P in a draft to check it on this PC, or Alt+Shift+R to fix the words you "
                    + "selected. Check Writing on This Site in the bar checks a site by itself."),
            Row(section: "Agents in Argo", key: "agentsOpen", kind: .button, value: "", label: "Agents in Argo",
                detail: "Let AI agents on this PC, such as Claude Code and Cursor, work in your tabs. Off until you turn it on.",
                options: [("", "Agents…")]),
            Row(section: "Shortcuts", key: "shortcutsOpen", kind: .button, value: "", label: "Keyboard shortcuts",
                detail: "Change the keys for your favorite actions, or give keys to a command that has none.",
                options: [("", "Change…")]),
        ]
        return first + last + sync.rows()
    }

    /// settings.json's text with `key` set to `value` as the page's control gives it ("1"/"0", or an option), every
    /// other key kept; nil for a key or value the page doesn't have. sharedFavorites also reshapes sidebar.json,
    /// which SharedFavorites does.
    public static func setting(_ key: String, to value: String, in json: String?) -> String? {
        // The bar's Allow Pop-ups on This Site and the pop-up menu's Always Allow: `value` is the page.
        if key == "popupsSite" { return PopupBlocker.toggled(page: value, settings: json) }
        // Settings ▸ Argo Proof, and the bar's Check Writing on This Site (`value` is the page): settings.json keys the
        // Mac's Argo reads past.
        if key == "argoProof" { return value == "1" || value == "0" ? Proof.turned(value == "1", settings: json) : nil }
        if key == "proofSite" { return Proof.toggledSite(page: value, settings: json) }
        var s = settingsLoaded(json).settings
        func on() -> Bool? { value == "1" ? true : value == "0" ? false : nil }
        switch key {
        case "searchEngine":
            guard let engine = SearchEngine(rawValue: value) else { return nil }
            s.searchEngine = engine
        case "websiteAppearance":
            guard let appearance = WebsiteAppearance(rawValue: value) else { return nil }
            s.websiteAppearance = appearance
        case "linkRoutes": guard let edited = LinkRoutes.saving(value, in: s) else { return nil }; s = edited
        case "sidebarOnRight": guard let v = on() else { return nil }; s.sidebarSide = v ? .right : .left
        case "showToolbar": guard let v = on() else { return nil }; s.showToolbar = v
        case "autoHideToolbar": guard let v = on() else { return nil }; s.autoHideToolbar = v
        case "searchSuggestions": guard let v = on() else { return nil }; s.searchSuggestions = v
        case "blockAdsAndTrackers": guard let v = on() else { return nil }; s.blocksAdsAndTrackers = v
        case "adBlockingLevel":
            guard value == "standard" || value == "strict" else { return nil }
            s.adBlockingLevel = value == "strict" ? .strict : .standard
        case "blockCookieBanners": guard let v = on() else { return nil }; s.blockCookieBanners = v
        case "httpsOnly": guard let v = on() else { return nil }; s.httpsOnly = v
        case "sharedFavorites": guard let v = on() else { return nil }; s.sharedFavorites = v
        case "autoPictureInPicture": guard let v = on() else { return nil }; s.autoPictureInPicture = v
        // The site controls' Automatic Picture in Picture row: `value` is the page, whose site gets a choice of its own.
        case "autoPictureInPictureSite":
            guard AppSettings.filterHost(value) != nil else { return nil }
            s.toggleAutoPictureInPicture(url: value)
        case "startOnNewTab": guard let v = on() else { return nil }; s.startOnNewTab = v
        case "warnBeforeQuitting": guard let v = on() else { return nil }; s.warnBeforeQuitting = v
        case "reopenClosedTabCurrentSpaceOnly": guard let v = on() else { return nil }; s.reopenClosedTabCurrentSpaceOnly = v
        case "backgroundTabsBelowCurrent": guard let v = on() else { return nil }; s.backgroundTabsBelowCurrent = v
        case "downloadFolder", "downloadAsk": guard DownloadLocations.set(key, value, in: &s) else { return nil }
        // "<profile>|<how long>|<the other profiles, by commas>", which keep the timer they had when Default's changes.
        case "autoArchive":
            let parts = value.split(separator: "|", omittingEmptySubsequences: false).map(String.init)
            guard parts.count == 3 else { return nil }
            let choice: AutoArchiveChoice
            if parts[1] == "never" { choice = .never } else {
                guard let threshold = AutoArchiveThreshold(rawValue: parts[1]) else { return nil }
                choice = .after(threshold)
            }
            s.setAutoArchive(choice, profileID: DownloadLocations.profileID(parts[0]),
                             otherProfiles: parts[2].split(separator: ",").compactMap { DownloadLocations.profileID(String($0)) })
        case "splitMorePanes": guard let v = on() else { return nil }; s.splitMorePanes = v
        case "splitMiddleClickAddsPane": guard let v = on() else { return nil }; s.splitMiddleClickAddsPane = v
        case "littleWindowOnOptionCommandClick": guard let v = on() else { return nil }; s.littleWindowOnOptionCommandClick = v
        case "littleWindowArchiveAfter":
            guard let v = LittleWindowArchive(rawValue: value) else { return nil }
            s.littleWindowArchiveAfter = v
        case "folderPreviews": guard let v = on() else { return nil }; s.folderPreviews = v
        case "recentPagesPreviews": guard let v = on() else { return nil }; s.recentPagesPreviews = v
        case "peekExpandInSourceTab": guard let v = on() else { return nil }; s.peekExpandInSourceTab = v
        case "notionCalendarPreviews": guard let v = on() else { return nil }; s.notionCalendarPreviews = v
        // "<profile>|<app>", or "none" for no command.
        case "newDocument":
            let parts = value.split(separator: "|", omittingEmptySubsequences: false).map(String.init)
            guard parts.count == 2 else { return nil }
            let app = NewDocumentApp(rawValue: parts[1])
            guard app != nil || parts[1] == "none" else { return nil }
            s.setNewDocumentApp(app, profileID: DownloadLocations.profileID(parts[0]))
        case "favoritePreviews": guard let v = on() else { return nil }; s.favoritePreviews = v
        case "calendarHoverPreview":
            guard let v = on() else { return nil }
            // Live Calendar, off on a Mac, is both of them: turning one on leaves the other off.
            if v && !s.liveCalendar { (s.liveCalendar, s.calendarTimeToNextMeeting) = (true, false) }
            s.calendarHoverPreview = v
        case "calendarTimeToNextMeeting":
            guard let v = on() else { return nil }
            if v && !s.liveCalendar { (s.liveCalendar, s.calendarHoverPreview) = (true, false) }
            s.calendarTimeToNextMeeting = v
        case "autoHidePeekToolbar": guard let v = on() else { return nil }; s.autoHidePeekToolbar = v
        case "autoHideLittleWindowToolbar": guard let v = on() else { return nil }; s.autoHideLittleWindowToolbar = v
        case "outlookMailPreviews": guard let v = on() else { return nil }; s.outlookMailPreviews = v
        case "outlookCalendarPreviews": guard let v = on() else { return nil }; s.outlookCalendarPreviews = v
        case "commandBarCurrentSpaceOnly": guard let v = on() else { return nil }; s.commandBarCurrentSpaceOnly = v
        case "restoreWindows": guard let v = on() else { return nil }; s.restoreWindows = v
        case "openLinksInForeground": guard let v = on() else { return nil }; s.openLinksInForeground = v
        case "tabSleepTimerEnabled": guard let v = on() else { return nil }; s.tabSleepTimerEnabled = v
        case "tabSleepOnMemoryPressure": guard let v = on() else { return nil }; s.tabSleepOnMemoryPressure = v
        case "tabSleepAfter":
            guard let after = TabSleepThreshold(rawValue: value) else { return nil }
            s.tabSleepAfter = after
        // The first launch's welcome is done (Welcome.isDue), under the Mac's name for it.
        case "welcomed": guard let v = on() else { return nil }; s.hasSeenImportPrompt = v
        // The bar's Keep This Site Active: `value` is the page, whose site goes into or out of keepActiveSites.
        case "keepActiveSite":
            guard value.hasPrefix("http"), let host = AppSettings.filterHost(value) else { return nil }
            if s.keepsActive(url: value) {
                s.keepActiveSites.removeAll { $0.matches(url: value) }
            } else if s.addKeepActiveSite(host) == nil {
                return nil
            }
        case "peekOnShiftClick": guard let v = on() else { return nil }; s.peekOnShiftClick = v
        case "peekLinksToOtherSites": guard let v = on() else { return nil }; s.peekLinksToOtherSites = v
        case "peekInEveryTab": guard let v = on() else { return nil }; s.peekInEveryTab = v
        case "lookout": guard let v = on() else { return nil }; s.lookout = v
        case "thirdPartiesWait": guard let v = on() else { return nil }; s.thirdPartiesWait = v
        case "askOnPage": guard let v = on() else { return nil }; s.askOnPage = v
        case "tidyTabs": guard let v = on() else { return nil }; s.tidyTabs = v
        case "instantLinks": guard let v = on() else { return nil }; s.instantLinks = v
        case "fiveSecondPreviews": guard let v = on() else { return nil }; s.fiveSecondPreviews = v
        case "tidyTabTitles": guard let v = on() else { return nil }; s.tidyTabTitles = v
        case "tidyDownloads": guard let v = on() else { return nil }; s.tidyDownloads = v
        // The bar's Load the Page First on This Site, the Mac's site menu row: `value` is the page, whose host goes
        // into or out of thirdPartiesWaitOffHosts.
        case "thirdPartiesSite":
            guard let host = AppSettings.filterHost(value) else { return nil }
            s.toggleThirdPartiesWait(on: host)
        // The site controls' Ad Blocking row (the Mac's site menu): `value` is the page, whose host goes into or out of
        // pausedFilterHosts.
        case "filtersSite":
            guard let host = AppSettings.filterHost(value) else { return nil }
            s.toggleFilters(on: host)
        // The bar's Load Pages Early on This Site: `value` is the page, whose host goes into or out of lookoutOffHosts.
        case "lookoutSite":
            guard let host = AppSettings.filterHost(value) else { return nil }
            s.toggleLookout(on: host)
        // The bar's Extra Protection on This Site, the Mac's site menu row: `value` is the page, whose site goes into or
        // out of siteShieldOffSites.
        case "siteShieldSite":
            guard SiteShield.site(of: value) != nil, value.hasPrefix("http") else { return nil }
            s.toggleSiteShield(on: value)
        // The bar's Toggle Developer Mode for this Site: `value` is the page, whose site goes into or out of
        // developerHosts (or, for localhost, disabledDefaultDeveloperHosts).
        case "developerSite":
            guard AppSettings.siteKey(for: value) != nil, value.hasPrefix("http") else { return nil }
            s.toggleDeveloperMode(url: value)
        // Hide from Library on a picture or video: `value` is its path, which goes into mediaHidden.
        case "mediaHide":
            guard !value.isEmpty else { return nil }
            if !s.mediaHidden.contains(value) { s.mediaHidden.append(value) }
        default: return nil
        }
        return written(s, over: json)
    }

    static func archiveChoice(_ choice: AutoArchiveChoice) -> String {
        if case .after(let threshold) = choice { return threshold.rawValue }
        return "never"
    }

    /// settings.json's text with the settings `s`: only what differs from what `json` loads as goes into the file, so
    /// keys this Argo doesn't know stay.
    static func written(_ s: AppSettings, over json: String?) -> String? {
        let before = encoded(settingsLoaded(json).settings)
        var object: [String: Any] = [:]
        if let json, let read = try? JSONSerialization.jsonObject(with: Data(json.utf8)) as? [String: Any] { object = read }
        let after = encoded(s)
        for (k, v) in after where !same(before[k], v) { object[k] = v }
        // The Mac's one-time move to "Only this space’s tabs" passes over a choice in a file without its mark.
        if !same(before["commandBarCurrentSpaceOnly"], after["commandBarCurrentSpaceOnly"] ?? true) { object["commandBarScopeMigrated"] = true }
        // Nor does a file without this mark say whether the toolbar shows (migrateToolbarDefault).
        if !same(before["showToolbar"], after["showToolbar"] ?? false) { object["toolbarDefaultMigrated"] = true }
        for k in before.keys where after[k] == nil { object.removeValue(forKey: k) }
        guard let data = try? JSONSerialization.data(withJSONObject: object, options: [.prettyPrinted, .sortedKeys]) else {
            return nil
        }
        return String(decoding: data, as: UTF8.self)
    }

    static func encoded(_ s: AppSettings) -> [String: Any] {
        guard let data = try? Store.encoder.encode(s),
              let object = try? JSONSerialization.jsonObject(with: data) as? [String: Any] else { return [:] }
        return object
    }

    static func same(_ a: Any?, _ b: Any) -> Bool {
        guard let a else { return false }
        return (a as? NSObject)?.isEqual(b) ?? false
    }

    /// The rows as lines: section, key, kind, value, label, detail and options ("value=label" joined by "|"),
    /// separated by tabs.
    public static func lines(_ json: String?, sync: SettingsSyncing = SettingsSyncing(), profile: String = "") -> String {
        rows(json, sync: sync, profile: profile).map { r in
            [r.section, r.key, r.kind.rawValue, r.value, r.label, r.detail,
             r.options.map { "\($0.0)=\($0.1)" }.joined(separator: "|")].joined(separator: "\t")
        }.joined(separator: "\n")
    }
}

/// The settings page (ABI 34): its rows for settings.json's text (NULL: none), as SettingsPage.lines, with the downloads
/// of the profile whose folder is `profile` (ABI 100).
@_cdecl("argo_core_settings_page")
public func argo_core_settings_page(_ json: UnsafePointer<CChar>?, _ profile: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let text = json.map { String(cString: $0) }, folder = string(profile)
    return returned(SharedSync.with { SettingsPage.lines(text, sync: $0, profile: folder) })
}

/// settings.json's text with `key` set to `value`, or "" for a key or value the page doesn't have.
@_cdecl("argo_core_settings_set")
public func argo_core_settings_set(_ json: UnsafePointer<CChar>?, _ key: UnsafePointer<CChar>?,
                                   _ value: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(SettingsPage.setting(string(key), to: string(value), in: json.map { String(cString: $0) }) ?? "")
}
