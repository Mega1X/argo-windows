import ArgoCore
import Foundation
import Testing

@testable import ArgoCoreC

struct RecentTabsTests {
    typealias Tab = RecentTabs.Tab

    @Test func nextGoesToTheTabShownBeforeAndASecondPressComesBack() {
        // A, B, C in the sidebar; B shown 5 s ago, C 60 s ago, A on screen.
        var tabs = [Tab(age: 0), Tab(age: 5), Tab(age: 60)]
        #expect(RecentTabs.target(tabs, current: 0, step: 1) == 1)
        // B shown: A is now the newest of the rest.
        tabs = [Tab(age: 0.01), Tab(age: 0), Tab(age: 60)]
        #expect(RecentTabs.target(tabs, current: 1, step: 1) == 0)
    }

    @Test func previousGoesToTheTabShownLongestAgo() {
        let tabs = [Tab(age: 0), Tab(age: 5), Tab(age: 60), Tab(age: 30)]
        #expect(RecentTabs.target(tabs, current: 0, step: -1) == 2)
    }

    @Test func leavesOutTabsNeverShownAndUnloadedPinnedTabs() {
        let tabs = [Tab(age: 3, pinned: true, loaded: false), Tab(age: 0), Tab(age: nil), Tab(age: 9)]
        #expect(RecentTabs.target(tabs, current: 1, step: 1) == 3)
        #expect(RecentTabs.target(tabs, current: 1, step: -1) == 3)
        // A loaded pinned tab counts.
        let loaded = [Tab(age: 3, pinned: true, loaded: true), Tab(age: 0), Tab(age: 9)]
        #expect(RecentTabs.target(loaded, current: 1, step: 1) == 0)
    }

    @Test func noneWithOneTab() {
        #expect(RecentTabs.target([Tab(age: 0)], current: 0, step: 1) == nil)
        #expect(RecentTabs.target([Tab(age: 0), Tab(age: nil)], current: 0, step: 1) == nil)
        #expect(RecentTabs.target([], current: 0, step: 1) == nil)
    }

    @Test func aSplitIsOneCardThatOpensItsNewestPane() {
        // A on screen; panes B (20 s) and C (2 s) of split 7; D 10 s.
        let tabs = [Tab(age: 0), Tab(age: 20, split: 7), Tab(age: 2, split: 7), Tab(age: 10)]
        #expect(RecentTabs.target(tabs, current: 0, step: 1) == 2)
        #expect(RecentTabs.target(tabs, current: 0, step: -1) == 3)
        // From a pane, its own split's other pane isn't another card.
        let inSplit = [Tab(age: 30), Tab(age: 0, split: 7), Tab(age: 1, split: 7)]
        #expect(RecentTabs.target(inSplit, current: 1, step: 1) == 0)
    }

    @Test func theCFunctionReadsTheShellsLines() {
        #expect(argo_core_recent_tab("0\t0\t0\t1\n5000\t0\t0\t1\n60000\t0\t0\t1", 0, 1) == 1)
        #expect(argo_core_recent_tab("0\t0\t0\t1\n5000\t0\t0\t1\n60000\t0\t0\t1", 0, -1) == 2)
        #expect(argo_core_recent_tab("0\t0\t0\t1\n-1\t0\t0\t1", 0, 1) == -1)
        #expect(argo_core_recent_tab("", 0, 1) == -1)
        #expect(argo_core_recent_tab(nil, 0, 1) == -1)
    }
}
