import ArgoCore
import Foundation

/// What Tab scopes the command bar to, as the Mac's CommandBarScope: a site to search ("youtube" Tab), the open tabs
/// ("%" Tab) or the browser's actions (Tab on the empty field). The rows of each are the Mac's SuggestionEngine's.
extension CommandBar {
    public enum Scope: Equatable, Sendable {
        case site(SiteSearch)
        case tabs
        case actions

        /// "site:youtube.com", "tabs" or "actions"; anything else, or a site no one offers, is no scope.
        public init?(id: String) {
            switch id {
            case "tabs": self = .tabs
            case "actions": self = .actions
            default:
                guard id.hasPrefix("site:") else { return nil }
                let host = String(id.dropFirst(5))
                guard let site = SiteSearch.all.first(where: { $0.host == host })
                        ?? CommandBar.keywords.first(where: { $0.keyword == host }).map(SiteSearch.init) else { return nil }
                self = .site(site)
            }
        }

        public var id: String {
            switch self {
            case .site(let site): return "site:\(site.host)"
            case .tabs: return "tabs"
            case .actions: return "actions"
            }
        }

        public var name: String {
            switch self {
            case .site(let site): return site.name
            case .tabs: return TabSearchScope.name
            case .actions: return ActionSearchScope.name
            }
        }

        /// The pill's colour, "#RRGGBB"; nil takes the window's own.
        public var color: String? {
            if case .site(let site) = self { return site.color }
            return nil
        }
    }

    /// The engines Tab searches by name besides SiteSearch's sites: Argo's own list, as Windows reads no list of
    /// Chromium's.
    static let keywords = SearchEngine.allCases.map { ChromiumSearchEngine($0) }

    /// The rows of the scoped bar: the text searched on the site, or the tabs or actions it narrows.
    public static func rows(for rawQuery: String, in scope: Scope, tabs: [Tab], shown: Int?, spaces: [SpaceEntry] = [],
                            shownSpace: String? = nil, now: Date = Date()) -> Result {
        let query = rawQuery.trimmingCharacters(in: .whitespaces)
        let q = query.lowercased()
        var result = Result()
        switch scope {
        case .site(let site):
            guard !query.isEmpty else { break }
            result.rows = [Row(id: "typed", kind: .search, title: query, subtitle: "Search \(site.name)",
                               url: site.searchURL(query), score: 1000)]
        case .tabs:
            let scored = CommandBarScore.Query(q)
            let others = tabs.indices.filter { $0 != shown }
            let ranked = TabSearchScope.rank(others.map { n in
                TabSearchScope.Candidate(id: n, score: q.isEmpty ? 0 : CommandBarScore.score(scored, searchable(title: tabs[n].title, url: tabs[n].url)),
                                         lastActive: tabs[n].age.map { now.addingTimeInterval(-$0) })
            }, typed: !q.isEmpty)
            result.rows = ranked.map { n in
                Row(id: "tab:\(n)", kind: .tab, title: tabs[n].title.isEmpty ? humanURL(tabs[n].url) : tabs[n].title,
                    subtitle: humanURL(tabs[n].url), url: tabs[n].url, tab: n, score: 0)
            }
        case .actions:
            // Listed with nothing typed too, where the open bar waits for two letters.
            let rows = actionRows(q, spaces: spaces, shownSpace: shownSpace, hasTab: shown != nil, all: true)
                .filter { $0.kind != .command || ActionSearchScope.lists(actionID: $0.url) }
            result.rows = ActionSearchScope.rank(rows.indices.map {
                ActionSearchScope.Candidate(id: $0, score: rows[$0].score, uses: 0)
            }, typed: !q.isEmpty).map { rows[$0] }
        }
        result.rows = Array(result.rows.prefix(CommandBarRowWindow.maxSuggestions))
        return result
    }
}
