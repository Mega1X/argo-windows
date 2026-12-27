import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// Favorites, pinned tabs and Today tabs in sidebar.json, as the Mac keeps them.
struct SidebarTabsTests {
    typealias Tab = SidebarTabs.Tab

    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    @Test func eachTabGoesToItsOwnPlace() throws {
        let fresh = SidebarDocument.fresh()
        let space = try #require(fresh.spaces.first)
        let d = SidebarTabs.write([Tab(section: .today, id: nil, url: "https://t.example/", title: "T"),
                                   Tab(section: .pinned, id: nil, url: "https://p.example/", title: "P"),
                                   Tab(section: .favorite, id: nil, url: "https://f.example/", title: "F")], into: fresh)
        let read = SidebarTabs.read(d)
        #expect(read.map(\.section) == [.favorite, .pinned, .today])
        #expect(read.map(\.url) == ["https://f.example/", "https://p.example/", "https://t.example/"])
        let byID = Dictionary(d.items.map { ($0.id, $0) }, uniquingKeysWith: { a, _ in a })
        #expect(byID[space.pinnedContainerID]?.children.count == 1)
        #expect(byID[space.favoritesContainerID]?.children.count == 1)
        // A pinned tab's page is its pinned page.
        let pinned = try #require(read.first { $0.section == .pinned }?.id.flatMap { byID[$0]?.tab })
        #expect(pinned.savedURL == "https://p.example/")
        // Today alone still reads as before.
        #expect(TodayTabs.read(d).map(\.url) == ["https://t.example/"])
    }

    @Test func aPinnedTabKeepsItsItemAndTakesItsPageAsHome() throws {
        let d = SidebarTabs.write([Tab(section: .today, id: nil, url: "https://a.example/now", title: "A")], into: SidebarDocument.fresh())
        let id = try #require(SidebarTabs.read(d).first?.id)
        let created = try #require(d.items.first { $0.id == id }?.createdAt)
        let pinned = SidebarTabs.write([Tab(section: .pinned, id: id, url: "https://a.example/now", title: "A")], into: d)
        let item = try #require(pinned.items.first { $0.id == id })
        #expect(item.createdAt == created)
        #expect(item.tab?.savedURL == "https://a.example/now")
        #expect(SidebarTabs.read(pinned).map(\.section) == [.pinned])
        // Unpinned, it goes back to Today, still the same item.
        let unpinned = SidebarTabs.write([Tab(section: .today, id: id, url: "https://a.example/now", title: "A")], into: pinned)
        #expect(SidebarTabs.read(unpinned).map(\.id) == [id])
        #expect(SidebarTabs.read(unpinned).map(\.section) == [.today])
        #expect(unpinned.items.filter(\.isTab).count == 1)
    }

    @Test func foldersStayAndClosedTabsGo() throws {
        var d = SidebarDocument.fresh()
        let space = try #require(d.spaces.first)
        let folder = SidebarItem.tabGroup("Work", parent: space.pinnedContainerID)
        d.items.append(folder)
        if let c = d.items.firstIndex(where: { $0.id == space.pinnedContainerID }) { d.items[c].children.append(folder.id) }
        d = SidebarTabs.write([Tab(section: .pinned, id: nil, url: "https://p.example/", title: "P"),
                               Tab(section: .today, id: nil, url: "https://t.example/", title: "T")], into: d)
        let pinnedChildren = try #require(d.items.first { $0.id == space.pinnedContainerID }?.children)
        #expect(pinnedChildren.last == folder.id)
        let left = SidebarTabs.write(SidebarTabs.read(d).filter { $0.section == .today }, into: d)
        #expect(!left.items.contains { $0.tab?.url == "https://p.example/" })
        #expect(left.items.contains { $0.id == folder.id })
    }

    @Test func foldersHoldTabsAndComeBackInOrder() throws {
        let work = UUID()
        let inner = UUID()
        let d = SidebarTabs.write([Tab(section: .pinned, id: nil, url: "https://a.example/", title: "A"),
                                   .folder(.pinned, id: work, name: "Work"),
                                   Tab(section: .pinned, id: nil, url: "https://w.example/", title: "W", folder: work),
                                   .folder(.pinned, id: inner, name: "Inner", in: work),
                                   Tab(section: .pinned, id: nil, url: "https://i.example/", title: "I", folder: inner),
                                   Tab(section: .pinned, id: nil, url: "https://b.example/", title: "B")], into: SidebarDocument.fresh())
        let read = SidebarTabs.read(d)
        #expect(read.map(\.kind) == [.tab, .folder, .tab, .folder, .tab, .tab])
        #expect(read.map(\.title) == ["A", "Work", "W", "Inner", "I", "B"])
        #expect(read.map(\.folder) == [nil, nil, work, work, inner, nil])
        let folder = try #require(d.items.first { $0.id == work })
        #expect(folder.isFolder && folder.title == "Work" && folder.children.count == 2)
        // The tabs inside are pinned tabs, with their pages as home.
        #expect(d.items.first { $0.tab?.url == "https://i.example/" }?.tab?.savedURL == "https://i.example/")
        // Written back as read, nothing changes.
        #expect(SidebarTabs.write(read, into: d) == d)
    }

    @Test func aFolderRenamesMovesAndLeavesWithWhatItHeld() throws {
        let work = UUID()
        let d = SidebarTabs.write([.folder(.pinned, id: work, name: "Work"),
                                   Tab(section: .pinned, id: nil, url: "https://w.example/", title: "W", folder: work),
                                   Tab(section: .pinned, id: nil, url: "https://a.example/", title: "A")], into: SidebarDocument.fresh())
        var read = SidebarTabs.read(d)
        let created = try #require(d.items.first { $0.id == work }?.createdAt)
        // Renamed, and the loose tab moved in.
        read[0].title = "Projects"
        read[2].folder = work
        let moved = SidebarTabs.write(read, into: d)
        let folder = try #require(moved.items.first { $0.id == work })
        #expect(folder.title == "Projects" && folder.createdAt == created && folder.children.count == 2)
        #expect(SidebarTabs.read(moved).map(\.folder) == [nil, work, work])
        // Gone from the list, it takes its tabs with it.
        let left = SidebarTabs.write([], into: moved)
        #expect(!left.items.contains { $0.id == work || $0.isTab })
    }

    @Test func todaysGroupsAreReadWithTheirTabs() throws {
        var d = SidebarDocument.fresh()
        let space = try #require(d.spaces.first)
        let group = SidebarItem.tabGroup("Group", parent: space.todayContainerID)
        let tab = SidebarItem.tab("https://g.example/", parent: group.id)
        d.items += [group, tab]
        if let g = d.items.firstIndex(where: { $0.id == group.id }) { d.items[g].children = [tab.id] }
        if let c = d.items.firstIndex(where: { $0.id == space.todayContainerID }) { d.items[c].children.append(group.id) }
        let read = SidebarTabs.read(d)
        #expect(read.map(\.kind) == [.folder, .tab])
        #expect(read.map(\.section) == [.today, .today])
        #expect(read[0].title == "Group" && read[1].folder == group.id)
        // Written back as read, nothing changes; closed, the group goes with its tab.
        #expect(SidebarTabs.write(read, into: d) == d)
        let written = SidebarTabs.write([], into: d)
        #expect(!written.items.contains { $0.id == tab.id || $0.id == group.id })
    }

    @Test func aNewGroupIsATabGroupAndATabLeavesIt() throws {
        let group = UUID()
        let d = SidebarTabs.write([Tab(section: .today, id: nil, url: "https://a.example/", title: "A"),
                                   .folder(.today, id: group, name: "Toasters"),
                                   Tab(section: .today, id: nil, url: "https://t1.example/", title: "T1", folder: group),
                                   Tab(section: .today, id: nil, url: "https://t2.example/", title: "T2", folder: group)],
                                  into: SidebarDocument.fresh())
        let item = try #require(d.items.first { $0.id == group })
        #expect(item.isTabGroup && item.title == "Toasters" && item.children.count == 2)
        var read = SidebarTabs.read(d)
        #expect(read.map(\.folder) == [nil, nil, group, group])
        // Today's tabs aren't pinned: no home page.
        #expect(d.items.first { $0.tab?.url == "https://t1.example/" }?.tab?.timeLastActiveAt == nil)
        read[3].folder = nil
        let left = SidebarTabs.write(read, into: d)
        #expect(left.items.first { $0.id == group }?.children.count == 1)
        #expect(SidebarTabs.read(left).last?.folder == nil)
    }

    @Test func todaysOtherFoldersStayOutOfTheWindowsHands() throws {
        var d = SidebarDocument.fresh()
        let space = try #require(d.spaces.first)
        // A plain folder in Today (the Mac's live folders are folders there too) isn't one of Today's groups.
        let live = SidebarItem.folder("Pulls", parent: space.todayContainerID)
        d.items.append(live)
        if let c = d.items.firstIndex(where: { $0.id == space.todayContainerID }) { d.items[c].children.append(live.id) }
        #expect(SidebarTabs.read(d).isEmpty)
        #expect(SidebarTabs.write([], into: d).items.contains { $0.id == live.id })
    }

    @Test func aRenamedTabKeepsItsNameAsTheMacDoes() throws {
        let d = SidebarTabs.write([Tab(section: .today, id: nil, url: "https://a.example/", title: "Page", name: "  Mine ")],
                                  into: SidebarDocument.fresh())
        let tab = try #require(SidebarTabs.read(d).first)
        // Trimmed, in the item's title (SidebarItem.title, the Mac's custom name), with the page's title beside it.
        #expect(tab.name == "Mine" && tab.title == "Page")
        let item = try #require(d.items.first { $0.id == tab.id })
        #expect(item.title == "Mine" && item.tab?.savedTitle == "Page")
        // It stays while the page changes and when the tab is pinned.
        var moved = tab
        moved.url = "https://a.example/next"
        moved.title = "Next"
        moved.section = .pinned
        let pinned = SidebarTabs.write([moved], into: d)
        #expect(SidebarTabs.read(pinned).first?.name == "Mine")
        // Nothing left after trimming is no name: the page's title shows again.
        moved.name = "   "
        let cleared = SidebarTabs.write([moved], into: pinned)
        #expect(SidebarTabs.read(cleared).first?.name == nil)
        #expect(cleared.items.first { $0.id == tab.id }?.title == nil)
        // A name the Mac gave is read too.
        var mac = d
        if let i = mac.items.firstIndex(where: { $0.id == tab.id }) { mac.items[i].title = "From the Mac" }
        #expect(SidebarTabs.read(mac).first?.name == "From the Mac")
    }

    @Test func aTabsNameGoesThroughTheCFunctions() {
        let json = take(argo_core_sidebar_set_tabs(nil, nil, "today\t\thttps://a.example/\tPage\ttab\t\t\tMine\ntoday\t\thttps://b.example/\tB\ttab\t\t\t"))
        let lines = take(argo_core_sidebar_tabs(json, nil)).split(separator: "\n").map { $0.split(separator: "\t", omittingEmptySubsequences: false).map(String.init) }
        #expect(lines.count == 2)
        #expect(lines.map { $0.count } == [9, 9])
        #expect(lines[0][3] == "Page" && lines[0][7] == "Mine")
        #expect(lines[1][7] == "")
    }

    @Test func renameTabIsACommand() {
        for typed in ["rename tab", "rename"] {
            let r = CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google)
            #expect(r.rows.first?.kind == .command && r.rows.first?.url == "renameTab", "\(typed): \(r.rows.map { "\($0.kind) \($0.title) \($0.score)" })")
        }
        // Rename Folder… still leads for its own words.
        let folder = CommandBar.rows(for: "rename folder", tabs: [], shown: nil, history: [], engine: .google)
        #expect(folder.rows.first?.url == "renameFolder")
    }

    @Test func aMutedTabStaysMutedAsTheMacKeepsIt() throws {
        let d = SidebarTabs.write([Tab(section: .today, id: nil, url: "https://a.example/", title: "A", muted: true),
                                   Tab(section: .today, id: nil, url: "https://b.example/", title: "B")],
                                  into: SidebarDocument.fresh())
        let read = SidebarTabs.read(d)
        #expect(read.map(\.muted) == [true, false])
        // TabData.muted, where the Mac's Mute / Unmute Tab keeps it.
        #expect(d.items.first { $0.id == read[0].id }?.tab?.muted == true)
        // It stays when the tab is pinned, and goes when unmuted.
        var moved = read[0]
        moved.section = .pinned
        let pinned = SidebarTabs.write([moved, read[1]], into: d)
        #expect(SidebarTabs.read(pinned).first?.muted == true)
        moved.muted = false
        #expect(SidebarTabs.read(SidebarTabs.write([moved, read[1]], into: pinned)).map(\.muted) == [false, false])
        // Through the C functions: a ninth field, "1" for muted.
        let json = take(argo_core_sidebar_set_tabs(nil, nil, "today\t\thttps://m.example/\tM\ttab\t\t\t\t1"))
        let line = take(argo_core_sidebar_tabs(json, nil)).split(separator: "\t", omittingEmptySubsequences: false)
        #expect(line.count == 9 && line[8] == "1")
    }

    @Test func muteTabIsACommand() {
        // The website check types "mute tab": the command leads, not a search for the words.
        for typed in ["mute", "mute tab", "unmute tab"] {
            let r = CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google)
            #expect(r.rows.first?.kind == .command && r.rows.first?.url == "muteTab", "\(typed)")
        }
    }

    @Test func throughTheCFunctions() {
        let json = take(argo_core_sidebar_set_tabs(nil, nil, "pinned\t\thttps://p.example/\tP\ntoday\t\thttps://t.example/\tT\nnone\t\thttps://x.example/\tX"))
        let lines = take(argo_core_sidebar_tabs(json, nil)).split(separator: "\n").map { $0.split(separator: "\t", omittingEmptySubsequences: false) }
        #expect(lines.map { String($0[0]) } == ["pinned", "today"])
        #expect(lines.map { String($0[2]) } == ["https://p.example/", "https://t.example/"])
        #expect(UUID(uuidString: String(lines[0][1])) != nil)
        // A folder line, and a tab inside it.
        let f = "0F000000-0000-0000-0000-000000000001"
        let foldered = take(argo_core_sidebar_set_tabs(nil, nil, "pinned\t\(f)\t\tWork\tfolder\t\npinned\t\thttps://w.example/\tW\ttab\t\(f)"))
        let back = take(argo_core_sidebar_tabs(foldered, nil)).split(separator: "\n").map { $0.split(separator: "\t", omittingEmptySubsequences: false).map(String.init) }
        #expect(back.count == 2)
        #expect(back[0][1] == f && back[0][3] == "Work" && back[0][4] == "folder")
        #expect(back[1][4] == "tab" && back[1][5] == f)
    }
}
