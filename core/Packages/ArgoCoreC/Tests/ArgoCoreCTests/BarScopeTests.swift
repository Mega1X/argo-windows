import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

@Suite("The command bar's scopes")
struct BarScopeTests {
    private let tabs = [
        CommandBar.Tab(title: "Shown", url: "https://shown.example/", age: 0),
        CommandBar.Tab(title: "Harbour charts", url: "https://charts.example/", age: 900),
        CommandBar.Tab(title: "Tide tables", url: "https://tides.example/", age: 30),
        CommandBar.Tab(title: "Never opened", url: "https://later.example/", age: nil),
    ]

    private func offered(_ q: String) -> CommandBar.Scope? {
        CommandBar.rows(for: q, tabs: tabs, shown: 0, history: [], engine: .google).scope
    }

    @Test func aSitesNameOffersItsSearch() {
        #expect(offered("youtu")?.name == "YouTube")
        #expect(offered("youtu")?.color == "#FF0000")
        #expect(offered("wiki")?.id == "site:wikipedia.org")
        #expect(offered("twit")?.name == "X")
        #expect(offered("duckduckgo")?.name == "DuckDuckGo")
        #expect(offered("%") == .tabs)
        #expect(offered("how tall is it") == nil)
        #expect(offered("youtube.com/watch") == nil)
    }

    @Test func theSiteScopeSearchesTheSite() throws {
        let scope = try #require(CommandBar.Scope(id: "site:youtube.com"))
        let rows = CommandBar.rows(for: "sea & shanties ", in: scope, tabs: tabs, shown: 0).rows
        #expect(rows.count == 1)
        #expect(rows.first?.kind == .search)
        #expect(rows.first?.subtitle == "Search YouTube")
        #expect(rows.first?.url == "https://www.youtube.com/results?search_query=sea%20%26%20shanties")
        // An address is searched for too: the scope opens nothing else.
        #expect(CommandBar.rows(for: "example.com", in: scope, tabs: tabs, shown: 0).rows.first?.kind == .search)
        #expect(CommandBar.rows(for: "  ", in: scope, tabs: tabs, shown: 0).rows.isEmpty)
    }

    @Test func theTabsScopeListsTheOtherTabs() {
        let all = CommandBar.rows(for: "", in: .tabs, tabs: tabs, shown: 0).rows
        #expect(all.map(\.tab) == [2, 1, 3])  // the most recently used first, never opened last
        #expect(CommandBar.rows(for: "harb", in: .tabs, tabs: tabs, shown: 0).rows.map(\.title) == ["Harbour charts"])
        #expect(CommandBar.rows(for: "zzz", in: .tabs, tabs: tabs, shown: 0).rows.isEmpty)
    }

    @Test func theActionsScopeListsCommands() {
        let all = CommandBar.rows(for: "", in: .actions, tabs: tabs, shown: 0).rows
        #expect(all.count == CommandBarRowWindow.maxSuggestions)
        #expect(!all.contains { $0.url == "newTab" })
        let split = CommandBar.rows(for: "spl", in: .actions, tabs: tabs, shown: 0).rows
        #expect(split.first?.url == "addSplitView")
        #expect(split.allSatisfy { [.command, .space, .move].contains($0.kind) })
        #expect(CommandBar.rows(for: "zzz", in: .actions, tabs: tabs, shown: 0).rows.isEmpty)
    }

    @Test func idsComeBackAsTheirScope() {
        for id in ["tabs", "actions", "site:github.com", "site:kagi.com"] { #expect(CommandBar.Scope(id: id)?.id == id) }
        for id in ["", "site:", "site:nowhere.example", "github.com"] { #expect(CommandBar.Scope(id: id) == nil) }
    }

    @Test func theCInterfaceGivesTheOfferAndTheScopedRows() {
        func answer(_ q: String, _ scope: String?) -> [String] {
            let p = argo_core_command_bar(q, "", -1, "google", nil, nil, 0, scope)
            defer { argo_core_free(p) }
            return String(cString: p).components(separatedBy: "\n")
        }
        #expect(answer("youtu", "")[0].hasSuffix("\tsite:youtube.com\tYouTube\t#FF0000"))
        #expect(answer("cats", "site:youtube.com") == ["", "search\t-1\thttps://www.youtube.com/results?search_query=cats\tcats\tSearch YouTube"])
    }
}
