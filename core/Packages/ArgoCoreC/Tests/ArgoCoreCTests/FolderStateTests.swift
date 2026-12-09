import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// Open and closed folders in windows.json, as the Mac keeps them.
struct FolderStateTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    let mac = """
    {"sidebarWidth": 280, "expandedFolders": ["D0000000-0000-0000-0000-000000000002"],
     "collapsedPinnedSpaces": ["A0000000-0000-0000-0000-000000000002"], "littleWindowSize": "{480, 640}",
     "windows": [{"id": "F0000000-0000-0000-0000-000000000001", "focusedSpaceID": "A0000000-0000-0000-0000-000000000001"}]}
    """

    @Test func theMacsOpenFoldersAreRead() {
        #expect(FolderState.expanded(mac) == [UUID(uuidString: "D0000000-0000-0000-0000-000000000002")!])
        #expect(FolderState.expanded(nil).isEmpty)
        #expect(FolderState.expanded("not json").isEmpty)
    }

    @Test func writingKeepsTheRestOfTheFile() throws {
        let open: Set<UUID> = [UUID(uuidString: "D0000000-0000-0000-0000-000000000007")!]
        let written = FolderState.setting(open, in: mac)
        #expect(FolderState.expanded(written) == open)
        let prefs = try Store.decoder.decode(WindowPrefs.self, from: Data(written.utf8))
        let before = try Store.decoder.decode(WindowPrefs.self, from: Data(mac.utf8))
        #expect(prefs.sidebarWidth == before.sidebarWidth)
        #expect(prefs.collapsedPinnedSpaces == before.collapsedPinnedSpaces)
        #expect(prefs.windows == before.windows)
        #expect(written.contains("littleWindowSize"))
        // A first write makes a file the Mac reads.
        #expect(FolderState.expanded(FolderState.setting(open, in: nil)) == open)
    }

    @Test func throughTheCFunctions() {
        let id = "D0000000-0000-0000-0000-000000000009"
        let written = take(argo_core_windows_set_expanded_folders(nil, "\(id)\nnot an id"))
        #expect(take(argo_core_windows_expanded_folders(written)) == id)
        #expect(take(argo_core_windows_expanded_folders(take(argo_core_windows_set_expanded_folders(written, "")))) == "")
    }

    /// Hide Sidebar (⌘S, Ctrl+S on Windows), kept as the Mac keeps it for new windows.
    @Test func theSidebarStaysHiddenOrShown() throws {
        #expect(SidebarShown.read(nil))
        #expect(SidebarShown.read("not json"))
        #expect(SidebarShown.read(mac))
        let hidden = SidebarShown.setting(false, in: mac)
        #expect(!SidebarShown.read(hidden))
        #expect(FolderState.expanded(hidden) == FolderState.expanded(mac))
        #expect(hidden.contains("littleWindowSize"))
        let prefs = try Store.decoder.decode(WindowPrefs.self, from: Data(hidden.utf8))
        #expect(!prefs.sidebarVisibleInNewWindows)
        #expect(SidebarShown.read(SidebarShown.setting(true, in: hidden)))
        #expect(argo_core_windows_sidebar_shown(take(argo_core_windows_set_sidebar_shown(nil, 0))) == 0)
        #expect(argo_core_windows_sidebar_shown(nil) == 1)
    }

    @Test func hideSidebarIsACommand() {
        for typed in ["hide side", "show sidebar"] {
            let r = CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google)
            #expect(r.rows.first?.kind == .command && r.rows.first?.url == "toggleSidebar", "\(typed)")
        }
    }

    @Test func collapseAndExpandAllFoldersAreCommands() {
        for (typed, id) in [("collapse all", "collapseAllFolders"), ("collapse folders", "collapseAllFolders"),
                            ("close folders", "collapseAllFolders"), ("expand all", "expandAllFolders"),
                            ("open folders", "expandAllFolders")] {
            let r = CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google)
            #expect(r.rows.first?.kind == .command && r.rows.first?.url == id, "\(typed)")
        }
    }
}
