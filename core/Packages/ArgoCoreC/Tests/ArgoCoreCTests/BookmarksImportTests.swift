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
        #expect(sources.map(\.name) == ["Arc", "Chrome", "Brave", "Edge", "Opera", "Opera GX", "Vivaldi", "Chromium", "Firefox", "Zen"])
        #expect(sources.contains(.init(name: "Firefox", folder: #"C:\Users\h\AppData\Roaming\Mozilla\Firefox"#, kind: "firefox")))
        #expect(sources[1].folder == #"C:\Users\h\AppData\Local\Google\Chrome\User Data"#)
        #expect(sources[4].folder == #"C:\Users\h\AppData\Roaming\Opera Software\Opera Stable"#)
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

    /// A Chromium session file: "SNSS", a version, then `uint16 size, uint8 id, payload` commands.
    static func session(version: UInt32 = 3, _ commands: [(UInt8, [UInt8])]) -> [UInt8] {
        var b: [UInt8] = Array("SNSS".utf8) + le(version)
        for (id, payload) in commands { b += le16(UInt16(payload.count + 1)) + [id] + payload }
        return b
    }
    static func le(_ v: UInt32) -> [UInt8] { [UInt8(v & 0xFF), UInt8(v >> 8 & 0xFF), UInt8(v >> 16 & 0xFF), UInt8(v >> 24)] }
    static func le(_ v: Int32) -> [UInt8] { le(UInt32(bitPattern: v)) }
    static func le16(_ v: UInt16) -> [UInt8] { [UInt8(v & 0xFF), UInt8(v >> 8)] }
    static func pad(_ b: [UInt8]) -> [UInt8] { b + [UInt8](repeating: 0, count: (4 - b.count % 4) % 4) }
    static func window(_ tab: Int32, _ window: Int32) -> (UInt8, [UInt8]) { (0, le(window) + le(tab)) }
    static func index(_ tab: Int32, _ index: Int32) -> (UInt8, [UInt8]) { (2, le(tab) + le(index)) }
    static func selected(_ tab: Int32, _ index: Int32) -> (UInt8, [UInt8]) { (7, le(tab) + le(index)) }
    static func closed(tab: Int32) -> (UInt8, [UInt8]) { (16, le(tab)) }
    static func closed(window: Int32) -> (UInt8, [UInt8]) { (17, le(window)) }
    /// UpdateTabNavigation: a pickle of the tab, the navigation's index, its address and its title (UTF-16).
    static func navigation(_ tab: Int32, _ index: Int32, _ url: String, _ title: String) -> (UInt8, [UInt8]) {
        let u = Array(url.utf8)
        let t = Array(title.utf16).flatMap { [UInt8($0 & 0xFF), UInt8($0 >> 8)] }
        let fields = le(tab) + le(index) + le(Int32(u.count)) + pad(u) + le(Int32(title.utf16.count)) + pad(t)
        return (6, le(UInt32(fields.count)) + fields)
    }

    let lastSession = session([
        window(1, 1), index(1, 0), navigation(1, 0, "https://example.com/", "Example"),
        navigation(1, 1, "https://example.org/", "Org"), selected(1, 1),
        window(2, 1), index(2, 1), navigation(2, 0, "chrome://newtab/", "New Tab"),
        window(3, 1), index(3, 2), navigation(3, 0, "https://closed.example/", "Closed"), closed(tab: 3),
        window(4, 2), index(4, 0), navigation(4, 0, "https://b.example/", "B"),
        window(5, 1), index(5, 3), navigation(5, 0, "https://example.org/", "Org again"),
        window(6, 3), index(6, 0), navigation(6, 0, "https://gone.example/", "Gone"), closed(window: 3),
    ])

    @Test func theLastSessionsTabsAreRead() {
        let tabs = BookmarksImport.openTabs(lastSession)
        // Window by window, in tab order; the selected page; no new tab page, closed tab or closed window.
        #expect(tabs.map(\.url) == ["https://example.org/", "https://example.org/", "https://b.example/"])
        #expect(tabs.map(\.name) == ["Org", "Org again", "B"])
        // Not a session, an encrypted one, or one cut short.
        #expect(BookmarksImport.openTabs(Array("not a session".utf8)).isEmpty)
        #expect(BookmarksImport.openTabs(Self.session(version: 2, [Self.navigation(1, 0, "https://a.example/", "A")])).isEmpty)
        #expect(BookmarksImport.openTabs(Array(lastSession.prefix(40))).isEmpty)
    }

    @Test func theOpenTabsComeOverInToday() throws {
        let fresh = SidebarDocument.fresh()
        let now = Date(timeIntervalSince1970: 1_800_000_000)
        let added = try #require(BookmarksImport.adding(title: "Chrome", files: [file, nil], session: lastSession,
                                                        to: fresh, now: now))
        #expect(added.count == 3 && added.tabs == 2)
        let read = SidebarTabs.read(added.document, space: added.space).filter { $0.section == .today }
        #expect(read.map(\.url) == ["https://example.org/", "https://b.example/"])
        #expect(read.map(\.title) == ["Org", "B"])
        let tab = try #require(added.document.items.first { $0.id == read[0].id }?.tab)
        #expect(tab.timeLastActiveAt == now)

        // Open tabs alone make a space too; neither makes none.
        let tabsOnly = try #require(BookmarksImport.adding(title: "Edge", files: [nil, nil], session: lastSession, to: fresh))
        #expect(tabsOnly.count == 0 && tabsOnly.tabs == 2)
        #expect(BookmarksImport.adding(title: "Edge", files: [nil, nil], session: nil, to: fresh) == nil)
    }

    @Test func theCFunctionTakesTheSessionsBytes() throws {
        var count: Int32 = -1
        var tabs: Int32 = -1
        let json = lastSession.withUnsafeBufferPointer { session in
            take(argo_core_import_profile(nil, "Chrome", nil, nil, session.baseAddress, Int32(session.count), &count, &tabs))
        }
        #expect(count == 0 && tabs == 2 && json.contains("b.example"))
        let none = take(argo_core_import_profile(nil, "Chrome", nil, nil, nil, 0, &count, &tabs))
        #expect(none.isEmpty && count == 0 && tabs == 0)
    }
}
