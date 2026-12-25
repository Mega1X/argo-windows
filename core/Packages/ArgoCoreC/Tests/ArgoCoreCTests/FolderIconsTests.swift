import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// A folder's icon.
struct FolderIconsTests {
    @Test func anIconIsKeptAndTakenAway() throws {
        typealias Tab = SidebarTabs.Tab
        let d = SidebarTabs.write([Tab(section: .pinned, id: nil, url: "", title: "Work", kind: .folder)], into: .fresh())
        let id = try #require(SidebarTabs.read(d).first?.id)
        #expect(FolderIcons.lines(d).isEmpty)
        let starred = try #require(FolderIcons.setting("star", folder: id, in: d))
        #expect(FolderIcons.lines(starred) == "\(id.uuidString)\tstar\t\u{2B50}")
        // The window's next save keeps it.
        #expect(FolderIcons.lines(SidebarTabs.write(SidebarTabs.read(starred), into: starred)) == FolderIcons.lines(starred))
        #expect(FolderIcons.setting("", folder: id, in: starred).map(FolderIcons.lines) == "")
        #expect(FolderIcons.setting("banana", folder: id, in: d) == nil && FolderIcons.setting("star", folder: UUID(), in: d) == nil)
    }

    @Test func theMenuTicksTheIcon() {
        let plain = SidebarMenu.lines(#"{"kind":"folder"}"#), starred = SidebarMenu.lines(#"{"kind":"folder","icon":"star"}"#)
        #expect(plain.hasPrefix(">\tChange Icon") && !plain.contains("Remove Icon") && plain.contains("folderIcon:skull"))
        #expect(starred.contains("Remove Icon") && starred.contains("Star\tc"))
        #expect(Set(FolderSymbol.allCases.map { FolderIcons.look($0).emoji }).count == FolderSymbol.allCases.count)
    }
}
