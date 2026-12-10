import ArgoCore
import Foundation

/// The shield for sites the person doesn't know yet, on Windows (the Mac's SiteShieldControl with ArgoCore's
/// SiteShield): a site without enough history, that isn't pinned or turned off in its menu, opens without the
/// JavaScript JIT (so without WebAssembly) and without device access (USB, HID, serial). The visit log is
/// site-visits.json in the data folder, as on the Mac: it stays on this PC and goes with history. Its first copy comes
/// from history.json, so the person's own sites aren't new on the first launch with the shield.
///
/// Held here between calls, as History is: the shell loads it once, tells it of each visit, and writes `json()`.
public enum SiteShieldLog {
    nonisolated(unsafe) static var visits = SiteShield.Visits()
    /// Pinned tabs' and favorites' addresses in every space, and the sites turned off in the site's menu.
    nonisolated(unsafe) static var pinned: Set<String> = []
    nonisolated(unsafe) static var siteOff: Set<String> = []

    /// Replaces the log with site-visits.json's text; none (or an unreadable file) seeds it from the history held
    /// (History.entries). Returns whether it was seeded, so the shell writes the file.
    @discardableResult
    public static func load(_ json: String?) -> Bool {
        if let json, let saved = try? Store.decoder.decode(SiteShield.Visits.self, from: Data(json.utf8)) {
            visits = saved
            return false
        }
        visits = SiteShield.seeded(from: History.entries.values.map { ($0.url, $0.visitCount, $0.lastVisit) })
        return true
    }

    /// What else decides: sidebar.json's pinned tabs and favorites, in every space, and settings.json's
    /// siteShieldOffSites.
    public static func refresh(sidebar: SidebarDocument, settings: AppSettings) {
        var addresses = Set<String>()
        for space in sidebar.spaces {
            for tab in SidebarTabs.read(sidebar, space: space.id) where tab.section != .today && tab.url.hasPrefix("http") {
                addresses.insert(tab.url)
            }
        }
        pinned = addresses
        siteOff = settings.siteShieldOffSites ?? []
    }

    /// A page of a normal window loaded at `time` (never an incognito one's). Returns whether the log changed.
    public static func visited(_ url: String, at time: Date) -> Bool {
        let next = visits.recording(visitTo: url, at: time)
        guard next != visits else { return false }
        visits = next
        return true
    }

    /// History cleared over `range`: the log forgets as much (SiteShield.Visits.forgetting).
    public static func historyCleared(_ range: BrowsingDataClear.Range) {
        visits = visits.forgetting(range)
    }

    public static func decide(_ url: String) -> SiteShield.Decision {
        SiteShield.decide(url: url, visits: visits, pinnedSites: pinned, siteOff: siteOff, globalOn: true, stronghold: false)
    }

    /// "shielded\tsite" or "open\treason\tsite" (reason familiar, pinned, local, internal or siteOff; site empty for
    /// an address that has none).
    public static func line(_ url: String) -> String {
        let site = SiteShield.site(of: url) ?? ""
        switch decide(url) {
        case .shielded: return "shielded\t\(site)"
        case .open(let reason): return "open\t\(reason.rawValue)\t\(reason == .internal ? "" : site)"
        }
    }

    public static func json() -> String {
        guard let data = try? Store.encoder.encode(visits) else { return "{}" }
        return String(decoding: data, as: UTF8.self)
    }
}

/// The shield (ABI 46): site-visits.json's text (NULL: none, seeded from the history loaded). 1 when it was seeded and
/// should be written.
@_cdecl("argo_core_shield_load")
public func argo_core_shield_load(_ json: UnsafePointer<CChar>?) -> Int32 {
    SiteShieldLog.load(json.map { String(cString: $0) }) ? 1 : 0
}

/// sidebar.json's and settings.json's text (NULL: none), read again after either changed.
@_cdecl("argo_core_shield_refresh")
public func argo_core_shield_refresh(_ sidebar: UnsafePointer<CChar>?, _ settings: UnsafePointer<CChar>?) {
    SiteShieldLog.refresh(sidebar: document(sidebar), settings: settingsLoaded(settings.map { String(cString: $0) }).settings)
}

/// A page loaded at `time` (seconds since 1970). 1 when the log changed and should be written.
@_cdecl("argo_core_shield_visit")
public func argo_core_shield_visit(_ url: UnsafePointer<CChar>?, _ time: Double) -> Int32 {
    SiteShieldLog.visited(string(url), at: Date(timeIntervalSince1970: time)) ? 1 : 0
}

/// Whether `url` opens shielded, as SiteShieldLog.line.
@_cdecl("argo_core_shield_decide")
public func argo_core_shield_decide(_ url: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(SiteShieldLog.line(string(url)))
}

/// site-visits.json's text.
@_cdecl("argo_core_shield_json")
public func argo_core_shield_json() -> UnsafeMutablePointer<CChar> {
    returned(SiteShieldLog.json())
}
