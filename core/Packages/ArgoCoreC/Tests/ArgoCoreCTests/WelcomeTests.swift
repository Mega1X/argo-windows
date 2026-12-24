import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// The first launch: when it shows, what it offers and what it adds.
struct WelcomeTests {
    @Test func onlyAFreshInstallIsWelcomed() {
        var sidebar = SidebarDocument.fresh()
        #expect(Welcome.isDue(settings: nil, sidebar: sidebar))
        // Done, it never comes back.
        let done = SettingsPage.setting("welcomed", to: "1", in: #"{"searchEngine":"bing"}"#)
        #expect(!Welcome.isDue(settings: done, sidebar: sidebar))
        #expect(done?.contains("bing") == true)
        // Someone with tabs has been here.
        let today = sidebar.spaces[0].todayContainerID
        for n in 0..<3 { sidebar.items.append(.tab("https://example.com/\(n)", title: "", parent: today)) }
        #expect(!Welcome.isDue(settings: nil, sidebar: sidebar))
    }

    @Test func thePageHasWhatThisPCHas() throws {
        let state = Welcome.state(settings: #"{"blockCookieBanners":false,"httpsOnly":true}"#, browsers: "Chrome\t2\nEdge\t1\n", offersDefault: true)
        let read = try #require(try JSONSerialization.jsonObject(with: Data(state.utf8)) as? [String: Any])
        let browsers = try #require(read["browsers"] as? [[String: String]])
        #expect(browsers.map { $0["name"] } == ["Chrome", "Edge"])
        #expect(browsers.map { $0["detail"] } == ["2 profiles, a space for each", "Becomes a space"])
        let privacy = try #require(read["privacy"] as? [[String: Any]])
        #expect(privacy.map { $0["on"] as? Bool } == [true, false, true])
        #expect(read["offersDefault"] as? Bool == true && (read["sites"] as? [String])?.count == 12)
        #expect((read["colors"] as? [[String]])?.map(\.count) == [9, 9])
    }

    @Test func itChangesOnlyItsOwnSettings() {
        #expect(Welcome.mayChange("httpsOnly", "0") && Welcome.mayChange("sidebarOnRight", "1"))
        #expect(!Welcome.mayChange("httpsOnly", "2") && !Welcome.mayChange("lookout", "0") && !Welcome.mayChange("agentsOpen", "1"))
    }

    @Test func theImportIsSaid() {
        #expect(Welcome.imported(bookmarks: 12, tabs: 1, from: "Chrome") == "Brought over 12 bookmarks and 1 open tab from Chrome.")
        #expect(Welcome.imported(bookmarks: 0, tabs: 3, from: "Edge") == "Brought over 3 open tabs from Edge.")
        #expect(Welcome.imported(bookmarks: 0, tabs: 0, from: "Edge") == "Edge had nothing to bring over.")
    }

    @Test func pickedSitesBecomeFavoritesOnce() throws {
        let fresh = SidebarDocument.fresh()
        let space = fresh.spaces[0]
        let one = Welcome.addingFavorites("4,0,99,x", space: space.id, to: fresh)
        func urls(_ d: SidebarDocument) -> [String] {
            let list = d.items.first { $0.id == space.favoritesContainerID }?.children ?? []
            return list.compactMap { id in d.items.first { $0.id == id }?.tab?.url }
        }
        #expect(urls(one) == ["https://github.com/", "https://mail.google.com/"])
        // Back and Continue again: only the new one is added.
        #expect(urls(Welcome.addingFavorites("4,6", space: space.id, to: one)) == ["https://github.com/", "https://mail.google.com/", "https://www.youtube.com/"])
        #expect(Welcome.addingFavorites("1", space: UUID(), to: fresh) == fresh)
    }
}
