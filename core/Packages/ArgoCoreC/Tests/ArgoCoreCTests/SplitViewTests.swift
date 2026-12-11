import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// Split View in sidebar.json, as the Mac keeps it: a split item in Today whose children are its panes.
struct SplitViewTests {
    typealias Tab = SidebarTabs.Tab

    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    let splitID = UUID(uuidString: "5B000000-0000-0000-0000-000000000001")!

    func written() -> SidebarDocument {
        SidebarTabs.write([Tab(section: .today, id: nil, url: "https://before.example/", title: "Before"),
                           .split(id: splitID, vertical: true, focus: 1),
                           Tab(section: .today, id: nil, url: "https://a.example/", title: "A", folder: splitID),
                           Tab(section: .today, id: nil, url: "https://b.example/", title: "B", folder: splitID),
                           Tab(section: .today, id: nil, url: "https://after.example/", title: "After")],
                          into: SidebarDocument.fresh())
    }

    @Test func aSplitIsTheMacsSplitItem() throws {
        let d = written()
        let space = try #require(d.spaces.first)
        let byID = Dictionary(d.items.map { ($0.id, $0) }, uniquingKeysWith: { a, _ in a })
        let today = try #require(byID[space.todayContainerID]?.children)
        #expect(today.count == 3 && today[1] == splitID)
        let split = try #require(byID[splitID])
        #expect(split.isSplit && split.parentID == space.todayContainerID)
        #expect(split.children.compactMap { byID[$0]?.tab?.url } == ["https://a.example/", "https://b.example/"])
        #expect(split.split?.orientation == .vertical)
        #expect(split.focusedPaneID == split.children[1])
        #expect(split.children.allSatisfy { byID[$0]?.parentID == splitID })
        #expect(split.displayTitle == "Split View")
    }

    @Test func itReadsBackAsWritten() throws {
        let read = SidebarTabs.read(written())
        #expect(read.map(\.kind) == [.tab, .split, .tab, .tab, .tab])
        #expect(read[1].id == splitID && read[1].vertical && read[1].focus == 1)
        #expect(read[2].folder == splitID && read[3].folder == splitID && read[4].folder == nil)
        // Through the C form too.
        let again = SidebarTabs.parse(SidebarTabs.lines(read))
        #expect(again.map(\.kind) == read.map(\.kind) && again[1].vertical && again[1].focus == 1 && again[3].folder == splitID)
    }

    @Test func savingAgainKeepsTheItemsAndWhatWindowsDoesntUse() throws {
        var d = written()
        // The Mac's widths for the panes, from a drag.
        let i = try #require(d.items.firstIndex { $0.id == splitID })
        let panes = d.items[i].children
        if case .split(var data) = d.items[i].data {
            data.widthFactors = [panes[0]: 0.3, panes[1]: 0.7]
            d.items[i].data = .split(data)
        }
        var read = SidebarTabs.read(d)
        read[1].vertical = false
        read[1].focus = 0
        let again = SidebarTabs.write(read, into: d)
        let split = try #require(again.items.first { $0.id == splitID })
        #expect(split.children == panes)
        #expect(split.split?.orientation == .horizontal && split.focusedPaneID == panes[0])
        #expect(split.split?.widthFactors.count == 2)
        #expect(again.items.filter(\.isTab).count == 4)
    }

    @Test func expandCurrentSplitIsKeptAsTheMacsWidthFactors() throws {
        let d = written()
        var read = SidebarTabs.read(d)
        #expect(read[1].widths == [nil, nil])
        // Expand Current Split on the second pane: Arc's factors 0 and 1.
        read[1].widths = [0, 1]
        let expanded = SidebarTabs.write(SidebarTabs.parse(SidebarTabs.lines(read)), into: d)
        let split = try #require(expanded.items.first { $0.id == splitID })
        #expect(split.split?.widthFactors == [split.children[0]: 0, split.children[1]: 1])
        let back = SidebarTabs.read(expanded)
        #expect(back[1].widths == [0, 1])
        #expect(SidebarTabs.lines(back).split(separator: "\n")[1].hasSuffix("\tvertical\t1\t0.0,1.0"))
        // Equal shares again: none stored, as after a double-click on the Mac's divider.
        var equal = back
        equal[1].widths = [nil, nil]
        let cleared = SidebarTabs.write(SidebarTabs.parse(SidebarTabs.lines(equal)), into: expanded)
        #expect(cleared.items.first { $0.id == splitID }?.split?.widthFactors.isEmpty == true)
        // A line without the field (an older shell) leaves the file's widths alone.
        #expect(SidebarTabs.parse("today\t\(splitID.uuidString)\t\t\tsplit\t\t\t\t\tvertical\t1")[0].widths == nil)
        #expect(SidebarTabs.widthList("0.25,,x") == [0.25, nil, nil])
    }

    @Test func aSplitLeftWithOnePaneGoesAndThePaneTakesItsPlace() throws {
        let d = written()
        var read = SidebarTabs.read(d)
        let a = try #require(read[2].id)
        read.remove(at: 3)  // B closed
        let again = SidebarTabs.write(read, into: d)
        #expect(!again.items.contains { $0.id == splitID })
        let space = try #require(again.spaces.first)
        let today = try #require(again.items.first { $0.id == space.todayContainerID }?.children)
        #expect(today.count == 3 && today[1] == a)
        #expect(again.items.first { $0.id == a }?.parentID == space.todayContainerID)
        #expect(SidebarTabs.read(again).map(\.kind) == [.tab, .tab, .tab])
    }

    @Test func aPaneSeparatedGoesAfterTheSplit() throws {
        let d = written()
        var read = SidebarTabs.read(d)
        var a = read.remove(at: 2)
        a.folder = nil
        read.insert(a, at: 3)  // after B
        let again = SidebarTabs.read(SidebarTabs.write(read, into: d))
        #expect(again.map(\.kind) == [.tab, .tab, .tab, .tab])
        #expect(again.map(\.url) == ["https://before.example/", "https://b.example/", "https://a.example/", "https://after.example/"])
    }

    @Test func aSplitClosedTakesItsPanes() throws {
        let d = written()
        let read = SidebarTabs.read(d).filter { $0.folder == nil && $0.kind == .tab }
        let again = SidebarTabs.write(read, into: d)
        #expect(!again.items.contains { $0.id == splitID } && again.items.filter(\.isTab).count == 2)
    }

    @Test func aPinnedSplitStaysAsItIs() throws {
        var d = SidebarDocument.fresh()
        let space = try #require(d.spaces.first)
        var split = SidebarItem.split(parent: space.pinnedContainerID)
        let pane = SidebarItem.tab("https://p.example/", title: "P", parent: split.id)
        split.children = [pane.id]
        d.items += [split, pane]
        if let c = d.items.firstIndex(where: { $0.id == space.pinnedContainerID }) { d.items[c].children.append(split.id) }
        #expect(SidebarTabs.read(d).isEmpty)
        let again = SidebarTabs.write([Tab(section: .today, id: nil, url: "https://t.example/", title: "T")], into: d)
        #expect(again.items.contains { $0.id == split.id } && again.items.contains { $0.id == pane.id })
    }

    @Test func theBarFindsTheMacsSplitCommands() {
        for (typed, id) in [("split", "addSplitView"), ("add split", "addSplitView"), ("close pane", "closeSplitPane"),
                            ("separate", "separateFromSplit"), ("unsplit", "separateFromSplit"),
                            ("flip split", "flipSplitOrientation"), ("vertical split", "flipSplitOrientation"),
                            ("expand", "expandSplitPane"), ("expand split view", "expandSplitPane"), ("maximize", "expandSplitPane"),
                            ("expand current split", "expandSplitPane")] {
            let r = CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google)
            #expect(r.rows.first?.kind == .command && r.rows.first?.url == id, "\(typed)")
        }
    }

    @Test func fourPanesOrEightWithTheSetting() {
        #expect(privacySwitches(nil).contains("splitPanes=4"))
        #expect(privacySwitches(#"{"splitMorePanes": true}"#).contains("splitPanes=8"))
    }
}
