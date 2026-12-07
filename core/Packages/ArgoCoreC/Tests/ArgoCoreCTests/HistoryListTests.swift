import ArgoCore
import Foundation
import Testing

@testable import ArgoCoreC

/// View History lists history.json's visited pages, the latest first.
struct HistoryListTests {
    let now = Date(timeIntervalSince1970: 1_796_000_000)

    func entry(_ url: String, _ title: String, ago: TimeInterval, visits: Int = 1) -> HistoryEntry {
        HistoryEntry(url: url, title: title, lastVisit: now.addingTimeInterval(-ago), visitCount: visits)
    }

    @Test func theLatestVisitComesFirst() {
        let listed = HistoryList.visited([
            entry("https://old.example/", "Old", ago: 86400 * 3),
            entry("https://new.example/", "New", ago: 60),
            entry("https://typed.example/", "", ago: 10, visits: 0),  // only typed in the bar, never opened
            entry("https://b.example/", "B", ago: 3600),
            entry("https://a.example/", "A", ago: 3600),
        ])
        #expect(listed.map(\.url) == ["https://new.example/", "https://a.example/", "https://b.example/", "https://old.example/"])
        #expect(HistoryList.visited(listed, limit: 2).count == 2)
        #expect(HistoryList.visited(listed, limit: -1).isEmpty)
    }

    @Test func linesKeepEachPageOnOne() {
        let text = HistoryList.lines([entry("https://a.example/", "Tabs\tand\nlines", ago: 0)])
        #expect(text == "https://a.example/\tTabs and lines\t1796000000")
        #expect(HistoryList.lines([]) == "")
    }

    @Test func viewHistoryIsACommand() {
        for typed in ["history", "browsing hist"] {
            let r = CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google)
            #expect(r.rows.contains { $0.kind == .command && $0.url == HistoryPage.action && $0.title == "View History" }, "\(typed)")
        }
    }
}
