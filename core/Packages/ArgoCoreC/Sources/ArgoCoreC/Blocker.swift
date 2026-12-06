import ArgoCore
import Foundation

/// Settings ▸ Privacy ▸ "Block third-party ads and trackers", as the Mac app has it: a request to a domain in
/// Argo's list (resources/blocklist/domains.txt, a listed domain covering its subdomains) is cancelled unless it is
/// first-party, and Argo's own filters (filters.txt, Adblock Plus syntax) stop the loaders that change domains
/// faster than a list can follow. The shell asks before each request leaves, so a blocked one makes no DNS lookup,
/// no connection and sends nothing. A page's own document is never blocked, and a site whose filtering was paused
/// (settings.json's pausedFilterHosts) is left alone.
///
/// Loaded once at launch, before any request, then only read: the shell asks from Chromium's network thread.
public final class Blocker: @unchecked Sendable {
    public enum Verdict: Int32, Sendable {
        case allow = 0, domain = 1, filter = 2
    }

    let domains: MobileBlocklist
    let filters: FilterList
    let paused: Set<String>
    public let enabled: Bool

    public init(domains: String, filters: String, settings: AppSettings) {
        self.domains = MobileBlocklist(text: domains)
        self.filters = FilterList(text: filters)
        paused = settings.pausedFilterHosts ?? []
        enabled = settings.blockAdsAndTrackers
    }

    /// What happens to a request for `url` of `type` (a Chromium resource type name: "script", "image",
    /// "stylesheet", "subdocument", "main_frame", …) made by the page at `page` (nil when there is none).
    public func verdict(url: String, page: String?, type: String) -> Verdict {
        guard enabled, type != "main_frame", let request = SiteKey.site(of: url) else { return .allow }
        let pageHost = page.flatMap { URL(string: $0)?.host?.lowercased() }
        if let pageHost, paused.contains(pageHost) { return .allow }
        let firstParty = page.flatMap { SiteKey.site(of: $0) } == request
        if !firstParty, let host = URL(string: url)?.host, domains.blocks(host: host) { return .domain }
        if filters.blocks(url: url, onPage: pageHost) { return .filter }
        return .allow
    }

    /// For the log: how many rules it holds and whether it's on.
    public var summary: String {
        enabled ? "\(domains.domains.count) domains, \(filters.appliedRules) filter rules" : "off in settings"
    }

    nonisolated(unsafe) static var current: Blocker?
}

@_cdecl("argo_core_blocker_load")
public func argo_core_blocker_load(_ domains: UnsafePointer<CChar>?, _ filters: UnsafePointer<CChar>?,
                                   _ settings: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let loaded = Blocker(domains: string(domains), filters: string(filters),
                         settings: settingsLoaded(settings.map { String(cString: $0) }).settings)
    Blocker.current = loaded
    return returned(loaded.summary)
}

@_cdecl("argo_core_blocker_verdict")
public func argo_core_blocker_verdict(_ url: UnsafePointer<CChar>?, _ page: UnsafePointer<CChar>?,
                                      _ type: UnsafePointer<CChar>?) -> Int32 {
    guard let blocker = Blocker.current, let url else { return Blocker.Verdict.allow.rawValue }
    let pageText = page.map { String(cString: $0) }
    return blocker.verdict(url: String(cString: url), page: pageText?.isEmpty == false ? pageText : nil,
                           type: string(type)).rawValue
}
