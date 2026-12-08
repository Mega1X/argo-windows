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
        "newSpace", "editSpace", "deleteSpace", "newProfile", "shareFavorites", "importBookmarks",
        "pinTab", "favoriteTab", "newFolder", "renameFolder", "collapseAllFolders", "expandAllFolders",
        "addSplitView", "closeSplitPane", "separateFromSplit", "flipSplitOrientation", "reopenClosedTab",
    ]

    public static func allows(command id: String) -> Bool {
        !leftOut.contains(id) && !id.hasPrefix("spaceEngine:")
    }

    /// The window's look: the Mac's incognito theme (SpaceTheme.incognito, near-black with a violet cast) in the light
    /// tint every space gets on Windows, so it never passes for a space.
    public static var look: (sidebar: String, shown: String) { Spaces.style(SpaceTheme.incognito) }
}

/// New Incognito Window (ABI 41): 1 when an incognito window runs the command `id`, 0 when it leaves it out.
@_cdecl("argo_core_incognito_allows")
public func argo_core_incognito_allows(_ id: UnsafePointer<CChar>?) -> Int32 {
    IncognitoWindow.allows(command: string(id)) ? 1 : 0
}

/// New Incognito Window (ABI 41): "title\tsidebar\tshown", its name and colours.
@_cdecl("argo_core_incognito_look")
public func argo_core_incognito_look() -> UnsafeMutablePointer<CChar> {
    let look = IncognitoWindow.look
    return returned("\(IncognitoWindow.title)\t\(look.sidebar)\t\(look.shown)")
}
