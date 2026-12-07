import ArgoCore
import Foundation

/// Which folders are open, kept as the Mac keeps them: windows.json's `expandedFolders` (WindowPrefs), a folder open
/// only while listed. Windows writes that one key and leaves the rest of the file as it was.
public enum FolderState {
    /// The open folders `windows.json` lists; none for a missing or unreadable file.
    public static func expanded(_ json: String?) -> Set<UUID> {
        guard let json, let data = json.data(using: .utf8),
              let prefs = try? Store.decoder.decode(WindowPrefs.self, from: data) else { return [] }
        return prefs.expandedFolders
    }

    /// `json` (nil: none yet) with `expandedFolders` set to `open`, every other key kept.
    public static func setting(_ open: Set<UUID>, in json: String?) -> String {
        var object: [String: Any] = [:]
        if let json, let data = json.data(using: .utf8),
           let read = try? JSONSerialization.jsonObject(with: data) as? [String: Any] {
            object = read
        }
        object["expandedFolders"] = open.map(\.uuidString).sorted()
        guard let data = try? JSONSerialization.data(withJSONObject: object, options: [.prettyPrinted, .sortedKeys]) else {
            return json ?? "{}"
        }
        return String(decoding: data, as: UTF8.self)
    }
}

/// Whether the sidebar shows, kept as the Mac keeps it for new windows: windows.json's `sidebarVisibleInNewWindows`
/// (WindowPrefs; ⌘S hides it, and the next window opens without it). Shown for a missing or unreadable file.
public enum SidebarShown {
    public static func read(_ json: String?) -> Bool {
        guard let json, let data = json.data(using: .utf8),
              let prefs = try? Store.decoder.decode(WindowPrefs.self, from: data) else { return true }
        return prefs.sidebarVisibleInNewWindows
    }

    /// `json` (nil: none yet) with `sidebarVisibleInNewWindows` set, every other key kept.
    public static func setting(_ shown: Bool, in json: String?) -> String {
        var object: [String: Any] = [:]
        if let json, let data = json.data(using: .utf8),
           let read = try? JSONSerialization.jsonObject(with: data) as? [String: Any] {
            object = read
        }
        object["sidebarVisibleInNewWindows"] = shown
        guard let data = try? JSONSerialization.data(withJSONObject: object, options: [.prettyPrinted, .sortedKeys]) else {
            return json ?? "{}"
        }
        return String(decoding: data, as: UTF8.self)
    }
}

@_cdecl("argo_core_windows_sidebar_shown")
public func argo_core_windows_sidebar_shown(_ json: UnsafePointer<CChar>?) -> Int32 {
    SidebarShown.read(json.map { String(cString: $0) }) ? 1 : 0
}

@_cdecl("argo_core_windows_set_sidebar_shown")
public func argo_core_windows_set_sidebar_shown(_ json: UnsafePointer<CChar>?, _ shown: Int32) -> UnsafeMutablePointer<CChar> {
    returned(SidebarShown.setting(shown != 0, in: json.map { String(cString: $0) }))
}

@_cdecl("argo_core_windows_expanded_folders")
public func argo_core_windows_expanded_folders(_ json: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(FolderState.expanded(json.map { String(cString: $0) }).map(\.uuidString).sorted().joined(separator: "\n"))
}

@_cdecl("argo_core_windows_set_expanded_folders")
public func argo_core_windows_set_expanded_folders(_ json: UnsafePointer<CChar>?, _ ids: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let open = Set(string(ids).split(whereSeparator: { $0 == "\n" }).compactMap { UUID(uuidString: String($0)) })
    return returned(FolderState.setting(open, in: json.map { String(cString: $0) }))
}
