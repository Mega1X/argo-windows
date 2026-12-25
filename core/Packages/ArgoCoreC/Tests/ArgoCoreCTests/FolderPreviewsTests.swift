import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// A folder's preview and Export Spaces.
struct FolderPreviewsTests {
    @Test func theLastUsedTabComesFirst() throws {
        let json = #"{"title":"Work","dark":false,"now":1000000,"tabs":[{"id":1,"title":"A","url":"https://a.example/","used":0},"#
            + #"{"id":2,"title":"B","url":"https://b.example/","used":999990,"icon":"data:x"},{"id":3,"title":"C","url":"","used":990000}]}"#
        let asked = try JSONDecoder().decode(FolderPreviews.Asked.self, from: Data(json.utf8))
        #expect(FolderPreviews.rows(asked).map(\.id) == [2, 3, 1])
        #expect(FolderPreviews.rows(asked).map(\.age) == ["Just now", "2 hours ago", ""])
        let state = try #require(FolderPreviews.state(json))
        #expect(state.contains(#""title":"Work""#) && state.contains("data:x"))
        #expect(FolderPreviews.state(#"{"title":"Work","dark":true,"now":1,"tabs":[]}"#) == nil && FolderPreviews.state("") == nil)
    }

    @Test func agesAreInWords() {
        #expect(FolderPreviews.age(59) == "Just now" && FolderPreviews.age(60) == "1 minute ago")
        #expect(FolderPreviews.age(54_000) == "15 hours ago" && FolderPreviews.age(86_400) == "1 day ago")
        #expect(FolderPreviews.age(700_000) == "1 week ago" && FolderPreviews.age(6_000_000) == "2 months ago")
        #expect(FolderPreviews.age(70_000_000) == "2 years ago" && FolderPreviews.age(-5) == "Just now")
    }

    @Test func theSettingIsTheMacs() {
        #expect(SettingsPage.rows(nil).first { $0.key == "folderPreviews" }?.value == "1")
        let off = SettingsPage.setting("folderPreviews", to: "0", in: nil)
        #expect(SettingsPage.rows(off).first { $0.key == "folderPreviews" }?.value == "0")
    }

    @Test func spacesExportAsBookmarks() throws {
        typealias Tab = SidebarTabs.Tab
        var d = SidebarTabs.write([Tab(section: .favorite, id: nil, url: "https://fav.example/?a=1&b=2", title: "Fav"),
                                   Tab(section: .pinned, id: nil, url: "", title: "R&D <x>", kind: .folder),
                                   Tab(section: .today, id: nil, url: "https://today.example/", title: "Today")], into: .fresh())
        let read = SidebarTabs.read(d)
        let folder = try #require(read[1].id)
        d = SidebarTabs.write([read[0], read[1], Tab(section: .pinned, id: nil, url: "https://in.example/", title: "In", folder: folder), read[2]],
                              into: d)
        // On another page, a pinned tab is exported as the one it was pinned on.
        var away = SidebarTabs.read(d)
        away[2].url = "https://in.example/away"
        d = SidebarTabs.write(away, into: d)
        let html = SidebarExport.bookmarksHTML(d, date: "25 December 2026")
        #expect(html.hasPrefix("<!DOCTYPE NETSCAPE-Bookmark-file-1>") && html.contains("on 25 December 2026."))
        #expect(html.contains(">Favorites</H3>") && html.contains("https://fav.example/?a=1&amp;b=2"))
        #expect(html.contains(">R&amp;D &lt;x&gt;</H3>") && html.contains("HREF=\"https://in.example/\""))
        #expect(!html.contains("today.example") && !html.contains("away"))
        #expect(html.components(separatedBy: "<DL><p>").count == html.components(separatedBy: "</DL><p>").count)
    }

    @Test func theBarExports() {
        #expect(CommandBar.rows(for: "export spaces", tabs: [], shown: nil, history: [], engine: .google).rows.first?.url == "exportSpaces")
        #expect(!IncognitoWindow.allows(command: "exportSpaces"))
        #expect(SidebarMenu.lines(#"{"kind":"previewed","web":true}"#).hasPrefix("copyLink\tCopy Link\t\nsplitWithOpen"))
    }
}
