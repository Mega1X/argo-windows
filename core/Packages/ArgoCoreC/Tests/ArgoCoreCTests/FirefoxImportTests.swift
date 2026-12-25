import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// What comes over from Firefox, and the sites visited most.
struct FirefoxImportTests {
    private func rows(_ rows: [[String]]) -> String { rows.map { $0.joined(separator: "\u{1F}") }.joined(separator: "\u{1E}") }

    @Test func theDefaultProfileComesFirst() {
        let ini = "[Profile1]\r\nPath=Profiles/b\r\nIsRelative=1\r\n[Profile0]\r\nPath=D:\\Fox\r\nIsRelative=0\r\nDefault=1\r\n[Install1]\r\nDefault=Profiles/a\r\n"
        #expect(FirefoxImport.profiles(ini: ini).map(\.path) == ["Profiles/a", "D:\\Fox", "Profiles/b"])
        #expect(FirefoxImport.profiles(ini: ini).map(\.relative) == [true, false, true])
        #expect(FirefoxImport.profiles(ini: "nothing").isEmpty)
    }

    @Test func bookmarksComeInTheirFolders() {
        let text = rows([["1", "2", "0", "", "root________", "0", "", ""], ["2", "2", "1", "menu", "menu________", "0", "", ""],
                         ["3", "2", "1", "toolbar", "toolbar_____", "0", "", ""], ["4", "2", "2", "Loop", "x", "0", "", ""],
                         ["5", "1", "3", "", "a", "1000000", "https://a.example/", "A page"], ["6", "1", "3", "Settings", "b", "0", "about:blank", ""],
                         ["7", "1", "4", "B", "c", "0", "https://b.example/", ""], ["8", "2", "2", "Empty", "d", "0", "", ""]])
        let items = FirefoxImport.bookmarks(text)
        #expect(items.map(\.name) == ["", "Bookmarks Menu"] && items.first?.page == "A page")
        #expect(items.first?.created == Date(timeIntervalSince1970: 1))
        #expect(items.last?.children.map(\.name) == ["Loop"] && items.last?.count == 1)
        // A folder inside itself ends.
        #expect(FirefoxImport.bookmarks(rows([["3", "2", "3", "t", "toolbar_____", "0", "", ""]])).isEmpty)
        #expect(FirefoxImport.bookmarks("").isEmpty)
    }

    @Test func aSessionStoreIsUnpacked() {
        func packed(_ size: UInt8, _ block: [UInt8]) -> [UInt8] { Array("mozLz40\0".utf8) + [size, 0, 0, 0] + block }
        // "abc", then nine more from three back, then "d".
        #expect(FirefoxImport.mozLz4(packed(13, [0x35, 97, 98, 99, 3, 0, 0x10, 100])).map { String(decoding: $0, as: UTF8.self) } == "abcabcabcabcd")
        // Damaged ones: past the start, too long, cut off, the wrong size, not a store.
        #expect(FirefoxImport.mozLz4(packed(13, [0x35, 97, 98, 99, 4, 0, 0x10, 100])) == nil)
        #expect(FirefoxImport.mozLz4(packed(5, [0x35, 97, 98, 99, 3, 0, 0x10, 100])) == nil)
        #expect(FirefoxImport.mozLz4(packed(13, [0x35, 97])) == nil && FirefoxImport.mozLz4(packed(13, [0xF0, 255])) == nil)
        #expect(FirefoxImport.mozLz4(packed(14, [0x35, 97, 98, 99, 3, 0, 0x10, 100])) == nil && FirefoxImport.mozLz4([1, 2, 3]) == nil)
        #expect(FirefoxImport.openTabs([1, 2, 3]).isEmpty)
    }

    @Test func visitsAddUpForEachSite() {
        let sites = FirefoxImport.topSites(rows([["https://www.google.com/search", "x", "99"], ["https://a.example/1", "Alpha - One", "5"],
                                                 ["https://www.a.example/2", "Two", "5"], ["https://www.bbc.co.uk/", "The day's news from everywhere", "7"],
                                                 ["https://www.youtube.com/watch", "A video", "2"], ["file:///c", "", "50"]]))
        #expect(sites.map(\.name) == ["Alpha", "Bbc", "YouTube"])
        #expect(sites.map(\.url) == ["https://a.example/", "https://www.bbc.co.uk/", "https://www.youtube.com/"])
        let offered = Welcome.sites(visited: sites)
        #expect(offered.count == 12 && offered.prefix(4).map(\.visited) == [true, true, true, false])
        #expect(offered.filter { $0.site.name == "YouTube" }.count == 1)
    }
}
