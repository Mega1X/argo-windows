import ArgoCore
import Foundation

/// Settings ▸ Privacy ▸ "Block third-party ads and trackers", as the Mac app has it: a request to a domain in
/// Argo's list (resources/blocklist/domains.txt, a listed domain covering its subdomains) is cancelled unless it is
/// first-party, and Argo's own filters (filters.txt, Adblock Plus syntax) stop the loaders that change domains
/// faster than a list can follow. The shell asks before each request leaves, so a blocked one makes no DNS lookup,
/// no connection and sends nothing. A page's own document is never blocked, and a site whose filtering was paused
/// (settings.json's pausedFilterHosts) is left alone.
///
/// The lists downloaded in Settings (BlockLists) add their request rules and domains. Loaded at launch, before any
/// request, and again when a list is fetched: the shell asks from Chromium's network thread, so the blocker in use
/// is swapped whole, under a lock, and never changed.
public final class Blocker: @unchecked Sendable {
    public enum Verdict: Int32, Sendable {
        case allow = 0, domain = 1, filter = 2
    }

    let domains: MobileBlocklist
    let filters: FilterList
    let paused: Set<String>
    public let enabled: Bool

    public let lists: Int

    /// Argo's own lists apply while "Block ads and trackers" is on; each downloaded list has its own switch
    /// (customBlocklists), as on the Mac.
    public init(domains: String, filters: String, settings: AppSettings, lists: [CachedBlocklist] = []) {
        let own = settings.blockAdsAndTrackers
        let listed = CustomBlocklist.merged((own ? [MobileBlocklist(text: domains).domains] : []) + lists.map(\.plainDomains))
        self.domains = MobileBlocklist(text: listed.joined(separator: "\n"))
        var rules = FilterList(text: own ? filters : "")
        for list in lists where !list.networkRules.isEmpty {
            rules = rules.merging(FilterList(text: list.networkRules.joined(separator: "\n")))
        }
        self.filters = rules
        paused = settings.pausedFilterHosts ?? []
        self.lists = lists.count
        enabled = own || !lists.isEmpty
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
        guard enabled else { return "off in settings" }
        return "\(domains.domains.count) domains, \(filters.appliedRules) filter rules"
            + (lists == 0 ? "" : ", \(lists) downloaded " + (lists == 1 ? "list" : "lists"))
    }

    private static let lock = NSLock()
    nonisolated(unsafe) private static var inUse: Blocker?

    /// The blocker in use: read from the network thread, replaced from another.
    static var current: Blocker? {
        get { lock.lock(); defer { lock.unlock() }; return inUse }
        set { lock.lock(); inUse = newValue; lock.unlock() }
    }
}

@_cdecl("argo_core_blocker_load")
public func argo_core_blocker_load(_ domains: UnsafePointer<CChar>?, _ filters: UnsafePointer<CChar>?,
                                   _ settings: UnsafePointer<CChar>?,
                                   _ listFolder: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let s = settingsLoaded(settings.map { String(cString: $0) }).settings
    let folder = string(listFolder)
    let lists = folder.isEmpty ? [] : BlockLists.kept(settings: s, folder: URL(fileURLWithPath: folder, isDirectory: true))
    let loaded = Blocker(domains: string(domains), filters: string(filters), settings: s, lists: lists)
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
