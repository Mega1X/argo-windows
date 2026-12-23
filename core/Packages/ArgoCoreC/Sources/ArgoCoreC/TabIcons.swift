import ArgoCore
import Foundation

/// Change Icon… on Windows (ArgoCore's TabCustomIcon): a tab's own emoji, symbol or picture. The shell draws the pick
/// into a picture and keeps it in the data folder's Favicons under a key of its own, `TabData.customIconKey`, as the
/// Mac's FaviconCache does, so either reads the other's.
public enum TabIcons {
    /// A fresh key for a pick. Windows draws its symbols as emoji, in colour, so they are emoji to the Mac too:
    /// a symbol's key would have it turn light on a dark space.
    public static func key(picture: Bool) -> String {
        (picture ? TabCustomIcon.imagePrefix : TabCustomIcon.emojiPrefix) + UUID().uuidString.lowercased()
    }

    /// The first character typed in the editor's Icon field; nil for nothing.
    public static func emoji(_ typed: String) -> String? {
        typed.trimmingCharacters(in: .whitespacesAndNewlines).first.map(String.init)
    }

    /// The file a custom icon is kept under; nil for a key that isn't one, so a changed sidebar.json names no other
    /// file and a site's icon is never taken for a tab's own.
    public static func file(for key: String) -> String? {
        for prefix in [TabCustomIcon.emojiPrefix, TabCustomIcon.symbolPrefix, TabCustomIcon.imagePrefix]
        where key.hasPrefix(prefix) && UUID(uuidString: String(key.dropFirst(prefix.count))) != nil {
            return key + ".png"
        }
        return nil
    }
}

/// What the editor saves: "key\temoji" for what's typed (or the symbol pressed), "key\t" for a picture, empty for
/// neither, when the site's icon comes back.
@_cdecl("argo_core_tab_icon_pick")
public func argo_core_tab_icon_pick(_ typed: UnsafePointer<CChar>?, _ picture: Int32) -> UnsafeMutablePointer<CChar> {
    if let emoji = TabIcons.emoji(string(typed)) { return returned("\(TabIcons.key(picture: false))\t\(emoji)") }
    return returned(picture != 0 ? "\(TabIcons.key(picture: true))\t" : "")
}

@_cdecl("argo_core_tab_icon_file")
public func argo_core_tab_icon_file(_ key: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(TabIcons.file(for: string(key)) ?? "")
}
