import ArgoCore
import Foundation

/// A folder's preview (the Mac's FolderPreviewController): with the pointer resting on a closed folder, every tab in it, the
/// ones in folders inside too, the most recently used first and each with how long ago that was.
public enum FolderPreviews {
    /// What the shell gives: the folder's name, whether the space is dark, the time, and its tabs in the sidebar's order.
    struct Asked: Decodable {
        struct Tab: Decodable {
            var id: Int
            var title: String
            var url: String
            var used: Double
            var icon: String?
        }
        var title: String
        var dark: Bool
        var now: Double
        var tabs: [Tab]
    }

    struct Row: Encodable, Equatable {
        var id: Int
        var title: String
        var url: String
        var age: String
        var icon: String
    }

    struct State: Encodable {
        var title: String
        var dark: Bool
        var tabs: [Row]
    }

    /// "15 hours ago", "1 week ago", as the Mac words it.
    static func age(_ seconds: Double) -> String {
        if seconds < 60 { return "Just now" }
        let units: [(Double, String)] = [(31_536_000, "year"), (2_592_000, "month"), (604_800, "week"), (86_400, "day"),
                                         (3_600, "hour"), (60, "minute")]
        let (length, unit) = units.first { seconds >= $0.0 } ?? (60, "minute")
        let n = Int(seconds / length)
        return "\(n) \(unit)\(n == 1 ? "" : "s") ago"
    }

    static func rows(_ asked: Asked) -> [Row] {
        asked.tabs.enumerated().sorted { a, b in
            a.element.used == b.element.used ? a.offset < b.offset : a.element.used > b.element.used
        }.map { _, tab in
            // A tab the file has no time for was never shown.
            Row(id: tab.id, title: tab.title, url: tab.url, age: tab.used > 0 ? age(asked.now - tab.used) : "", icon: tab.icon ?? "")
        }
    }

    /// The preview's page state, nil for nothing to show.
    static func state(_ json: String) -> String? {
        guard let asked = try? JSONDecoder().decode(Asked.self, from: Data(json.utf8)), !asked.tabs.isEmpty,
              let data = try? JSONEncoder().encode(State(title: asked.title, dark: asked.dark, tabs: rows(asked))) else { return nil }
        return String(decoding: data, as: UTF8.self)
    }
}

/// The preview's page state for a folder's tabs, "" for none (ABI 104).
@_cdecl("argo_core_folder_preview")
public func argo_core_folder_preview(_ json: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(FolderPreviews.state(string(json)) ?? "")
}
