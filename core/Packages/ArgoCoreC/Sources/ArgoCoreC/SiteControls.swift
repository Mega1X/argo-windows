import ArgoCore
import Foundation

/// The Mac's site control center (SiteControlCenter, ⌘E), on Windows: what the page shown can do and how Argo treats
/// its site. Four actions on top, the site's boosts, the per-site switches, then the connection and a More menu.
/// Windows leaves out what it doesn't have: extensions (no extension engine in Windows' tabs), Automatic
/// Picture-In-Picture and Safari's Engine. The switches are the Mac's rows with its words; each is a key that
/// SettingsPage.setting toggles with the page as its value.
public enum SiteControls {
    /// The shield's decision as the shell has it: shielded, turned off on this site, or neither.
    public enum Shield: String, Sendable {
        case shielded, siteOff, none
    }

    public struct Row: Equatable, Sendable {
        public var key: String
        public var title: String
        public var subtitle: String
        public var on: Bool
    }

    /// The four actions, by bar command: the Mac's Share, New Boost (Copy URL where the page can't be boosted),
    /// Capture and Capture Full Page; Windows captures the full page and the page in portrait.
    public static func actions(address: String, settings: AppSettings) -> [(id: String, label: String)] {
        let boost = settings.boostsEnabled && WindowsBoosts.canBoost(address)
        return [("share", "Share"), boost ? ("newBoost", "New Boost") : ("copyURL", "Copy URL"),
                ("captureFullPage", "Capture Full Page"), ("capturePortrait", "Capture in Portrait Mode")]
    }

    /// The site's boosts, on or off, as the Mac's Boosts section lists them; none with Boosts off.
    public static func boosts(address: String, settings: AppSettings, boosts: [Boost]) -> [Boost] {
        guard settings.boostsEnabled, WindowsBoosts.canBoost(address) else { return [] }
        return Boost.onSite(of: address, from: boosts)
    }

    /// The Settings rows, in the Mac's order: Developer Mode, Ad Blocking, Automatic Picture in Picture, then Load
    /// pages early while Lookout is on, Extra protection while the shield is on for the site or was turned off here, and Page first while Third
    /// parties wait is on. A page that isn't a website has none.
    public static func rows(address: String, settings s: AppSettings, shield: Shield) -> [Row] {
        guard let host = AppSettings.filterHost(address) else { return [] }
        let developer = s.isDeveloperMode(url: address)
        let filtering = s.pausedFilterHosts?.contains(host) != true
        var rows = [
            Row(key: "developerSite", title: "Developer Mode", subtitle: developer ? "On" : "Off", on: developer),
            Row(key: "filtersSite", title: "Ad Blocking", subtitle: filtering ? "On" : "Off · Reload page", on: filtering),
        ]
        let auto = s.allowsAutoPictureInPicture(url: address)
        rows.append(Row(key: "autoPictureInPictureSite", title: "Automatic Picture in Picture", subtitle: auto ? "On" : "Off",
                        on: auto))
        if s.lookout {
            let early = s.lookoutAllowed(on: address)
            rows.append(Row(key: "lookoutSite", title: "Load pages early", subtitle: early ? "On" : "Off", on: early))
        }
        switch shield {
        case .shielded:
            rows.append(Row(key: "siteShieldSite", title: "Extra protection", subtitle: "On for this new site", on: true))
        case .siteOff:
            rows.append(Row(key: "siteShieldSite", title: "Extra protection", subtitle: "Off · Reload page", on: false))
        case .none: break
        }
        if s.thirdPartiesWait {
            let first = s.thirdPartiesWait(on: address)
            rows.append(Row(key: "thirdPartiesSite", title: "Page first", subtitle: first ? "On" : "Off · Reload page",
                            on: first))
        }
        return rows
    }

    /// The More menu, the Mac's order: Clear Cache, Clear Cookies, then Manage Boosts… and New Boost… (where the page
    /// can be boosted), then Windows' Privacy Snapshot for the Mac's All Site Settings.
    public static func more(address: String, settings: AppSettings) -> [(id: String, label: String)] {
        var items: [(String, String)] = []
        if AppSettings.filterHost(address) != nil {
            items += [("clearCache", "Clear Cache"), ("clearCookies", "Clear Cookies")]
        }
        if settings.boostsEnabled {
            items.append(("viewBoosts", "Manage Boosts…"))
            if WindowsBoosts.canBoost(address) { items.append(("newBoost", "New Boost…")) }
        }
        items.append(("privacySnapshot", "Privacy Snapshot"))
        return items
    }

    /// The host, or what the page is for one that has none.
    public static func title(_ address: String) -> String {
        if let host = URL(string: address)?.host, !host.isEmpty { return host }
        return address.hasPrefix("file:") ? "Local file" : "Browser page"
    }

    /// Everything as lines: "title\t<host>", "secure\t1|0", then "action\t<id>\t<label>",
    /// "boost\t<id>\t<name>\t<host>\t1|0", "row\t<key>\t<title>\t<subtitle>\t1|0" and "more\t<id>\t<label>".
    public static func lines(address: String, settings json: String?, boosts boostsJSON: String?, shield: Shield) -> String {
        let s = settingsLoaded(json).settings
        var lines = ["title\t\(title(address))", "secure\t\(address.lowercased().hasPrefix("https://") ? 1 : 0)"]
        lines += actions(address: address, settings: s).map { "action\t\($0.id)\t\($0.label)" }
        lines += boosts(address: address, settings: s, boosts: WindowsBoosts.read(boostsJSON)).map {
            "boost\t\($0.id.uuidString)\t\($0.name.replacingOccurrences(of: "\t", with: " "))\t\($0.host)\t\($0.enabled ? 1 : 0)"
        }
        lines += rows(address: address, settings: s, shield: shield).map {
            "row\t\($0.key)\t\($0.title)\t\($0.subtitle)\t\($0.on ? 1 : 0)"
        }
        lines += more(address: address, settings: s).map { "more\t\($0.id)\t\($0.label)" }
        return lines.joined(separator: "\n")
    }
}

/// Site Controls (ABI 79): the window's contents for the page at `address`, by settings.json's and boosts.json's text
/// (either NULL: none) and the shield's decision ("shielded", "siteOff" or anything else for neither), as
/// SiteControls.lines.
@_cdecl("argo_core_site_controls")
public func argo_core_site_controls(_ settings: UnsafePointer<CChar>?, _ boosts: UnsafePointer<CChar>?,
                                    _ address: UnsafePointer<CChar>?, _ shield: UnsafePointer<CChar>?)
    -> UnsafeMutablePointer<CChar> {
    returned(SiteControls.lines(address: string(address), settings: settings.map { String(cString: $0) },
                                boosts: boosts.map { String(cString: $0) },
                                shield: SiteControls.Shield(rawValue: string(shield)) ?? .none))
}

/// The blocker in use with settings.json's pausedFilterHosts (NULL: none) taken again, its rules kept: the site
/// controls' Ad Blocking row changes it at once, without reading the lists again.
@_cdecl("argo_core_blocker_pause")
public func argo_core_blocker_pause(_ settings: UnsafePointer<CChar>?) {
    let paused = settingsLoaded(settings.map { String(cString: $0) }).settings.pausedFilterHosts ?? []
    if let blocker = Blocker.current { Blocker.current = blocker.pausing(paused) }
}
