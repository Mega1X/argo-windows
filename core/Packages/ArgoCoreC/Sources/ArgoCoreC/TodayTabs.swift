import ArgoCore
import Foundation

/// The Windows window's tabs, kept in sidebar.json as the Mac keeps them: the Today tabs of the space the window
/// shows (the first space unless the command bar switched), top to bottom. The window has no pinned tabs, favorites or folders yet, so those are left exactly as they are, and a
/// folder or split among the Today rows stays after the tabs.
public struct TodayTab: Equatable {
    /// The sidebar item's id, or nil for a tab the file doesn't hold yet.
    public var id: UUID?
    public var url: String
    public var title: String

    public init(id: UUID?, url: String, title: String) {
        self.id = id
        self.url = url
        self.title = title
    }
}

public enum TodayTabs {
    /// The Today container of `space`, or of the first space for nil or a space the file doesn't hold.
    static func todayContainer(_ document: SidebarDocument, space: UUID? = nil) -> UUID? {
        if let space, let found = document.spaces.first(where: { $0.id == space }) { return found.todayContainerID }
        return Spaces.ordered(document).first?.todayContainerID
    }

    /// The Today tabs of `space` (nil: the first space), top to bottom.
    public static func read(_ document: SidebarDocument, space: UUID? = nil) -> [TodayTab] {
        guard let today = todayContainer(document, space: space), let container = document.items.first(where: { $0.id == today }) else { return [] }
        let byID = Dictionary(document.items.map { ($0.id, $0) }, uniquingKeysWith: { first, _ in first })
        return container.children.compactMap { id in
            guard let item = byID[id], let tab = item.tab else { return nil }
            return TodayTab(id: item.id, url: tab.url, title: tab.savedTitle)
        }
    }

    /// The document with `space`'s (nil: the first space's) Today tabs replaced by `tabs`, in their order. A tab with the id of one
    /// already there keeps that item (its creation time, icon, mute) with the new address and title; any other gets
    /// a new item. Today tabs not among `tabs` leave the file, as a closed tab does.
    public static func write(_ tabs: [TodayTab], into document: SidebarDocument, space: UUID? = nil) -> SidebarDocument {
        var document = document
        guard let today = todayContainer(document, space: space), let c = document.items.firstIndex(where: { $0.id == today }) else { return document }
        let oldChildren = document.items[c].children
        let oldTabs = Set(oldChildren.filter { id in document.items.contains { $0.id == id && $0.isTab } })
        var kept = Set<UUID>()
        var order: [UUID] = []
        for tab in tabs {
            if let id = tab.id, oldTabs.contains(id), !kept.contains(id), let i = document.items.firstIndex(where: { $0.id == id }),
               case .tab(var data) = document.items[i].data {
                if data.url != tab.url { data.url = tab.url }
                data.noteTitle(tab.title, pinned: false)
                document.items[i].data = .tab(data)
                kept.insert(id)
                order.append(id)
            } else {
                let item = SidebarItem.tab(tab.url, title: tab.title, parent: today)
                document.items.append(item)
                order.append(item.id)
            }
        }
        let gone = oldTabs.subtracting(kept)
        document.items.removeAll { gone.contains($0.id) }
        let others = oldChildren.filter { !oldTabs.contains($0) }
        if let c = document.items.firstIndex(where: { $0.id == today }) { document.items[c].children = order + others }
        return document
    }

    /// One line per tab, "id<TAB>url<TAB>title": the C interface's form. Tabs and line breaks in a title become spaces.
    public static func lines(_ tabs: [TodayTab]) -> String {
        tabs.map { tab in
            let title = tab.title.map { $0 == "\t" || $0 == "\n" || $0 == "\r" ? " " : $0 }
            return "\(tab.id?.uuidString ?? "")\t\(tab.url)\t\(String(title))"
        }.joined(separator: "\n")
    }

    /// The tabs in `lines`' form. A line without a URL is skipped; an id that isn't one counts as none.
    public static func parse(_ text: String) -> [TodayTab] {
        text.split(whereSeparator: { $0 == "\n" || $0 == "\r\n" }).compactMap { line in
            let parts = line.split(separator: "\t", maxSplits: 2, omittingEmptySubsequences: false)
            guard parts.count >= 2, !parts[1].isEmpty else { return nil }
            return TodayTab(id: UUID(uuidString: String(parts[0])), url: String(parts[1]), title: parts.count > 2 ? String(parts[2]) : "")
        }
    }
}

func document(_ json: UnsafePointer<CChar>?) -> SidebarDocument {
    guard let json, let read = try? Store.decoder.decode(SidebarDocument.self, from: Data(String(cString: json).utf8)) else {
        return SidebarDocument.fresh()
    }
    return read
}

func encoded(_ document: SidebarDocument) -> UnsafeMutablePointer<CChar> {
    let data = (try? Store.encoder.encode(document)) ?? Data("{}".utf8)
    return returned(String(decoding: data, as: UTF8.self))
}

@_cdecl("argo_core_sidebar_today_tabs")
public func argo_core_sidebar_today_tabs(_ json: UnsafePointer<CChar>?, _ space: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(TodayTabs.lines(TodayTabs.read(document(json), space: UUID(uuidString: string(space)))))
}

@_cdecl("argo_core_sidebar_set_today_tabs")
public func argo_core_sidebar_set_today_tabs(_ json: UnsafePointer<CChar>?, _ space: UnsafePointer<CChar>?,
                                             _ tabs: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    encoded(TodayTabs.write(TodayTabs.parse(string(tabs)), into: document(json), space: UUID(uuidString: string(space))))
}
