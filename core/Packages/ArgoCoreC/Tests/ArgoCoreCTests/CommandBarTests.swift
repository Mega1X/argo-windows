import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// The command bar ranks as the Mac app's SuggestionEngine does, from the window's tabs, history.json and
/// popular sites, and history.json is kept as the Mac app keeps it.
@Suite(.serialized) struct CommandBarTests {
    let now = Date(timeIntervalSince1970: 1_800_000_000)

    func entry(_ url: String, _ title: String, visits: Int, typed: Int? = nil, ago: TimeInterval = 3600) -> HistoryEntry {
        var e = HistoryEntry(url: url, title: title, lastVisit: now.addingTimeInterval(-ago), visitCount: visits)
        e.typedCount = typed
        return e
    }

    @Test func textNothingMatchesIsOpenedOrSearched() {
        let address = CommandBar.rows(for: "nothing-here.test", tabs: [], shown: nil, history: [], engine: .google, now: now)
        #expect(address.rows.first?.kind == .navigate)
        #expect(address.rows.first?.url == "https://nothing-here.test")
        let words = CommandBar.rows(for: "how tall is everest", tabs: [], shown: nil, history: [], engine: .duckduckgo, now: now)
        #expect(words.rows.first?.kind == .search)
        #expect(words.rows.first?.subtitle == "Search DuckDuckGo")
        #expect(words.rows.first?.url == "https://duckduckgo.com/?q=how%20tall%20is%20everest")
        #expect(words.completion == nil)
        #expect(CommandBar.rows(for: "   ", tabs: [], shown: nil, history: [], engine: .google, now: now).rows.isEmpty)
    }

    @Test func aSiteTypedBeforeCompletesAndLeads() {
        let history = [entry("https://example.com/", "Example Domain", visits: 3, typed: 2),
                       entry("https://example.com/a/long/page", "A page", visits: 9)]
        let result = CommandBar.rows(for: "exam", tabs: [], shown: nil, history: history, engine: .google, now: now)
        #expect(result.completion == "example.com")
        #expect(result.rows.first?.url == "https://example.com/")
        #expect(result.rows.dropFirst().first?.id == "typed")
    }

    @Test func anOpenTabStandsForItsPage() {
        let history = [entry("https://github.com/argo", "Argo", visits: 20, typed: 1)]
        let tabs = [CommandBar.Tab(title: "News", url: "https://news.example/", age: 10),
                    CommandBar.Tab(title: "Argo", url: "https://www.github.com/argo/", age: 120)]
        let result = CommandBar.rows(for: "argo", tabs: tabs, shown: 0, history: history, engine: .google, now: now)
        let rows = result.rows.filter { $0.url.contains("github.com/argo") }
        #expect(rows.count == 1)
        #expect(rows.first?.kind == .tab && rows.first?.tab == 1)
    }

    @Test func theShownTabIsNotSuggested() {
        let tabs = [CommandBar.Tab(title: "Argo", url: "https://argo.example/", age: 0)]
        let result = CommandBar.rows(for: "argo", tabs: tabs, shown: 0, history: [], engine: .google, now: now)
        #expect(!result.rows.contains { $0.kind == .tab })
    }

    @Test func popularSitesCompleteBeforeAnyVisit() {
        let result = CommandBar.rows(for: "youtu", tabs: [], shown: nil, history: [], engine: .google, now: now)
        #expect(result.completion == "youtube.com")
        #expect(result.rows.first?.kind == .site)
        #expect(result.rows.first?.url == "https://youtube.com/")
    }

    @Test func linesCarryTheCompletionThenRows() {
        let history = [entry("https://example.com/", "Example\tDomain", visits: 3, typed: 2)]
        let text = CommandBar.lines(CommandBar.rows(for: "exam", tabs: [], shown: nil, history: history, engine: .google, now: now))
        let lines = text.split(separator: "\n", omittingEmptySubsequences: false)
        #expect(lines.first == "example.com")
        #expect(lines.dropFirst().first == "history\t-1\thttps://example.com/\tExample Domain\texample.com")
        #expect(CommandBar.tabs("12\tID\thttps://a.example/\tA\n-1\t\thttps://b.example/\t") ==
                [CommandBar.Tab(title: "A", url: "https://a.example/", age: 12, id: "ID"), CommandBar.Tab(title: "", url: "https://b.example/", age: nil)])
    }

    @Test func historyIsKeptAsTheMacKeepsIt() throws {
        History.load(#"[{"url": "https://example.com/", "title": "Example", "lastVisit": "2026-10-31T09:30:00Z", "visitCount": 12}]"#)
        History.visit(url: "https://example.com/", title: "", now: now)
        History.title(url: "https://example.com/", title: "Example Domain")
        History.typed(url: "https://typed.example", now: now)
        History.visit(url: "file:///C:/notes.txt", title: "Notes", now: now)
        History.title(url: "https://never.example/", title: "Never")
        let saved = try Store.decoder.decode([HistoryEntry].self, from: Data(History.json().utf8))
        #expect(saved.count == 2)
        let example = try #require(saved.first { $0.url == "https://example.com/" })
        #expect(example.visitCount == 13 && example.title == "Example Domain" && example.lastVisit == now)
        // A bare host is counted under the "/" its page loads at, as Chromium records it.
        #expect(saved.first { $0.url == "https://typed.example/" }?.typedCount == 1)
        History.load("not json")
        #expect(History.entries.isEmpty)
    }

    @Test func historyKeepsTheNewestPages() {
        History.load(nil)
        for i in 0..<(History.limit + 3) {
            History.visit(url: "https://p\(i).example/", title: "", now: now.addingTimeInterval(Double(i)))
        }
        #expect(History.entries.count == History.limit)
        #expect(History.entries["https://p0.example/"] == nil)
        #expect(History.entries["https://p\(History.limit + 2).example/"] != nil)
        History.load(nil)
    }

    @Test func theLibraryRanksWhatItWasToldOf() {
        argo_core_history_load(nil)
        argo_core_history_record("https://example.com/", "Example Domain", 0)
        argo_core_history_record("https://example.com/", nil, 2)
        let p = argo_core_command_bar("exam", "", -1, "google", nil, nil, 0, nil)
        defer { argo_core_free(p) }
        #expect(String(cString: p).hasPrefix("example.com\nhistory\t-1\thttps://example.com/\tExample Domain"))
        argo_core_history_load(nil)
    }
}
