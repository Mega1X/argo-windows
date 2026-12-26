import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// Reset Pinned Tab and the collapsible pinned section, as the Mac has them.
struct PinnedTabsTests {
    typealias Tab = SidebarTabs.Tab

    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    /// A pinned tab, a favorite in a folder and a Today tab, each of which then went to another page.
    func pinnedAway() throws -> (SidebarDocument, pinned: UUID, favorite: UUID, today: UUID) {
        var d = SidebarTabs.write([Tab(section: .favorite, id: nil, url: "", title: "Work", kind: .folder),
                                   Tab(section: .pinned, id: nil, url: "https://home.example/", title: "Home"),
                                   Tab(section: .today, id: nil, url: "https://t.example/", title: "T")], into: .fresh())
        var read = SidebarTabs.read(d)
        let folder = try #require(read[0].id)
        d = SidebarTabs.write([read[0], Tab(section: .favorite, id: nil, url: "https://fav.example/", title: "Fav", folder: folder),
                               read[1], read[2]], into: d)
        read = SidebarTabs.read(d)
        let favorite = try #require(read[1].id), pinned = try #require(read[2].id), today = try #require(read[3].id)
        read[1].url = "https://fav.example/away"
        read[1].title = "Away"
        read[2].url = "https://home.example/away"
        read[2].title = "Away"
        read[3].url = "https://t.example/away"
        return (SidebarTabs.write(read, into: d), pinned, favorite, today)
    }

    @Test func aPinnedTabGoesBackToItsHome() throws {
        let (d, pinned, favorite, today) = try pinnedAway()
        #expect(PinnedHome.home(d, item: pinned) == .init(url: "https://home.example/", title: "Home"))
        // A favorite counts as pinned (SidebarStore.isPinned), in a folder too.
        #expect(PinnedHome.home(d, item: favorite)?.url == "https://fav.example/")
        // A Today tab has no home to go back to, and nor has an unknown item.
        #expect(PinnedHome.home(d, item: today) == nil)
        #expect(PinnedHome.home(d, item: UUID()) == nil)
        #expect(take(argo_core_sidebar_pinned_home(String(decoding: try Store.encoder.encode(d), as: UTF8.self), pinned.uuidString))
                == "https://home.example/\tHome")
        #expect(take(argo_core_sidebar_pinned_home(nil, pinned.uuidString)) == "")
    }

    @Test func aPinnedTabsHomeCanChange() throws {
        let (d, pinned, favorite, today) = try pinnedAway()
        // Away from it, the tab keeps its page and only the home changes.
        let edited = try #require(PinnedHome.setting(" new.example/start ", item: pinned, in: d))
        #expect(PinnedHome.home(edited, item: pinned) == .init(url: "https://new.example/start", title: nil))
        let page = { (d: SidebarDocument, id: UUID) in d.items.first { $0.id == id }?.tab }
        #expect(page(edited, pinned)?.url == "https://home.example/away" && page(edited, pinned)?.savedTitle == "Away")
        // On it, the tab goes along.
        let there = try #require(PinnedHome.replacing(item: favorite, in: d))
        #expect(PinnedHome.home(there, item: favorite) == .init(url: "https://fav.example/away", title: "Away"))
        let moved = try #require(PinnedHome.setting("https://b.example/", item: favorite, in: there))
        #expect(page(moved, favorite)?.url == "https://b.example/" && page(moved, favorite)?.savedTitle == "")
        // Words aren't an address, and a Today tab has no home.
        #expect(PinnedHome.setting("two words", item: pinned, in: d) == nil)
        #expect(PinnedHome.setting("javascript:alert(1)", item: pinned, in: d) == nil)
        #expect(PinnedHome.setting("https://b.example/", item: today, in: d) == nil && PinnedHome.replacing(item: today, in: d) == nil)
        // The shell's own save keeps it.
        #expect(PinnedHome.home(SidebarTabs.write(SidebarTabs.read(edited), into: edited), item: pinned)?.url == "https://new.example/start")
        let json = String(decoding: try Store.encoder.encode(d), as: UTF8.self)
        let after = take(argo_core_sidebar_set_pinned_home(json, pinned.uuidString, nil))
        #expect(take(argo_core_sidebar_pinned_home(after, pinned.uuidString)) == "https://home.example/away\tAway")
        #expect(take(argo_core_sidebar_set_pinned_home(json, pinned.uuidString, "nothing here")) == "")
    }

    let mac = """
    {"sidebarWidth": 280, "expandedFolders": ["D0000000-0000-0000-0000-000000000002"],
     "collapsedPinnedSpaces": ["A0000000-0000-0000-0000-000000000002"], "littleWindowSize": "{480, 640}"}
    """

    @Test func theMacsCollapsedSectionsAreReadAndKept() throws {
        let a2 = UUID(uuidString: "A0000000-0000-0000-0000-000000000002")!
        #expect(PinnedSection.collapsed(mac) == [a2])
        #expect(PinnedSection.collapsed(nil).isEmpty)
        #expect(PinnedSection.collapsed("not json").isEmpty)
        let a1 = UUID(uuidString: "A0000000-0000-0000-0000-000000000001")!
        let written = PinnedSection.setting([a1, a2], in: mac)
        #expect(PinnedSection.collapsed(written) == [a1, a2])
        #expect(FolderState.expanded(written) == FolderState.expanded(mac))
        #expect(written.contains("littleWindowSize"))
        let prefs = try Store.decoder.decode(WindowPrefs.self, from: Data(written.utf8))
        #expect(prefs.sidebarWidth == 280)
        let c = take(argo_core_windows_set_collapsed_pinned(nil, "\(a1.uuidString)\nnot an id"))
        #expect(take(argo_core_windows_collapsed_pinned(c)) == a1.uuidString)
        #expect(take(argo_core_windows_collapsed_pinned(take(argo_core_windows_set_collapsed_pinned(c, "")))) == "")
    }

    @Test func aCollapsedSectionListsTheOpenRowAndTheLastOne() {
        #expect(take(argo_core_pinned_listed("b", "d", "a\nb\nc\nd")) == "b\nd")
        #expect(take(argo_core_pinned_listed("", "c", "a\nb\nc")) == "c")
        #expect(take(argo_core_pinned_listed("", "", "a\nb")) == "")
        // A row that left the pinned tabs isn't listed.
        #expect(take(argo_core_pinned_listed("x", "", "a\nb")) == "")
    }

    @Test func theBarHasBoth() {
        let ids = CommandBar.commands.map(\.id)
        #expect(ids.contains("resetTab"))
        #expect(ids.contains("collapsePinned"))
        #expect(ids.contains("resetSpaceTabs"))
        // The website check's phrases each pick their own command first.
        for (typed, id) in [("reset pinned", "resetTab"), ("reset all", "resetSpaceTabs"), ("collapse pinned", "collapsePinned"),
                            ("next split", "nextSplitPane"), ("previous split", "previousSplitPane")] {
            #expect(CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google).rows.first?.url == id, "\(typed)")
        }
    }
}

/// Capture Full Page, Capture in Portrait Mode, Go Back and Go Forward in the bar, with the Mac's names and triggers.
struct PageCommandsBarTests {
    @Test func eachPhrasePicksItsCommand() {
        for (typed, id) in [("capture full", "captureFullPage"), ("portrait", "capturePortrait"), ("go back", "goBack"),
                            ("go forward", "goForward"), ("stay on top", "stayOnTop"), ("always on top", "stayOnTop"),
                            ("float", "stayOnTop"), ("pin window", "stayOnTop"), ("data folder", "revealData"),
                            ("reveal data", "revealData"), ("version", "copyAppInfo"), ("about", "about"),
                            ("about this browser", "about"), ("copy info", "copyAppInfo"),
                            ("copy browser info", "copyAppInfo"), ("reveal browser data", "revealData"),
                            ("use selection", "useSelectionForFind"), ("find selection", "useSelectionForFind"),
                            ("jump to selection", "jumpToSelection"), ("scroll to selection", "jumpToSelection"),
                            ("find", "find"), ("new little window", "newLittleWindow"), ("little window", "newLittleWindow"),
                            ("small window", "newLittleWindow"), ("close little", "closeLittleWindows"),
                            ("close little windows", "closeLittleWindows"), ("privacy snapshot", "privacySnapshot"),
                            ("privacy", "privacySnapshot"), ("privacy report", "privacySnapshot"),
                            ("extra protection", "siteShieldSite"), ("keyboard shortcuts", "essentialShortcuts"),
                            ("shortcuts", "essentialShortcuts"), ("hotkeys", "essentialShortcuts"),
                            ("essential keyboard shortcuts", "essentialShortcuts"), ("show app", "revealApplication"),
                            ("app folder", "revealApplication"), ("show app in file explorer", "revealApplication"),
                            ("manage spaces", "manageSpaces"), ("reorder spaces", "manageSpaces"),
                            ("page first", "thirdPartiesSite"), ("load embeds", "thirdPartiesSite"),
                            ("reveal", "revealTab")] {
            #expect(CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google).rows.first?.url == id, "\(typed)")
        }
    }
}
