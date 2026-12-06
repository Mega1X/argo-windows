import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// The window's tabs go into sidebar.json as the Mac's Today tabs, and come back out in the same order.
struct TodayTabsTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    @Test func aFreshSidebarHasNoTabs() {
        #expect(take(argo_core_sidebar_today_tabs(nil, nil)) == "")
        #expect(TodayTabs.read(SidebarDocument.fresh()).isEmpty)
    }

    @Test func tabsGoInAndComeBackInOrder() throws {
        let json = take(argo_core_sidebar_set_today_tabs(nil, nil, "\thttps://a.example/\tA\n\thttps://b.example/\tB"))
        let lines = take(argo_core_sidebar_today_tabs(json, nil)).split(separator: "\n").map { $0.split(separator: "\t", omittingEmptySubsequences: false) }
        #expect(lines.count == 2)
        #expect(lines.map { String($0[1]) } == ["https://a.example/", "https://b.example/"])
        #expect(lines.map { String($0[2]) } == ["A", "B"])
        #expect(lines.allSatisfy { UUID(uuidString: String($0[0])) != nil })
        // What the Mac reads: two tabs under the first space's Today.
        let document = try Store.decoder.decode(SidebarDocument.self, from: Data(json.utf8))
        let today = try #require(document.items.first { $0.id == document.spaces[0].todayContainerID })
        #expect(today.children.count == 2)
        #expect(document.items.filter(\.isTab).allSatisfy { $0.parentID == today.id })
    }

    @Test func aKeptTabKeepsItsItemAndAClosedOneLeaves() throws {
        let first = TodayTabs.write([TodayTab(id: nil, url: "https://a.example/", title: "A"),
                                     TodayTab(id: nil, url: "https://b.example/", title: "B")], into: SidebarDocument.fresh())
        let tabs = TodayTabs.read(first)
        let a = try #require(tabs.first?.id)
        let created = try #require(first.items.first { $0.id == a }?.createdAt)
        // A navigated away, B closed, C opened above A.
        let second = TodayTabs.write([TodayTab(id: nil, url: "https://c.example/", title: "C"),
                                      TodayTab(id: a, url: "https://a.example/next", title: "A2")], into: first)
        let read = TodayTabs.read(second)
        #expect(read.map(\.url) == ["https://c.example/", "https://a.example/next"])
        #expect(read[1].id == a && read[1].title == "A2")
        #expect(second.items.first { $0.id == a }?.createdAt == created)
        #expect(!second.items.contains { $0.tab?.url == "https://b.example/" })
    }

    @Test func pinnedTabsFoldersAndOtherSpacesStay() throws {
        var document = SidebarDocument.fresh()
        let space = document.spaces[0]
        let pinned = SidebarItem.tab("https://pinned.example/", title: "Pinned", parent: space.pinnedContainerID)
        let folder = SidebarItem.folder("Reading", parent: space.todayContainerID)
        let inFolder = SidebarItem.tab("https://in-folder.example/", parent: folder.id)
        document.items += [pinned, folder, inFolder]
        for (i, item) in document.items.enumerated() {
            if item.id == space.pinnedContainerID { document.items[i].children = [pinned.id] }
            if item.id == space.todayContainerID { document.items[i].children = [folder.id] }
            if item.id == folder.id { document.items[i].children = [inFolder.id] }
        }
        let written = TodayTabs.write([TodayTab(id: nil, url: "https://new.example/", title: "")], into: document)
        #expect(written.items.contains { $0.id == pinned.id })
        #expect(written.items.contains { $0.id == inFolder.id })
        let today = try #require(written.items.first { $0.id == space.todayContainerID })
        #expect(today.children.count == 2 && today.children.last == folder.id)
        #expect(TodayTabs.read(written).map(\.url) == ["https://new.example/"])
    }

    @Test func titlesStayOnOneLine() {
        let text = TodayTabs.lines([TodayTab(id: nil, url: "https://a.example/", title: "One\tTwo\nThree")])
        #expect(text == "\thttps://a.example/\tOne Two Three")
        #expect(TodayTabs.parse(text) == [TodayTab(id: nil, url: "https://a.example/", title: "One Two Three")])
        #expect(TodayTabs.parse("not-a-uuid\t\tno address\n") == [])
    }
}
