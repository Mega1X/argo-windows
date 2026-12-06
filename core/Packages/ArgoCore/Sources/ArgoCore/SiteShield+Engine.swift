import Foundation

/// What the engine is told (`ArgoEngineRuntime.setUnfamiliarSiteShield`): every site that opens without the shield.
/// The engine shields every other site, so this list is the familiar ones, the pinned ones, the ones the person
/// turned it off for and the local ones Argo's own pages and tools use.
extension SiteShield {
    /// Sites a profile can always open without the shield: this Mac's own addresses.
    public static let alwaysFamiliar = ["localhost", "127.0.0.1", "[::1]"]
    /// At most this many sites go to the engine (the most recent first); the rest keep their shield.
    public static let engineLimit = 5_000

    /// The sites the engine opens unshielded, sorted, at most `engineLimit` of them.
    public static func familiarSites(visits: Visits, pinned: [String], siteOff: Set<String>) -> [String] {
        let recent = visits.sites.filter { $0.value.count >= familiarVisits }.sorted { $0.value.last > $1.value.last }.map(\.key)
        var out = Set(alwaysFamiliar)
        out.formUnion(normalized(Set(pinned)))
        out.formUnion(normalized(siteOff))
        for site in recent where out.count < engineLimit { out.insert(site) }
        return out.sorted()
    }

    /// The first log, from the history Argo already has, so the shield's first launch doesn't treat every site
    /// the person uses as new: a site opened `familiarVisits` times or more counts as known. `history` is
    /// (address, visit count, last visit).
    public static func seeded(from history: [(String, Int, Date)]) -> Visits {
        var totals: [String: (count: Int, first: Date, last: Date)] = [:]
        for (address, count, last) in history {
            guard let scheme = URL(string: address)?.scheme?.lowercased(), scheme == "http" || scheme == "https",
                  let site = site(of: address) else { continue }
            var t = totals[site] ?? (0, last, last)
            t.count += count
            t.first = min(t.first, last)
            t.last = max(t.last, last)
            totals[site] = t
        }
        var sites: [String: Visits.Entry] = [:]
        for (site, t) in totals where t.count >= familiarVisits {
            sites[site] = Visits.Entry(count: familiarVisits, first: t.first, last: t.last)
        }
        return Visits(sites: sites)
    }
}
