import Foundation

/// The shield for sites the person doesn't know yet. A site Argo has no history with, and that isn't
/// pinned, opens hardened: V8's JIT off (Chromium's per-site JavaScript JIT
/// setting), WebAssembly, WebGPU and device access (USB, HID, serial) off, and the site in a process of
/// its own. Most attacks on a browser need one of those, and a site the person has never visited is
/// where they come from. The shield lifts once the person has opened the site on `familiarVisits`
/// separate visits, at least `visitGap` apart and counted per registrable site, or as soon as they pin it.
///
/// The person can turn it off for one site (the site's menu) or for every site (Settings). It never
/// applies to Argo's own pages or to the local network: local development counts as familiar.
///
/// Stronghold: every site that isn't pinned or allowed in its menu is shielded, whatever its history,
/// and the Settings switch doesn't turn it off there (Stronghold's protections never get weaker).
///
/// The visit log is browsing history: it is kept on this Mac only and is cleared with history
/// (`forgetting(_:)`, `clearedAll`). Times are passed in; nothing here reads the clock.
public enum SiteShield {
    /// Counted visits after which a site is familiar.
    public static let familiarVisits = 3
    /// A visit counts only this long after the last counted one to the same site, so one sitting of
    /// reloads and links counts once.
    public static let visitGap: TimeInterval = 30 * 60

    // MARK: Restrictions

    /// What the shield turns off for a site.
    public struct Restrictions: OptionSet, Hashable, Codable, Sendable {
        public let rawValue: Int
        public init(rawValue: Int) { self.rawValue = rawValue }

        /// V8's JIT (Chromium's "JavaScript JIT" content setting; without it there is no WebAssembly either).
        public static let jitOptimizer = Restrictions(rawValue: 1 << 0)
        public static let webAssembly = Restrictions(rawValue: 1 << 1)
        public static let webGPU = Restrictions(rawValue: 1 << 2)
        public static let webUSB = Restrictions(rawValue: 1 << 3)
        public static let webHID = Restrictions(rawValue: 1 << 4)
        public static let webSerial = Restrictions(rawValue: 1 << 5)
        /// A dedicated process for the site: origin isolation asked of the engine on top of
        /// Chromium's per-site isolation.
        public static let ownProcess = Restrictions(rawValue: 1 << 6)

        public static let all: Restrictions = [.jitOptimizer, .webAssembly, .webGPU, .webUSB, .webHID, .webSerial, .ownProcess]
        /// The pieces Chromium keeps as per-site content settings (`contentSettings(for:site:)`). The
        /// rest (WebAssembly, WebGPU, the own process) the engine bridge applies itself.
        public static let contentSettingPieces: Restrictions = [.jitOptimizer, .webUSB, .webHID, .webSerial]
    }

    // MARK: Decision

    public enum OpenReason: String, Codable, Sendable {
        /// The person has visited the site often enough.
        case familiar
        case pinned
        /// localhost, a .local name or an address on the local network.
        case local
        /// Argo's own pages and anything that isn't an http(s) page.
        case `internal`
        /// Turned off for this site in its menu.
        case siteOff
        /// Turned off in Settings.
        case globalOff
    }

    public enum Decision: Equatable, Sendable {
        case shielded(Restrictions)
        case open(OpenReason)

        public var isShielded: Bool { if case .shielded = self { return true } else { return false } }
        public var restrictions: Restrictions { if case .shielded(let r) = self { return r } else { return [] } }
    }

    /// Whether `url` opens shielded.
    /// - Parameters:
    ///   - pinnedSites: the pinned tabs' addresses or sites; each is reduced to its registrable site.
    ///   - siteOff: sites the person turned the shield off for in the site's menu (addresses or sites).
    ///   - globalOn: Settings' switch. Off opens every site, except in Stronghold.
    ///   - stronghold: Stronghold shields every site that isn't pinned or turned off in its menu.
    public static func decide(
        url: String, visits: Visits, pinnedSites: Set<String>, siteOff: Set<String>, globalOn: Bool, stronghold: Bool
    ) -> Decision {
        guard let u = URL(string: url), let scheme = u.scheme?.lowercased(), scheme == "http" || scheme == "https" else {
            return .open(.internal)
        }
        guard let host = u.host?.lowercased(), !host.isEmpty, let site = site(of: url) else { return .open(.internal) }
        if isLocal(host: host) { return .open(.local) }
        if !globalOn && !stronghold { return .open(.globalOff) }
        if normalized(pinnedSites).contains(site) { return .open(.pinned) }
        if normalized(siteOff).contains(site) { return .open(.siteOff) }
        if stronghold { return .shielded(.all) }
        if visits.isFamiliar(site: site) { return .open(.familiar) }
        return .shielded(.all)
    }

    // MARK: Sites

    /// The registrable site of an address (`SiteKey`), or of a bare host or site such as "example.com".
    public static func site(of address: String) -> String? {
        let trimmed = address.trimmingCharacters(in: .whitespaces)
        guard !trimmed.isEmpty else { return nil }
        if trimmed.contains("://") { return SiteKey.site(of: trimmed) }
        let host = trimmed.contains(":") && !trimmed.hasPrefix("[") ? "[\(trimmed)]" : trimmed
        return SiteKey.site(of: "https://\(host)/")
    }

    static func normalized(_ sites: Set<String>) -> Set<String> {
        Set(sites.compactMap(site(of:)))
    }

    /// localhost, `*.localhost`, `*.local`, loopback and private IPv4 (127/8, 10/8, 172.16/12,
    /// 192.168/16, link-local 169.254/16) and IPv6 loopback, unique-local and link-local addresses.
    public static func isLocal(host raw: String) -> Bool {
        var host = raw.lowercased()
        if host.hasPrefix("["), host.hasSuffix("]") { host = String(host.dropFirst().dropLast()) }
        if host.hasSuffix(".") { host.removeLast() }
        if host == "localhost" || host.hasSuffix(".localhost") || host.hasSuffix(".local") { return true }
        let parts = host.split(separator: ".", omittingEmptySubsequences: false)
        if parts.count == 4 {
            let octets = parts.compactMap { $0.count <= 3 ? UInt8($0) : nil }
            guard octets.count == 4 else { return false }
            switch (octets[0], octets[1]) {
            case (127, _), (10, _), (192, 168), (169, 254): return true
            case (172, let b): return (16...31).contains(b)
            default: return false
            }
        }
        if host.contains(":") {
            if host == "::1" { return true }
            let first = host.split(separator: ":", omittingEmptySubsequences: false).first.map { $0.lowercased() } ?? ""
            if first.hasPrefix("fc") || first.hasPrefix("fd") { return first.count == 4 }  // fc00::/7
            if first.count == 4, first.hasPrefix("fe"), let v = UInt16(first, radix: 16) { return v & 0xFFC0 == 0xFE80 }
        }
        return false
    }

    // MARK: Visits

    /// How many separate visits the person has made to each site. Cleared with history.
    public struct Visits: Codable, Equatable, Sendable {
        public struct Entry: Codable, Equatable, Sendable {
            public var count: Int
            /// The first and the last counted visit.
            public var first: Date
            public var last: Date

            public init(count: Int, first: Date, last: Date) {
                self.count = count
                self.first = first
                self.last = last
            }
        }

        /// Keyed by registrable site.
        public private(set) var sites: [String: Entry]

        public init(sites: [String: Entry] = [:]) { self.sites = sites }

        public static let clearedAll = Visits()
        public var clearedAll: Visits { .clearedAll }

        /// Counted visits to `url`'s site.
        public func count(for url: String) -> Int {
            guard let site = SiteShield.site(of: url) else { return 0 }
            return sites[site]?.count ?? 0
        }

        public func isFamiliar(site: String) -> Bool {
            (sites[site]?.count ?? 0) >= SiteShield.familiarVisits
        }

        /// The log after the person opened `url` at `time`. The visit counts when it is the site's first
        /// or comes at least `visitGap` after the last counted one; a time before that (a reload, the
        /// clock set back) changes nothing. Addresses that aren't http(s) pages aren't recorded.
        public func recording(visitTo url: String, at time: Date) -> Visits {
            guard let scheme = URL(string: url)?.scheme?.lowercased(), scheme == "http" || scheme == "https",
                  let site = SiteShield.site(of: url) else { return self }
            var copy = self
            if var entry = sites[site] {
                guard time.timeIntervalSince(entry.last) >= SiteShield.visitGap else { return self }
                entry.count += 1
                entry.last = time
                copy.sites[site] = entry
            } else {
                copy.sites[site] = Entry(count: 1, first: time, last: time)
            }
            return copy
        }

        /// The log without these sites (addresses or sites), for history deleted site by site.
        public func forgetting(sites forgotten: Set<String>) -> Visits {
            let drop = SiteShield.normalized(forgotten)
            return Visits(sites: sites.filter { !drop.contains($0.key) })
        }

        /// The log after history in `range` was cleared. A site goes when any of its counted visits
        /// could fall in the range, so nothing in the log outlives the history it came from.
        public func forgetting(_ range: BrowsingDataClear.Range) -> Visits {
            switch range {
            case .allTime: return .clearedAll
            case .since(let d): return Visits(sites: sites.filter { $0.value.last < d })
            case .before(let d): return Visits(sites: sites.filter { $0.value.first >= d })
            }
        }
    }

    // MARK: Chromium content settings

    public struct ContentSetting: Equatable, Sendable {
        /// Chromium's content-settings type name.
        public let type: String
        public let pattern: String
        public let value: String
    }

    /// The content-settings pattern for a site: the site and its subdomains on any scheme and port, as
    /// "[*.]example.com". An IP address is matched alone (an IPv6 one in brackets).
    public static func contentSettingPattern(forSite site: String) -> String {
        let s = site.lowercased()
        if s.contains(":") { return s.hasPrefix("[") ? s : "[\(s)]" }
        if !s.isEmpty, s.allSatisfy({ $0.isNumber || $0 == "." }) { return s }
        return "[*.]\(s)"
    }

    /// The content settings the app sets to block for a shielded site; the pieces that aren't content
    /// settings (`Restrictions.contentSettingPieces` leaves them out) go through the engine bridge.
    public static func contentSettings(for restrictions: Restrictions, site: String) -> [ContentSetting] {
        let pattern = contentSettingPattern(forSite: site)
        let names: [(Restrictions, String)] = [
            (.jitOptimizer, "javascript-jit"), (.webUSB, "usb-guard"), (.webHID, "hid-guard"), (.webSerial, "serial-guard"),
        ]
        return names.filter { restrictions.contains($0.0) }.map { ContentSetting(type: $0.1, pattern: pattern, value: "block") }
    }

    // MARK: Words

    public enum Copy {
        public static let shielded = "Extra protection on for this new site"
        public static let shieldedInStronghold = "Extra protection on in Stronghold"
        public static let turnOff = "Turn off extra protection"
        public static let turnOn = "Turn on extra protection"
        public static let settingsTitle = "Extra protection for new sites"
        public static let settingsDetail = "Sites you haven't visited before open with fewer features until you've been back a few times or pin them."
    }

    /// What the site's menu shows: a status line while shielded, and the item that turns it off or back on.
    public struct MenuItems: Equatable, Sendable {
        public let status: String?
        public let action: String?
        /// Whether choosing `action` turns the shield off for the site (otherwise it turns it back on).
        public let actionTurnsOff: Bool
    }

    public static func menu(for decision: Decision, stronghold: Bool) -> MenuItems {
        switch decision {
        case .shielded:
            return MenuItems(status: stronghold ? Copy.shieldedInStronghold : Copy.shielded, action: Copy.turnOff, actionTurnsOff: true)
        case .open(.siteOff):
            return MenuItems(status: nil, action: Copy.turnOn, actionTurnsOff: false)
        case .open:
            return MenuItems(status: nil, action: nil, actionTurnsOff: false)
        }
    }
}
