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
    let hiding: DesktopHidingRules
    let scriptlets: ScriptletRules
    let hidingLines: Int
    /// "Block ads and trackers" itself, which YouTube's video ads go by, not a downloaded list's switch.
    let own: Bool
    public let enabled: Bool

    public let lists: Int

    /// Argo's own lists apply while "Block ads and trackers" is on; each downloaded list has its own switch
    /// (customBlocklists), as on the Mac.
    public init(domains: String, filters: String, settings: AppSettings, lists: [CachedBlocklist] = []) {
        let own = settings.blockAdsAndTrackers
        self.own = own
        // The person's own filters (the block lists page's My filters) apply beside the lists, with a switch of their own.
        let personal = (settings.activePersonalFilters ?? "").trimmingCharacters(in: .whitespacesAndNewlines)
        let count = lists.count
        let lists = personal.isEmpty ? lists : lists + [DesktopHidingRules.read(personal, address: "", fetched: .distantPast)]
        let listed = CustomBlocklist.merged((own ? [MobileBlocklist(text: domains).domains] : []) + lists.map(\.plainDomains))
        self.domains = MobileBlocklist(text: listed.joined(separator: "\n"))
        var rules = FilterList(text: own ? filters : "")
        for list in lists where !list.networkRules.isEmpty {
            rules = rules.merging(FilterList(text: list.networkRules.joined(separator: "\n")))
        }
        self.filters = rules
        // The lists' element hiding and scriptlets, for the page itself (pageScript).
        let hidingRules = lists.flatMap(\.hidingRules)
        hiding = DesktopHidingRules(lines: hidingRules)
        scriptlets = ScriptletRules(lines: hidingRules)
        hidingLines = hidingRules.count
        paused = settings.pausedFilterHosts ?? []
        self.lists = count
        enabled = own || !lists.isEmpty
    }

    private init(copying other: Blocker, paused: Set<String>) {
        domains = other.domains
        filters = other.filters
        self.paused = paused
        hiding = other.hiding
        scriptlets = other.scriptlets
        hidingLines = other.hidingLines
        own = other.own
        enabled = other.enabled
        lists = other.lists
    }

    /// The same rules, left alone on `paused` hosts instead (the site controls' Ad Blocking row).
    public func pausing(_ paused: Set<String>) -> Blocker { Blocker(copying: self, paused: paused) }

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
            + (hidingLines == 0 ? "" : ", \(hidingLines) hiding rules and scriptlets")
            + (lists == 0 ? "" : ", \(lists) downloaded " + (lists == 1 ? "list" : "lists"))
    }

    /// What the downloaded lists do to the page at `url` itself, as the Mac's page filter does (PageFilterControl):
    /// their hiding rules for its host as an adopted stylesheet, so an ad's box doesn't show, and their scriptlets.
    /// The shell has the engine run it in Argo's own isolated world, never the page's, at the start of each document
    /// in the page's top frame; it does nothing in a frame or a document on another host, so a copy left over from
    /// the page before is harmless. On YouTube it also skips the video ads (VideoAdSkipper), with or without lists. Empty
    /// when nothing applies: a paused site, a page that isn't http(s).
    public func pageScript(url: String) -> String {
        guard enabled, let parsed = URL(string: url), let scheme = parsed.scheme?.lowercased(),
              scheme == "http" || scheme == "https", let host = parsed.host?.lowercased(), !host.isEmpty,
              !paused.contains(host) else { return "" }
        let css = hidingLines > 0 ? hiding.css(host: host) : ""
        let calls = hidingLines > 0 ? scriptlets.script(host: host) : ""
        // YouTube's video ads, muted, run to their end and skipped, as the Mac's page filter does.
        let videoAds = own && VideoAdSkipper.applies(to: url) ? VideoAdSkipper.script() : ""
        guard !css.isEmpty || !calls.isEmpty || !videoAds.isEmpty else { return "" }
        var body = ""
        if !css.isEmpty {
            body += "const s=new CSSStyleSheet();s.replaceSync(\(Self.literal(css)));"
                + "document.adoptedStyleSheets=[...document.adoptedStyleSheets,s];"
        }
        body += calls
        if !videoAds.isEmpty { body += "\n" + videoAds + "\n" }
        return "(()=>{if(window!==window.top||location.hostname!==\(Self.literal(host)))return;\(body)})();"
    }

    /// A JavaScript string literal for `text`.
    static func literal(_ text: String) -> String {
        let data = (try? JSONSerialization.data(withJSONObject: [text], options: [.withoutEscapingSlashes])) ?? Data("[\"\"]".utf8)
        return String(decoding: data.dropFirst().dropLast(), as: UTF8.self)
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

@_cdecl("argo_core_page_filter")
public func argo_core_page_filter(_ url: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(Blocker.current?.pageScript(url: string(url)) ?? "")
}
