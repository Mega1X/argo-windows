import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// Spaces in sidebar.json, and the command bar's commands, "Switch to" and "Move Tab to" rows.
struct SpacesTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    func twoSpaces() -> (document: SidebarDocument, first: UUID, second: UUID) {
        let fresh = SidebarDocument.fresh()
        let added = Spaces.adding(to: fresh)
        return (added.document, fresh.spaces[0].id, added.id)
    }

    @Test func aNewSpaceComesLastWithItsOwnContainers() throws {
        let (document, first, second) = twoSpaces()
        #expect(Spaces.ordered(document).map(\.id) == [first, second])
        let space = try #require(document.spaces.last)
        #expect(space.title == "Space 2")
        for id in [space.favoritesContainerID, space.pinnedContainerID, space.todayContainerID] {
            #expect(document.items.contains { $0.id == id })
        }
        #expect(Spaces.adding(to: document).document.spaces.last?.title == "Space 3")
        // The Mac reads it back.
        let data = try Store.encoder.encode(document)
        let read = try Store.decoder.decode(SidebarDocument.self, from: data)
        #expect(read.spaceOrder == [first, second])
    }

    @Test func eachSpaceKeepsItsOwnTodayTabs() {
        let (document, first, second) = twoSpaces()
        var d = TodayTabs.write([TodayTab(id: nil, url: "https://a.example/", title: "A")], into: document, space: first)
        d = TodayTabs.write([TodayTab(id: nil, url: "https://b.example/", title: "B")], into: d, space: second)
        #expect(TodayTabs.read(d, space: first).map(\.url) == ["https://a.example/"])
        #expect(TodayTabs.read(d, space: second).map(\.url) == ["https://b.example/"])
        #expect(TodayTabs.read(d).map(\.url) == ["https://a.example/"])  // nil: the first space
        #expect(TodayTabs.read(d, space: UUID()).map(\.url) == ["https://a.example/"])
    }

    @Test func aMovedTabGoesLastInTheOtherSpace() {
        let (document, _, second) = twoSpaces()
        var d = TodayTabs.write([TodayTab(id: nil, url: "https://b.example/", title: "B")], into: document, space: second)
        d = Spaces.addingTab(url: "https://m.example/", title: "M", to: second, in: d)
        #expect(TodayTabs.read(d, space: second).map(\.url) == ["https://b.example/", "https://m.example/"])
        #expect(Spaces.addingTab(url: "https://x.example/", title: "", to: UUID(), in: d) == d)
    }

    @Test func throughTheCFunctions() {
        let json = take(argo_core_sidebar_add_space(nil))
        let spaces = take(argo_core_sidebar_spaces(json)).split(separator: "\n").map { $0.split(separator: "\t") }
        #expect(spaces.map { String($0[1]) } == ["Personal", "Space 2"])
        let second = String(spaces[1][0])
        let moved = take(argo_core_sidebar_add_today_tab(json, second, "https://m.example/", "M"))
        #expect(take(argo_core_sidebar_today_tabs(moved, second)).hasSuffix("\thttps://m.example/\tM"))
        #expect(take(argo_core_sidebar_today_tabs(moved, nil)) == "")
    }

    let spaces = [CommandBar.SpaceEntry(id: "P", title: "Personal"), CommandBar.SpaceEntry(id: "W", title: "Work")]

    @Test func aCommandTheTextNamesComesFirst() {
        let r = CommandBar.rows(for: "dupl", tabs: [], shown: nil, history: [], engine: .google)
        #expect(r.rows.first?.kind == .command)
        #expect(r.rows.first?.url == "duplicateTab")
        #expect(r.rows.first?.title == "Duplicate Tab")
        #expect(r.rows[1].kind == .search)
        #expect(r.completion == nil)
    }

    @Test func triggersNameCommandsToo() {
        let r = CommandBar.rows(for: "devt", tabs: [], shown: nil, history: [], engine: .google)
        #expect(r.rows.contains { $0.kind == .command && $0.url == "devTools" })
        let one = CommandBar.rows(for: "d", tabs: [], shown: nil, history: [], engine: .google)
        #expect(!one.rows.contains { $0.kind == .command })  // two letters at least
    }

    @Test func theOtherSpacesCanBeSwitchedToAndMovedTo() {
        let tab = [CommandBar.Tab(title: "Page", url: "https://p.example/", age: 0)]
        let r = CommandBar.rows(for: "work", tabs: tab, shown: 0, history: [], engine: .google, spaces: spaces, shownSpace: "P")
        #expect(r.rows.first?.kind == .search)  // a space isn't a command: what was typed stays first
        let switchRow = r.rows.first { $0.kind == .space }
        #expect(switchRow?.title == "Switch to Work")
        #expect(switchRow?.url == "W")
        #expect(!r.rows.contains { $0.kind == .space && $0.url == "P" })
        let move = CommandBar.rows(for: "move", tabs: tab, shown: 0, history: [], engine: .google, spaces: spaces, shownSpace: "P")
        #expect(move.rows.contains { $0.kind == .move && $0.title == "Move Tab to Work" && $0.url == "W" })
        let noTab = CommandBar.rows(for: "move", tabs: [], shown: nil, history: [], engine: .google, spaces: spaces, shownSpace: "P")
        #expect(!noTab.rows.contains { $0.kind == .move })
    }

    @Test func theCFunctionTakesTheSpaces() {
        let p = argo_core_command_bar("work", "0\thttps://p.example/\tPage", 0, "google", "P\tPersonal\nW\tWork", "P", 0)
        let text = take(p)
        #expect(text.contains("\nspace\t-1\tW\tSwitch to Work\tSpace"))
        #expect(!text.contains("\tP\tSwitch to"))
    }
}
