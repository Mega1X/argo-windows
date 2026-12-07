import ArgoCore
import Foundation
import Testing

@testable import ArgoCoreC

/// Go to Tab 1–9, Go to Space 1–9 and Next or Previous Space, as the Mac's shortcuts pick.
struct ShortcutsTests {
    func tab(_ section: SidebarTabs.Section, _ url: String, in folder: UUID? = nil) -> SidebarTabs.Tab {
        SidebarTabs.Tab(section: section, id: nil, url: url, title: url, folder: folder)
    }

    /// The window's rule gives the tab the Mac's ItemTable.numberedTab gives, for a space with favorites, a
    /// folder (whose tabs count where it sits), pinned tabs and Today.
    @MainActor @Test func numberedTabsAreTheMacs() throws {
        let folder = UUID()
        var d = SidebarDocument.fresh()
        d = SidebarTabs.write([
            tab(.favorite, "https://a.example/"),
            .folder(.favorite, id: folder, name: "Reading"),
            tab(.favorite, "https://b.example/", in: folder),
            tab(.favorite, "https://c.example/", in: folder),
            tab(.pinned, "https://d.example/"),
            tab(.today, "https://e.example/"),
            tab(.today, "https://f.example/"),
        ], into: d)
        let space = try #require(Spaces.ordered(d).first)
        let rows = SidebarTabs.read(d, space: space.id).filter { $0.kind == .tab }
        #expect(rows.map(\.url) == ["a", "b", "c", "d", "e", "f"].map { "https://\($0).example/" })
        let table = ItemTable(restoring: d.items)
        for number in 1...9 {
            let mac = table.numberedTab(number, in: space)
            let windows = Shortcuts.numberedTab(number, count: rows.count).flatMap { rows[$0].id }
            #expect(windows == mac, "shortcut \(number)")
        }
    }

    @Test func numberedTabs() {
        #expect(Shortcuts.numberedTab(1, count: 3) == 0)
        #expect(Shortcuts.numberedTab(3, count: 3) == 2)
        #expect(Shortcuts.numberedTab(4, count: 3) == nil)
        #expect(Shortcuts.numberedTab(9, count: 3) == 2)
        #expect(Shortcuts.numberedTab(9, count: 12) == 11)
        #expect(Shortcuts.numberedTab(1, count: 0) == nil)
        #expect(Shortcuts.numberedTab(0, count: 3) == nil)
        #expect(Shortcuts.numberedTab(10, count: 12) == nil)
    }

    @Test func spaces() {
        #expect(Shortcuts.numberedSpace(2, count: 3) == 1)
        #expect(Shortcuts.numberedSpace(4, count: 3) == nil)
        #expect(Shortcuts.numberedSpace(9, count: 3) == nil)
        // Next and Previous Space wrap, as the Mac's keys do.
        #expect(Shortcuts.steppedSpace(1, from: 0, count: 3) == 1)
        #expect(Shortcuts.steppedSpace(1, from: 2, count: 3) == 0)
        #expect(Shortcuts.steppedSpace(-1, from: 0, count: 3) == 2)
        #expect(Shortcuts.steppedSpace(-1, from: 1, count: 3) == 0)
        #expect(Shortcuts.steppedSpace(1, from: 0, count: 1) == nil)
        #expect(Shortcuts.steppedSpace(1, from: 5, count: 3) == nil)
    }

    @Test func throughTheCFunction() {
        #expect(argo_core_shortcut_target(0, 9, 0, 4) == 3)
        #expect(argo_core_shortcut_target(0, 5, 0, 4) == -1)
        #expect(argo_core_shortcut_target(1, 1, 0, 2) == 0)
        #expect(argo_core_shortcut_target(2, -1, 0, 2) == 1)
        #expect(argo_core_shortcut_target(7, 1, 0, 2) == -1)
    }
}
