import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// Arc's spaces on Windows.
struct ArcImportTests {
    /// Two spaces on two profiles with a list of favorites each, after an older container with one.
    private let arc = #"""
    {"sidebar": {"containers": [{"global": {}}, {"spaces": ["old", {"title": "Old"}], "items": []}, {"spaces": [
      "a", {"title": "Home", "profile": {"default": true}, "containerIDs": ["pinned", "ap", "unpinned", "at"],
            "customInfo": {"iconType": {"emoji_v2": "🏠"}}},
      "b", {"title": "Work", "profile": {"custom": {"_0": {"directoryBasename": "Profile 2"}}}, "containerIDs": ["unpinned", "bt", "pinned", "bp"],
            "customInfo": {"iconType": {"icon": "star"}}}],
     "items": ["fa", {"childrenIds": ["f1"], "data": {"itemContainer": {"containerType": {"topApps": {"_0": {"default": true}}}}}},
      "fb", {"childrenIds": ["f2"], "data": {"itemContainer": {"containerType": {"topApps": {"_0": {"custom": {"_0": {"directoryBasename": "Profile 2"}}}}}}}},
      "f1", {"title": null, "childrenIds": [], "data": {"tab": {"savedURL": "https://mail.example/", "savedTitle": "Mail"}}},
      "f2", {"title": "Desk", "childrenIds": [], "data": {"tab": {"savedURL": "https://desk.example/", "savedTitle": "D"}}},
      "ap", {"childrenIds": ["folder", "gone"], "data": {"itemContainer": {}}}, "at", {"childrenIds": ["new"], "data": {"itemContainer": {}}},
      "folder", {"title": "Reading", "childrenIds": ["p1", "folder"], "data": {"list": {}}},
      "p1", {"title": "My blog", "childrenIds": [], "createdAt": 800000000.0, "data": {"tab": {"savedURL": "https://blog.example/", "savedTitle": "Blog"}}},
      "new", {"childrenIds": [], "data": {"tab": {"savedURL": "about:blank"}}},
      "bp", {"childrenIds": [], "data": {"itemContainer": {}}}, "bt", {"childrenIds": ["split"], "data": {"itemContainer": {}}},
      "split", {"childrenIds": ["s1", "s2"], "data": {"splitView": {}}},
      "s1", {"childrenIds": [], "data": {"tab": {"savedURL": "https://one.example/", "savedTitle": "One"}}},
      "s2", {"childrenIds": [], "data": {"tab": {"savedURL": "https://two.example/", "savedTitle": "Two"}}}]}]}}
    """#

    @Test func eachSpaceHasItsOwnFavoritesAndTabs() throws {
        let fresh = SidebarDocument.fresh()
        let added = try #require(ArcImport.adding(arc, to: fresh))
        let spaces = added.document.spaces.suffix(2)
        #expect(added.document.spaces.count == fresh.spaces.count + 2 && spaces.map(\.title) == ["Home", "Work"])
        #expect(spaces.first?.emoji == "🏠" && spaces.last?.symbol == "star.fill" && spaces.last?.emoji == "")
        func urls(_ space: Space?) -> [String] {
            space.map { SidebarTabs.read(added.document, space: $0.id).filter { !$0.url.isEmpty }.map(\.url) } ?? []
        }
        #expect(Set(urls(spaces.first)) == ["https://mail.example/", "https://blog.example/"])
        #expect(Set(urls(spaces.last)) == ["https://desk.example/", "https://one.example/", "https://two.example/"])
        #expect(added.count == 3 && added.tabs == 2)
        let blog = try #require(added.document.items.first { $0.tab?.url == "https://blog.example/" })
        #expect(blog.title == "My blog" && blog.createdAt == Date(timeIntervalSinceReferenceDate: 800_000_000))
        #expect(added.document.items.first { $0.id == blog.parentID }?.title == "Reading")
        #expect(added.document.items.first { $0.tab?.url == "https://mail.example/" }?.title == nil)
        // Again: the names get numbers.
        #expect(ArcImport.adding(arc, to: added.document)?.document.spaces.suffix(2).map(\.title) == ["Home 2", "Work 2"])
    }

    @Test func aFileWithoutTabsAddsNothing() {
        #expect(ArcImport.adding("", to: .fresh()) == nil && ArcImport.adding(#"{"sidebar": {"containers": [{"spaces": []}]}}"#, to: .fresh()) == nil)
        #expect(Welcome.imported(bookmarks: 2, tabs: 1, from: "Arc") == "Brought over 2 pinned tabs and 1 open tab from Arc.")
    }
}
