import ArgoCore
import Foundation

/// New Incognito Window, the Mac's ⇧⌘N (Ctrl+Shift+N on Windows): a window whose pages load in a profile kept in memory
/// only, that shows a space of its own and never saves it (WindowSession.isIncognito): no tabs in sidebar.json, no
/// visits in history.json, no closed tabs in archive.json, no downloads in downloads.json, and windows.json never
/// reopens it (WindowPrefs.withoutIncognito). It shows only its own space, so nothing switches spaces there
/// (MainWindowController.isStandalone).
public enum IncognitoWindow {
    /// The window's name, where a space's would be.
    public static let title = "Incognito"

    /// The commands an incognito window leaves out: what edits or switches spaces, keeps a tab in the sidebar (pins,
    /// favorites, folders, splits), brings back a closed tab or imports into a new space. Everything else runs there.
    static let leftOut: Set<String> = [
        "newSpace", "editSpace", "editTheme", "deleteSpace", "newProfile", "changeProfile", "shareFavorites", "importBookmarks",
        "exportSpaces",
        "pinTab", "favoriteTab", "newFolder", "newLiveFolder", "renameFolder", "collapseAllFolders", "expandAllFolders",
        "addSplitView", "closeSplitPane", "separateFromSplit", "flipSplitOrientation", "reopenClosedTab",
    ]

    public static func allows(command id: String) -> Bool {
        !leftOut.contains(id) && !id.hasPrefix("spaceEngine:")
    }

    /// The window's look, dark as the Mac's incognito window is (SpaceTheme.incognito, near-black with a violet cast,
    /// in the dark appearance), so it never passes for a space, which are light on Windows: the sidebar a third of the
    /// way from the theme's first colour to its second, the shown tab's row the second lifted a little toward white,
    /// light text over both, and a hairline a little lighter than the sidebar.
    public struct Look: Equatable, Sendable {
        public var sidebar: String
        public var shown: String
        public var ink: String
        public var secondary: String
        public var divider: String
    }

    public static var look: Look {
        let theme = SpaceTheme.incognito
        func rgb(_ i: Int) -> RGB {
            let c = HexColor.components(theme.colors[i]) ?? (0, 0, 0)
            return RGB(c.r, c.g, c.b)
        }
        let sidebar = rgb(0).mixed(with: rgb(1), 0.3)
        return Look(sidebar: Spaces.hex(sidebar), shown: Spaces.hex(rgb(1).mixed(with: .white, 0.08)),
                    ink: Spaces.hex(RGB.white.mixed(with: rgb(1), 0.06)), secondary: Spaces.hex(RGB.white.mixed(with: sidebar, 0.38)),
                    divider: Spaces.hex(sidebar.mixed(with: .white, 0.12)))
    }
}

/// New Incognito Window (ABI 41): 1 when an incognito window runs the command `id`, 0 when it leaves it out.
@_cdecl("argo_core_incognito_allows")
public func argo_core_incognito_allows(_ id: UnsafePointer<CChar>?) -> Int32 {
    IncognitoWindow.allows(command: string(id)) ? 1 : 0
}

/// New Incognito Window (ABI 42): "title\tsidebar\tshown\tink\tsecondary\tdivider", its name and its dark colours.
@_cdecl("argo_core_incognito_look")
public func argo_core_incognito_look() -> UnsafeMutablePointer<CChar> {
    let look = IncognitoWindow.look
    return returned([IncognitoWindow.title, look.sidebar, look.shown, look.ink, look.secondary, look.divider].joined(separator: "\t"))
}
