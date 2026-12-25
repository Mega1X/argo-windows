import ArgoCore
import Foundation

/// Argo's first launch, the Mac's onboarding (ImportFlow, OnboardingSteps) on Windows: opening links, privacy, another
/// browser's bookmarks and tabs, favorites and the space's colour. The steps are Argo's own page (WelcomePageUrl); what
/// it may offer and change is decided here.
public enum Welcome {
    /// A fresh install, until the welcome has been finished or closed (AppDelegate.needsOnboarding).
    public static func isDue(settings: String?, sidebar: SidebarDocument) -> Bool {
        let tabs = sidebar.items.filter { $0.tab != nil }.count
        return !settingsLoaded(settings).settings.hasSeenImportPrompt && tabs <= 2
    }

    public struct Site: Equatable, Sendable {
        public let name: String, url: String
        var host: String { Welcome.host(url) }
    }

    static func host(_ url: String) -> String { LittleAddress.host(of: url) ?? url }

    /// The Mac's presetPins. No browser's history is read to pick others: only what the person asks to import is.
    public static let sites = [
        Site(name: "Gmail", url: "https://mail.google.com/"), Site(name: "Calendar", url: "https://calendar.google.com/"),
        Site(name: "Slack", url: "https://app.slack.com/"), Site(name: "Notion", url: "https://www.notion.so/"),
        Site(name: "GitHub", url: "https://github.com/"), Site(name: "Figma", url: "https://www.figma.com/"),
        Site(name: "YouTube", url: "https://www.youtube.com/"), Site(name: "Spotify", url: "https://open.spotify.com/"),
        Site(name: "Drive", url: "https://drive.google.com/"), Site(name: "Docs", url: "https://docs.google.com/"),
        Site(name: "Linear", url: "https://linear.app/"), Site(name: "Canva", url: "https://www.canva.com/"),
    ]

    /// The sites offered once a browser was imported: `visited` first, then the usual ones, twelve in all.
    public static func sites(visited: [Site]) -> [(site: Site, visited: Bool)] {
        let hosts = Set(visited.map(\.host))
        return Array((visited.map { ($0, true) } + sites.filter { !hosts.contains($0.host) }.map { ($0, false) }).prefix(12))
    }

    /// The settings its switches change, in the page's order, with the settings page's keys.
    static let privacy = [
        ("blockAdsAndTrackers", "Block ads and trackers", "Matched on this PC, before a request is sent."),
        ("blockCookieBanners", "Block cookie banners", "Hides the ones from the common consent tools."),
        ("httpsOnly", "Always use secure connections", "Asks before opening a site without one."),
    ]

    /// What the page shows. `browsers`: "name<TAB>profiles" lines; `offersDefault`: Windows can be asked to open links with
    /// Argo, and doesn't yet.
    public static func state(settings: String?, browsers: String, offersDefault: Bool) -> String {
        let rows = SettingsPage.rows(settings)
        func on(_ key: String) -> Bool { rows.first { $0.key == key }?.value == "1" }
        let found: [[String: Any]] = browsers.split(separator: "\n").map { line in
            let parts = line.split(separator: "\t", omittingEmptySubsequences: false)
            let count = parts.count > 1 ? Int(parts[1]) ?? 1 : 1
            if hasSpaces(String(parts[0])) { return ["name": String(parts[0]), "detail": "Its spaces, with their favorites and tabs"] }
            return ["name": String(parts[0]), "detail": count == 1 ? "Becomes a space" : "\(count) profiles, a space for each"]
        }
        let state: [String: Any] = [
            "offersDefault": offersDefault, "browsers": found,
            "privacy": privacy.map { ["key": $0.0, "name": $0.1, "detail": $0.2, "on": on($0.0)] as [String: Any] },
            "sites": sites.map(\.name), "colors": [ThemeEditor.presets[0], ThemeEditor.presets[1]], "right": on("sidebarOnRight"),
        ]
        guard let data = try? JSONSerialization.data(withJSONObject: state, options: [.sortedKeys]) else { return "{}" }
        return String(decoding: data, as: UTF8.self)
    }

    /// Whether the page may change this setting, to `value`.
    public static func mayChange(_ key: String, _ value: String) -> Bool {
        (value == "0" || value == "1") && (key == "sidebarOnRight" || privacy.contains { $0.0 == key })
    }

    /// A browser whose spaces come over as they are.
    static func hasSpaces(_ browser: String) -> Bool { browser == "Arc" || browser == "Zen" }

    /// "Brought over 12 bookmarks and 3 open tabs from Chrome."
    public static func imported(bookmarks: Int, tabs: Int, from browser: String) -> String {
        func count(_ n: Int, _ noun: String) -> String { "\(n) \(noun)\(n == 1 ? "" : "s")" }
        guard bookmarks > 0 || tabs > 0 else { return "\(browser) had nothing to bring over." }
        let parts = [bookmarks > 0 ? count(bookmarks, hasSpaces(browser) ? "pinned tab" : "bookmark") : nil, tabs > 0 ? count(tabs, "open tab") : nil].compactMap { $0 }
        return "Brought over \(parts.joined(separator: " and ")) from \(browser)."
    }

    /// The picked sites (places in `offered`, by commas) at the end of the space's favorites, leaving out ones it has.
    public static func addingFavorites(_ picked: String, of offered: [Site] = sites, space: UUID?, to document: SidebarDocument,
                                       now: Date = Date()) -> SidebarDocument {
        guard let space = document.spaces.first(where: { $0.id == space }),
              let list = document.items.firstIndex(where: { $0.id == space.favoritesContainerID }) else { return document }
        var document = document
        var there = Set(document.items.filter { $0.parentID == space.favoritesContainerID }.compactMap { $0.tab.map { host($0.url) } })
        for index in picked.split(separator: ",").compactMap({ Int($0) }) where offered.indices.contains(index) {
            let site = offered[index]
            guard there.insert(site.host).inserted else { continue }
            var tab = SidebarItem.tab(site.url, title: site.name, parent: space.favoritesContainerID)
            tab.title = site.name
            tab.createdAt = now
            if case .tab(var data) = tab.data {
                data.makeCurrentPageHome()
                data.timeLastActiveAt = now
                tab.data = .tab(data)
            }
            document.items.append(tab)
            document.items[list].children.append(tab.id)
        }
        return document
    }
}

/// 1 on a first launch, until the welcome is done (ABI 102).
@_cdecl("argo_core_welcome_due")
public func argo_core_welcome_due(_ settings: UnsafePointer<CChar>?, _ sidebar: UnsafePointer<CChar>?) -> Int32 {
    Welcome.isDue(settings: settings.map { String(cString: $0) }, sidebar: document(sidebar)) ? 1 : 0
}

/// The welcome page's state, from settings.json, "name<TAB>profiles" lines of browsers, and whether to offer the default browser.
@_cdecl("argo_core_welcome_state")
public func argo_core_welcome_state(_ settings: UnsafePointer<CChar>?, _ browsers: UnsafePointer<CChar>?, _ offersDefault: Int32)
    -> UnsafeMutablePointer<CChar> {
    returned(Welcome.state(settings: settings.map { String(cString: $0) }, browsers: string(browsers), offersDefault: offersDefault != 0))
}

@_cdecl("argo_core_welcome_may_change")
public func argo_core_welcome_may_change(_ key: UnsafePointer<CChar>?, _ value: UnsafePointer<CChar>?) -> Int32 {
    Welcome.mayChange(string(key), string(value)) ? 1 : 0
}

@_cdecl("argo_core_welcome_imported")
public func argo_core_welcome_imported(_ bookmarks: Int32, _ tabs: Int32, _ browser: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(Welcome.imported(bookmarks: Int(bookmarks), tabs: Int(tabs), from: string(browser)))
}

/// sidebar.json's text with the picked sites among the space's favorites; `offered`: argo_core_welcome_sites' lines, when
/// the page showed those (ABI 107).
@_cdecl("argo_core_sidebar_welcome_favorites")
public func argo_core_sidebar_welcome_favorites(_ json: UnsafePointer<CChar>?, _ space: UnsafePointer<CChar>?,
                                                _ picked: UnsafePointer<CChar>?, _ offered: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let shown = string(offered).split(separator: "\n").compactMap { line -> Welcome.Site? in
        let parts = line.split(separator: "\t", omittingEmptySubsequences: false).map(String.init)
        return parts.count > 1 ? Welcome.Site(name: parts[0], url: parts[1]) : nil
    }
    return encoded(Welcome.addingFavorites(string(picked), of: shown.isEmpty ? Welcome.sites : shown, space: UUID(uuidString: string(space)), to: document(json)))
}
