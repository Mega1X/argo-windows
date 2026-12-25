import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// Zen's spaces on Windows.
struct ZenImportTests {
    /// A .jsonlz4 holding `json` as one run of literals.
    private func packed(_ json: String) -> [UInt8] {
        let text = Array(json.utf8)
        var out = Array("mozLz40\0".utf8) + (0..<4).map { UInt8(text.count >> (8 * $0) & 255) } + [UInt8(min(text.count, 15) << 4)]
        if text.count >= 15 {
            var rest = text.count - 15
            while rest >= 255 { out.append(255); rest -= 255 }
            out.append(UInt8(rest))
        }
        return out + text
    }

    private func names(_ items: [BookmarksImport.Item]) -> [String] {
        items.map { $0.url == nil ? "\($0.name)(\(names($0.children).joined(separator: " ")))" : $0.name.isEmpty ? $0.page : $0.name }
    }

    @Test func spacesFoldersAndEssentials() throws {
        let zen = packed(#"""
        {"spaces": [{"uuid": "w", "name": "Work", "icon": "chrome://zen/bed.svg", "position": 2, "theme": {"gradientColors": [{"c": [255, 0, 10]}], "opacity": 0.6}},
                    {"uuid": "h", "name": "Home", "icon": "🏡", "position": 1}, {"uuid": "e", "name": "Unused", "position": 3}],
         "folders": [{"id": "f", "name": "Reading"}, {"id": "g", "name": "Later", "parentId": "f"}, {"id": "s", "parentId": "g", "splitViewGroup": true},
                     {"id": "x", "name": "X", "parentId": "y"}, {"id": "y", "name": "Y", "parentId": "x"}],
         "tabs": [{"zenWorkspace": "h", "pinned": true, "groupId": "s", "index": 1, "entries": [{"url": "https://moved.example/", "title": "Moved"}],
                   "_zenPinnedInitialState": {"entry": {"url": "https://a.example/", "title": "A"}}},
                  {"zenWorkspace": "h", "pinned": "true", "groupId": "f", "zenStaticLabel": "Mine", "entries": [{"url": "https://b.example/", "title": "B"}]},
                  {"zenWorkspace": "h", "groupId": "x", "entries": [{"url": "https://loop.example/", "title": "Loop"}]},
                  {"zenWorkspace": "w", "index": 1, "entries": [{"url": "https://c.example/", "title": "C"}, {"url": "https://d.example/", "title": "D"}]},
                  {"zenWorkspace": "w", "zenIsEmpty": true, "entries": [{"url": "https://no.example/", "title": "No"}]},
                  {"zenWorkspace": "w", "entries": [{"url": "about:newtab"}]}]}
        """#)
        let spaces = ZenImport.spaces(try #require(ZenImport.session(zen)), bookmarks: [.init(name: "Saved", url: "https://s.example/")])
        #expect(spaces.map(\.title) == ["Home", "Work"] && spaces.map(\.icon.emoji) == ["🏡", ArcSpaceIcon.fallback])
        #expect(names(spaces[0].pinned) == ["Reading(Later(A) Mine)", "Y(X(Loop))", "Bookmarks(Saved)"])
        #expect(names(spaces[1].today) == ["C"] && spaces[1].theme?.colors == ["#FF000A", "#FF000A"] && spaces[0].theme == nil)
        let added = try #require(ImportedSpace.adding(spaces, to: .fresh(), now: Date()))
        #expect(added.count == 4 && added.tabs == 1)
    }

    @Test func anEssentialIsEverySpacesFavorite() throws {
        let zen = packed(#"""
        {"spaces": [{"uuid": "a", "name": "A"}, {"uuid": "b", "name": "B"}],
         "tabs": [{"zenEssential": true, "entries": [{"url": "https://mail.example/", "title": "Mail"}]}]}
        """#)
        let spaces = ZenImport.spaces(try #require(ZenImport.session(zen)), bookmarks: [])
        #expect(spaces.map { names($0.favorites) } == [["Mail"], ["Mail"]])
        #expect(ZenImport.session(packed(#"{"spaces": []}"#)) == nil && ZenImport.session([1]) == nil)
    }

    @Test func anOlderProfileKeepsItsSpacesInADatabase() {
        let store = packed(#"""
        {"windows": [{"tabs": [{"zenSyncId": "1", "zenWorkspace": "b", "pinned": true, "entries": [{"url": "https://p.example/", "title": "P"}]}]},
                     {"tabs": [{"zenSyncId": "1", "zenWorkspace": "b", "pinned": true, "entries": [{"url": "https://p.example/", "title": "P"}]}]}]}
        """#)
        let rows = ["a\u{1F}One\u{1F}", "b\u{1F}Two\u{1F}🌊\u{1F}[{\"c\":\"#112233\"}]\u{1F}0.5\u{1F}0"].joined(separator: "\u{1E}")
        let spaces = ZenImport.spaces(ZenImport.older(store, workspaces: rows), bookmarks: [])
        #expect(spaces.map(\.title) == ["Two"] && names(spaces[0].pinned) == ["P"] && spaces[0].theme?.colors.first == "#112233")
        #expect(ZenImport.spaces(ZenImport.older(nil, workspaces: ""), bookmarks: []).isEmpty)
    }

    @Test func arcsArchiveGoesWithItsSpaces() {
        let sidebar = #"{"sidebar": {"containers": [{"spaces": ["h", {"title": "Home"}, "w", {"title": "Work"}], "items": []}]}}"#
        let archive = #"""
        {"items": [{"sidebarItem": {"title": null, "data": {"tab": {"savedURL": "https://old.example/", "savedTitle": "Old"}}}, "reason": "auto", "archivedAt": 1.0,
                    "source": {"space": {"_0": "w"}}},
                   {"sidebarItem": {"title": "Named", "data": {"tab": {"savedURL": "https://new.example/"}}}, "archivedAt": 2.0},
                   {"sidebarItem": {"data": {"tab": {"savedURL": "about:blank"}}}, "archivedAt": 3.0}, 7]}
        """#
        let home = UUID(), work = UUID()
        let entries = ArcImport.archive(archive, sidebar: sidebar, made: [home, work])
        #expect(entries.map(\.item.displayTitle) == ["Named", "Old"] && entries.map(\.sourceSpaceID) == [nil, work])
        #expect(entries.map(\.reason) == [.manual, .auto])
        #expect(ArcImport.archive("", sidebar: sidebar, made: []).isEmpty)
    }
}
