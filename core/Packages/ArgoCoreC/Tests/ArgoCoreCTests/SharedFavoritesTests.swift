import ArgoCore
import Foundation
import Testing

@testable import ArgoCoreC

/// Settings ▸ Tabs ▸ Share Favorites: one list per profile that its spaces show, as the Mac shapes sidebar.json.
struct SharedFavoritesTests {
    private func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    func favorites(_ d: SidebarDocument, _ space: UUID) -> [String] {
        SidebarTabs.read(d, space: space).filter { $0.section == .favorite }.map { $0.kind == .folder ? "[\($0.title)]" : $0.url }
    }

    func favorite(_ url: String) -> SidebarTabs.Tab { SidebarTabs.Tab(section: .favorite, id: nil, url: url, title: url) }

    /// Two spaces on Default, each with its own favorites (one page in both), and a third on another profile.
    func threeSpaces() throws -> (SidebarDocument, [UUID]) {
        var d = Spaces.adding(to: Spaces.adding(to: SidebarDocument.fresh()).document).document
        let ids = Spaces.ordered(d).map(\.id)
        d = SidebarTabs.write([favorite("https://a.example/"), favorite("https://same.example/")], into: d, space: ids[0])
        d = SidebarTabs.write([favorite("https://same.example/"), favorite("https://b.example/"),
                               .folder(.favorite, id: nil, name: "Reading")], into: d, space: ids[1])
        d = Profiles.setting(ids[2], profile: nil, newName: "Work", in: d)
        d = SidebarTabs.write([favorite("https://work.example/")], into: d, space: ids[2])
        return (d, ids)
    }

    @Test func sharingGivesEachProfileOneList() throws {
        let (d, ids) = try threeSpaces()
        let shared = SharedFavorites.shaped(d, on: true)
        // The first space's favorites, then the second's, a page both had once.
        let list = ["https://a.example/", "https://same.example/", "https://b.example/", "[Reading]"]
        #expect(favorites(shared, ids[0]) == list)
        #expect(favorites(shared, ids[1]) == list)
        #expect(favorites(shared, ids[2]) == ["https://work.example/"])
        let spaces = Spaces.ordered(shared)
        #expect(spaces[0].favoritesContainerID == spaces[1].favoritesContainerID)
        #expect(spaces[2].favoritesContainerID != spaces[0].favoritesContainerID)
        #expect(Set(shared.profileFavorites?.map(\.containerID) ?? []) == Set(spaces.map(\.favoritesContainerID)))
        // The spaces' own containers went; nothing is left hanging.
        let ids2 = Set(shared.items.map(\.id))
        #expect(shared.items.allSatisfy { $0.parentID == nil || ids2.contains($0.parentID!) })
        #expect(shared.items.count == d.items.count - 3 - 1 + 2)  // three own containers and a duplicate out, two lists in
        // Already shared: nothing changes.
        #expect(SharedFavorites.shaped(shared, on: true) == shared)
        // A new space on Default shows the list too.
        let added = SharedFavorites.shaped(Spaces.adding(to: shared).document, on: true)
        #expect(favorites(added, Spaces.ordered(added).last!.id) == list)
    }

    @Test func aSpaceThatChangesProfileShowsThatProfilesList() throws {
        let (d, ids) = try threeSpaces()
        let shared = SharedFavorites.shaped(d, on: true)
        let work = try #require(shared.profiles?.first?.id)
        let moved = SharedFavorites.shaped(Profiles.setting(ids[1], profile: work, newName: nil, in: shared), on: true)
        #expect(favorites(moved, ids[1]) == ["https://work.example/"])
        #expect(favorites(moved, ids[0]).count == 4)  // the list stays with Default
    }

    @Test func unsharingGivesEachSpaceItsOwn() throws {
        let (d, ids) = try threeSpaces()
        let shared = SharedFavorites.shaped(d, on: true)
        let own = SharedFavorites.shaped(shared, on: false)
        let list = ["https://a.example/", "https://same.example/", "https://b.example/", "[Reading]"]
        #expect(favorites(own, ids[0]) == list)
        #expect(favorites(own, ids[1]) == list)  // a copy
        #expect(favorites(own, ids[2]) == ["https://work.example/"])
        let spaces = Spaces.ordered(own)
        #expect(Set(spaces.map(\.favoritesContainerID)).count == 3)
        #expect(own.profileFavorites?.isEmpty ?? true)
        // The first space keeps the favorites themselves; the second has new ones.
        let firstIDs = Set(SidebarTabs.read(own, space: ids[0]).compactMap(\.id))
        let sharedIDs = Set(SidebarTabs.read(shared, space: ids[0]).compactMap(\.id))
        #expect(firstIDs == sharedIDs)
        #expect(Set(SidebarTabs.read(own, space: ids[1]).filter { $0.section == .favorite }.compactMap(\.id)).isDisjoint(with: sharedIDs))
        #expect(SharedFavorites.shaped(own, on: false) == own)
        #expect(SharedFavorites.shaped(d, on: false) == d)  // never shared: as it was
    }

    @Test func theSettingIsReadAndWrittenWithTheRest() {
        #expect(!SharedFavorites.isOn(nil))
        #expect(SharedFavorites.isOn(#"{"sharedFavorites": true}"#))
        let written = take(argo_core_settings_set_shared_favorites(#"{"searchEngine": "kagi", "sharedFavorites": false}"#, 1))
        #expect(argo_core_settings_shared_favorites(written) == 1)
        #expect(written.contains("kagi"))
        #expect(argo_core_settings_shared_favorites(take(argo_core_settings_set_shared_favorites(nil, 0))) == 0)
    }

    @Test func throughTheCFunctions() throws {
        let (d, ids) = try threeSpaces()
        let json = String(decoding: try Store.encoder.encode(d), as: UTF8.self)
        let shared = take(argo_core_sidebar_share_favorites(json, 1))
        let read = try Store.decoder.decode(SidebarDocument.self, from: Data(shared.utf8))
        #expect(favorites(read, ids[1]).first == "https://a.example/")
        #expect(CommandBar.rows(for: "share fav", tabs: [], shown: nil, history: [], engine: .google).rows
            .contains { $0.kind == .command && $0.url == "shareFavorites" })
    }
}
