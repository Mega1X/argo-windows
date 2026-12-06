import ArgoCore
import Foundation

/// Archiving the Today tabs left unused, as the Mac's archive clock does (AutoArchive.due): each space by its
/// profile's "Archive tabs after" (AppSettings.autoArchive(profileID:), 12 hours unless changed, or never), counted
/// from when the tab was last shown (timeLastActiveAt) or made. A tab shown in the window stays. Only Today's own
/// tabs go: favorites, pinned tabs and what folders and groups hold never do.
public enum AutoArchivePass {
    public struct Due: Equatable, Sendable {
        public var space: UUID
        public var id: UUID
        public var url: String
        public var title: String
    }

    public static func due(_ document: SidebarDocument, settings: AppSettings, selected: Set<UUID>, now: Date) -> [Due] {
        let byID = Dictionary(document.items.map { ($0.id, $0) }, uniquingKeysWith: { first, _ in first })
        return Spaces.ordered(document).flatMap { space -> [Due] in
            guard let today = byID[space.todayContainerID] else { return [] }
            let tabs = today.children.compactMap { id -> (SidebarItem, TabData)? in
                guard let item = byID[id], let tab = item.tab else { return nil }
                return (item, tab)
            }
            let clock = tabs.map { AutoArchive.Tab(id: $0.0.id, lastActive: $0.1.timeLastActiveAt ?? $0.0.createdAt) }
            let due = Set(AutoArchive.due(clock, selected: selected, choice: settings.autoArchive(profileID: space.profileID), now: now))
            return tabs.filter { due.contains($0.0.id) }.map { Due(space: space.id, id: $0.0.id, url: $0.1.url, title: $0.1.savedTitle) }
        }
    }

    /// "space<TAB>id<TAB>url<TAB>title" lines: the C interface's form.
    public static func lines(_ due: [Due]) -> String {
        due.map { d in
            let title = String(d.title.map { $0 == "\t" || $0 == "\n" || $0 == "\r" ? " " : $0 })
            return "\(d.space.uuidString)\t\(d.id.uuidString)\t\(d.url)\t\(title)"
        }.joined(separator: "\n")
    }
}

@_cdecl("argo_core_auto_archive_due")
public func argo_core_auto_archive_due(_ json: UnsafePointer<CChar>?, _ settings: UnsafePointer<CChar>?,
                                       _ selected: UnsafePointer<CChar>?, _ now: Double) -> UnsafeMutablePointer<CChar> {
    let shown = Set(string(selected).split(whereSeparator: { $0 == "\n" }).compactMap { UUID(uuidString: String($0)) })
    let text = settings.map { String(cString: $0) }
    let at = now > 0 ? Date(timeIntervalSince1970: now) : Date()
    return returned(AutoArchivePass.lines(AutoArchivePass.due(document(json), settings: settingsLoaded(text).settings,
                                                              selected: shown, now: at)))
}

@_cdecl("argo_core_sidebar_remove")
public func argo_core_sidebar_remove(_ json: UnsafePointer<CChar>?, _ ids: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let gone = Set(string(ids).split(whereSeparator: { $0 == "\n" }).compactMap { UUID(uuidString: String($0)) })
    return encoded(document(json).removing(gone))
}

/// The words after a pass, once someone is at the window (AutoArchiveNotice): "Auto archived 3 tabs".
@_cdecl("argo_core_auto_archive_notice")
public func argo_core_auto_archive_notice(_ count: Int32) -> UnsafeMutablePointer<CChar> {
    var notice = AutoArchiveNotice()
    notice.archived(Int(count))
    return returned(notice.take(userPresent: true) ?? "")
}
