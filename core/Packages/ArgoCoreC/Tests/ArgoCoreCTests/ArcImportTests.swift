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

    @Test func aSpaceKeepsItsProfileByName() throws {
        let names = #"{"profile": {"info_cache": {"Default": {"name": "Me"}, "Profile 2": {"name": "Office"}}}}"#
        let added = try #require(ArcImport.adding(arc, localState: names, to: .fresh())).document
        let office = try #require(added.profiles?.first)
        #expect(added.profiles?.map(\.name) == ["Office"])
        #expect(added.spaces.suffix(2).map(\.profileID) == [nil, office.id])
        // Again: the same profile, not another of its name.
        #expect(ArcImport.adding(arc, localState: names, to: added)?.document.profiles == [office])
        #expect(ArcImport.adding(arc, to: .fresh())?.document.profiles?.map(\.name) == ["Profile 2"])
    }

    @Test func itsRoutesComeAfterArgos() throws {
        func rule(_ match: String, _ text: String, _ to: String) -> String {
            #"{"sourceComponents": [{"componentType": {"urlMatch": {"_0": {"\#(match)": {}}, "_1": "\#(text)"}}}], "destination": \#(to)}"#
        }
        let json = #"{"defaultDestination": {"space": {"_0": {"space": {"_0": "a"}}}}, "rules": ["# + [
            rule("contains", "meet.google.com", #"{"space": {"_0": {"mostRecent": {}}}}"#),
            rule("contains", "work.example", #"{"littleArc": {"_0": {"space": {"_0": "b"}}}}"#),
            rule("matches", "example.com/up", #"{"space": {"_0": {"space": {"_0": "gone"}}}}"#), rule("contains", "", #"{"space": {}}"#),
            #"{"destination": {"space": {}}}"#].joined(separator: ", ") + "]}"
        let made = [UUID(), UUID()]
        let settings = try #require(ArcImport.routing(json, sidebar: arc, made: made, in: AppSettings()))
        #expect(settings.defaultLinkDestination == .space(made[0]))
        #expect(settings.linkRoutes.map(\.text) == ["meet.google.com", "work.example", "example.com/up"])
        #expect(settings.linkRoutes.dropFirst().map(\.destination) == [.littleWindow(space: made[1]), .mostRecentSpace])
        #expect(settings.linkRoutes.last?.match == .equals)
        #expect(ArcImport.routing(json, sidebar: arc, made: made, in: settings)?.linkRoutes == settings.linkRoutes)
        #expect(ArcImport.routing("{}", sidebar: arc, made: made, in: AppSettings()) == nil)
    }

    @Test func aFileWithoutTabsAddsNothing() {
        #expect(ArcImport.adding("", to: .fresh()) == nil && ArcImport.adding(#"{"sidebar": {"containers": [{"spaces": []}]}}"#, to: .fresh()) == nil)
        #expect(Welcome.imported(bookmarks: 2, tabs: 1, from: "Arc") == "Brought over 2 pinned tabs and 1 open tab from Arc.")
    }
}
