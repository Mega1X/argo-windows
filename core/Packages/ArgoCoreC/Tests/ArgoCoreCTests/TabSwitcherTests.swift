@testable import ArgoCoreC
import Foundation
import Testing

/// The tab switcher: the Mac's cards and keys, with Windows' key codes.
struct TabSwitcherTests {
    let now = Date(timeIntervalSince1970: 1_000_000)

    @Test func cardsGoByWhenEachWasShownWithTheTabOnScreenFirst() {
        let tabs = [RecentTabs.Tab(age: 30), RecentTabs.Tab(age: nil), RecentTabs.Tab(age: 5), RecentTabs.Tab(age: 100)]
        #expect(WindowsTabSwitcher.cards(tabs, current: 1, now: now) == [1, 2, 0, 3])
    }

    @Test func atMostFiveCards() {
        let tabs = (0..<8).map { RecentTabs.Tab(age: Double($0 + 1)) }
        let cards = WindowsTabSwitcher.cards(tabs, current: 7, now: now)
        #expect(cards == [7, 0, 1, 2, 3])
    }

    @Test func pinnedTabsWithoutAPageAreLeftOut() {
        let tabs = [RecentTabs.Tab(age: 1, pinned: true, loaded: false), RecentTabs.Tab(age: 2), RecentTabs.Tab(age: nil)]
        #expect(WindowsTabSwitcher.cards(tabs, current: 2, now: now) == [2, 1])
        #expect(WindowsTabSwitcher.cards(tabs, current: 5, now: now).isEmpty)
    }

    @Test func theFirstPressAndMoves() {
        #expect(WindowsTabSwitcher.firstCard(count: 1, step: 1) == 0)
        #expect(WindowsTabSwitcher.firstCard(count: 4, step: 1) == 1)
        #expect(WindowsTabSwitcher.firstCard(count: 4, step: -1) == 3)
        #expect(WindowsTabSwitcher.moved(3, by: 1, count: 4) == 0)
        #expect(WindowsTabSwitcher.moved(0, by: -1, count: 4) == 3)
    }

    @Test func keys() {
        #expect(WindowsTabSwitcher.key(0x09, shift: false) == .move(1))
        #expect(WindowsTabSwitcher.key(0x09, shift: true) == .move(-1))
        #expect(WindowsTabSwitcher.key(0xC0, shift: false) == .move(-1))
        #expect(WindowsTabSwitcher.key(0x27, shift: false) == .move(1))
        #expect(WindowsTabSwitcher.key(0x25, shift: false) == .move(-1))
        #expect(WindowsTabSwitcher.key(0x1B, shift: false) == .cancel)
        #expect(WindowsTabSwitcher.key(0x0D, shift: false) == .commit)
        #expect(WindowsTabSwitcher.key(0x41, shift: false) == nil)
    }

    @Test func throughTheCFunctions() {
        let p = argo_core_switcher_cards("5000\t0\t0\t1\n-1\t0\t0\t1\n1000\t0\t0\t1", 1)
        defer { argo_core_free(p) }
        #expect(String(cString: p) == "1,2,0")
        #expect(argo_core_switcher_key(0x1B, 0) == 3)
        #expect(argo_core_switcher_key(0x09, 1) == -1)
        #expect(argo_core_switcher_key(0x41, 0) == 0)
    }
}
