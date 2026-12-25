import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// The recent pages beside a favorite, and the bar's tabs of every space.
struct RecentPagesTests {
    private let now = Date(timeIntervalSince1970: 1_800_000_000)

    private func asked(_ url: String) -> RecentPages.Asked {
        RecentPages.Asked(url: url, title: "Linear", dark: true, now: now.timeIntervalSince1970, icon: "data:x")
    }

    @Test func aTabListsThePagesVisitedOnItsSite() throws {
        let history = [HistoryEntry(url: "https://linear.app/argo/issue/A-1", title: "A-1 Sail", lastVisit: now.addingTimeInterval(-7200), visitCount: 1),
                       HistoryEntry(url: "https://linear.app/argo/issue/A-2", title: "A-2 Oar", lastVisit: now.addingTimeInterval(-60), visitCount: 1),
                       HistoryEntry(url: "https://example.com/", title: "Example", lastVisit: now, visitCount: 9)]
        let state = try #require(RecentPages.state(asked("https://linear.app/argo"), settings: AppSettings(), history: history))
        #expect(state.tabs.map(\.id) == [1, 2] && state.tabs.map(\.age) == ["1 minute ago", "2 hours ago"])
        #expect(state.tabs.map(\.url) == ["https://linear.app/argo/issue/A-2", "https://linear.app/argo/issue/A-1"])
        #expect(state.newURL == "https://linear.app/new" && state.newLabel == "New Issue" && state.tabs[0].icon == "data:x")
    }

    @Test func otherSitesAndTheSettingOffHaveNone() {
        #expect(RecentPages.state(asked("https://example.com/"), settings: AppSettings(), history: []) == nil)
        #expect(RecentPages.state(asked("https://figma.com/files"), settings: AppSettings(), history: [])?.tabs.isEmpty == true)
        var off = AppSettings()
        off.recentPagesPreviews = false
        #expect(RecentPages.state(asked("https://figma.com/files"), settings: off, history: []) == nil)
    }

    @Test(arguments: ["recentPagesPreviews", "commandBarCurrentSpaceOnly"]) func theSettingsAreOnAsOnTheMac(_ key: String) {
        #expect(SettingsPage.rows(nil).first { $0.key == key }?.value == "1")
        let off = SettingsPage.setting(key, to: "0", in: nil)
        #expect(SettingsPage.rows(off).first { $0.key == key }?.value == "0")
    }

    @Test func aTabSwitchedToOftenComesFirst() throws {
        let often = UUID().uuidString, seldom = UUID().uuidString
        var ranking = RankingData()
        for n in 0..<12 { ranking = CommandRanking.shown(often, in: ranking, now: now.addingTimeInterval(Double(n) - 60)) }
        #expect(ranking.recentlySwitchedToTabs[try #require(UUID(uuidString: often))]?.count == 10)
        #expect(CommandRanking.shown("not one", in: ranking) == ranking)
        #expect(CommandRanking.switched(to: often, ranking: ranking, now: now) == 30)
        #expect(CommandRanking.switched(to: seldom, ranking: ranking, now: now) == 0)
        let tabs = [CommandBar.Tab(title: "Harbour one", url: "https://one.example/", age: 50, id: seldom),
                    CommandBar.Tab(title: "Harbour two", url: "https://two.example/", age: 50, id: often)]
        func first(_ r: RankingData) -> Int? {
            CommandBar.rows(for: "harbour", tabs: tabs, shown: nil, history: [], engine: .google, ranking: r, now: now).rows.first { $0.kind == .tab }?.tab
        }
        #expect(first(RankingData()) == 0 && first(ranking) == 1)
    }
}
