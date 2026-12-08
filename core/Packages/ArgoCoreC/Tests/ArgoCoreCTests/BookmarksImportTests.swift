import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// Import Bookmarks…, as the Mac's import brings a Chromium browser's bookmarks.
struct BookmarksImportTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    /// A Chromium Bookmarks file: the bar with a page, a folder and a page only Chrome opens, and other bookmarks.
    let file = #"""
    {"checksum": "x", "roots": {
      "bookmark_bar": {"type": "folder", "name": "Bookmarks bar", "children": [
        {"type": "url", "name": "Example", "url": "https://example.com/", "date_added": "13380000000000000"},
        {"type": "url", "name": "New tab", "url": "chrome://newtab/"},
        {"type": "folder", "name": "Recipes", "children": [
          {"type": "url", "name": "Soup", "url": "https://soup.example/"},
          {"type": "url", "name": "Soup again", "url": "https://soup.example/"}]},
        {"type": "folder", "name": "Empty", "children": [{"type": "url", "name": "Blob", "url": "blob:https://a.example/1"}]}]},
      "other": {"type": "folder", "name": "Other bookmarks", "children": [
        {"type": "url", "name": "Later", "url": "https://later.example/"}]},
      "synced": {"type": "folder", "name": "Mobile bookmarks", "children": []}
    }, "version": 1}
    """#

    @Test func theBarAndTheOtherBookmarksAreRead() {
        let read = BookmarksImport.bookmarks(file)
        #expect(read.bar.map(\.name) == ["Example", "Recipes"])
        #expect(read.bar[1].children.count == 2)
        #expect(read.other.map(\.url) == ["https://later.example/"])
        // Chromium counts microseconds from 1601.
        let created = read.bar[0].created.map { Int($0.timeIntervalSince1970) }
        #expect(created == 13_380_000_000 - 11_644_473_600)
        #expect(BookmarksImport.bookmarks("not json").bar.isEmpty)
    }

    @Test func aProfileBecomesASpaceOfPinnedTabs() throws {
        let fresh = SidebarDocument.fresh()
        let added = try #require(BookmarksImport.adding(title: "Chrome", files: [file, nil], to: fresh))
        #expect(added.count == 3)
        let d = added.document
        let space = try #require(d.spaces.first { $0.id == added.space })
        #expect(space.title == "Chrome" && space.emoji == "🌐")
        #expect(Spaces.ordered(d).last?.id == added.space)
        let read = SidebarTabs.read(d, space: added.space)
        #expect(read.map(\.kind) == [.tab, .folder, .tab, .folder, .tab])
        #expect(read.allSatisfy { $0.section == .pinned })
        #expect(read.map(\.title) == ["Example", "Recipes", "Soup", "Other Bookmarks", "Later"])
        #expect(read[0].name == "Example" && read[0].url == "https://example.com/")
        #expect(read[2].folder == read[1].id && read[4].folder == read[3].id)
        // A pinned tab's page is its pinned page.
        let tab = try #require(d.items.first { $0.id == read[0].id }?.tab)
        #expect(tab.savedURL == "https://example.com/")
        // The space that was there keeps what it had.
        let before = SidebarTabs.read(d, space: fresh.spaces.first?.id)
        #expect(before.isEmpty)
    }

    @Test func aTakenNameGetsANumber() throws {
        let once = try #require(BookmarksImport.adding(title: "Chrome", files: [file], to: SidebarDocument.fresh()))
        let twice = try #require(BookmarksImport.adding(title: "Chrome", files: [file], to: once.document))
        #expect(twice.document.spaces.first { $0.id == twice.space }?.title == "Chrome 2")
    }

    @Test func nothingToBringMakesNoSpace() {
        #expect(BookmarksImport.adding(title: "Edge", files: [nil, "{}"], to: SidebarDocument.fresh()) == nil)
    }

    @Test func accountBookmarksJoinTheProfiles() throws {
        let account = #"{"roots": {"bookmark_bar": {"type": "folder", "children": [{"type": "url", "name": "Mail", "url": "https://mail.example/"}]}}}"#
        let added = try #require(BookmarksImport.adding(title: "Chrome", files: [file, account], to: SidebarDocument.fresh()))
        #expect(added.count == 4)
        let titles = SidebarTabs.read(added.document, space: added.space).map(\.title)
        #expect(titles.contains("Mail"))
    }

    @Test func browsersAndProfilesAsTheMacListsThem() {
        let sources = BookmarksImport.sources(localAppData: #"C:\Users\h\AppData\Local"#, appData: #"C:\Users\h\AppData\Roaming"#)
        #expect(sources.map(\.name) == ["Chrome", "Brave", "Edge", "Opera", "Opera GX", "Vivaldi", "Chromium"])
        #expect(sources[0].folder == #"C:\Users\h\AppData\Local\Google\Chrome\User Data"#)
        #expect(sources[3].folder == #"C:\Users\h\AppData\Roaming\Opera Software\Opera Stable"#)
        #expect(BookmarksImport.ordered(["Profile 10", "System Profile", "Profile 2", "Default", "Crashpad"])
            == ["Default", "Profile 2", "Profile 10"])
        let localState = #"{"profile": {"info_cache": {"Default": {"name": "Hassan"}, "Profile 2": {"name": "Work"}}}}"#
        let lines = take(argo_core_import_profiles("Chrome", "Profile 2\nDefault\n", localState))
        #expect(lines == "Default\tChrome · Hassan\nProfile 2\tChrome · Work")
        #expect(take(argo_core_import_profiles("Edge", "Default", nil)) == "Default\tEdge")
    }

    @Test func throughTheCFunction() throws {
        var count: Int32 = -1
        let json = take(argo_core_import_bookmarks(nil, "Chrome", file, nil, &count))
        #expect(count == 3)
        let d = try Store.decoder.decode(SidebarDocument.self, from: Data(json.utf8))
        #expect(d.spaces.contains { $0.title == "Chrome" })
        #expect(take(argo_core_import_bookmarks(nil, "Chrome", "{}", nil, &count)) == "" && count == 0)
    }

    @Test func theBarFindsIt() {
        for typed in ["import", "import bookmarks", "bookmarks"] {
            let r = CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google)
            #expect(r.rows.first?.kind == .command && r.rows.first?.url == "importBookmarks", "\(typed)")
        }
    }
}
