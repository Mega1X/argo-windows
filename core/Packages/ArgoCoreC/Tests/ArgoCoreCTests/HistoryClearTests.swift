import ArgoCore
import Foundation
import Testing

@testable import ArgoCoreC

/// Clear History… takes what the Mac's "Delete browsing data" takes from Argo: history and closed tabs in the time.
struct HistoryClearTests {
    let now = Date(timeIntervalSince1970: 1_796_000_000)

    func entry(_ url: String, ago: TimeInterval) -> HistoryEntry {
        HistoryEntry(url: url, title: url, lastVisit: now.addingTimeInterval(-ago), visitCount: 2)
    }

    func closed(_ url: String, ago: TimeInterval) -> ArchivedItem {
        ArchivedItem(archivedAt: now.addingTimeInterval(-ago), reason: .manual, sourceSpaceID: nil, wasPinned: false,
                     item: SidebarItem.tab(url, title: url, parent: nil))
    }

    var history: [String: HistoryEntry] {
        Dictionary(uniqueKeysWithValues: [entry("https://minutes.example/", ago: 600), entry("https://hours.example/", ago: 7200),
                                          entry("https://days.example/", ago: 86400 * 3)].map { ($0.url, $0) })
    }

    var archive: [ArchivedItem] {
        [closed("https://minutes.example/", ago: 300), closed("https://days.example/", ago: 86400 * 3)]
    }

    @Test func theLastHourGoesAndTheRestStays() throws {
        let range = try #require(HistoryClear.range(period: 0, now: now))
        let cleared = HistoryClear.clearing(range, history: history, archive: archive)
        #expect(Set(cleared.history.keys) == ["https://hours.example/", "https://days.example/"])
        #expect(cleared.archive.map { $0.item.tab?.url } == ["https://days.example/"])
    }

    @Test func eachChoiceIsChromesPeriod() throws {
        #expect(HistoryClear.choices.map(\.period) == [0, 1, 2, 3, 4])
        let day = try #require(HistoryClear.range(period: 1, now: now))
        #expect(HistoryClear.clearing(day, history: history, archive: archive).history.keys.sorted() == ["https://days.example/"])
        let all = try #require(HistoryClear.range(period: 4, now: now))
        let none = HistoryClear.clearing(all, history: history, archive: archive)
        #expect(none.history.isEmpty && none.archive.isEmpty)
        #expect(HistoryClear.range(period: 42, now: now) == nil)
    }

    @Test func theChoicesThroughTheCFunction() {
        let p = argo_core_clear_history_choices()
        defer { argo_core_free(p) }
        #expect(String(cString: p).hasPrefix("0\tLast hour\n1\tLast 24 hours"))
        #expect(argo_core_clear_history(42) == -1)
    }

    @Test func clearHistoryIsACommand() {
        // "clear browsing data" names Clear Browsing Data…, which clears this history too, with cookies and cache.
        for (typed, command) in [("clear history", "clearHistory"), ("clear browsing data", "clearBrowsingData")] {
            let r = CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google)
            #expect(r.rows.first?.kind == .command && r.rows.first?.url == command, "\(typed)")
        }
    }

    @Test func clearCacheAndCookiesAreCommands() {
        let cache = CommandBar.rows(for: "clear cache", tabs: [], shown: nil, history: [], engine: .google)
        #expect(cache.rows.first?.kind == .command && cache.rows.first?.url == "clearCache")
        let cookies = CommandBar.rows(for: "clear cookies", tabs: [], shown: nil, history: [], engine: .google)
        #expect(cookies.rows.first?.kind == .command && cookies.rows.first?.url == "clearCookies")
        // "clear" lists them, Clear Cache first, as the Mac's bar does.
        let both = CommandBar.rows(for: "clear", tabs: [], shown: nil, history: [], engine: .google).rows.map(\.url)
        let at = { (id: String) in both.firstIndex(of: id) }
        #expect(at("clearCache") != nil && at("clearCookies") != nil)
        #expect((at("clearCache") ?? 0) < (at("clearCookies") ?? 0))
    }
}
