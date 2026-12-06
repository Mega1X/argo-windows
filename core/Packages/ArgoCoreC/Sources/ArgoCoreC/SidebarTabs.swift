import ArgoCore
import Foundation

/// The window's tabs in all three of a space's places, as the Mac keeps them in sidebar.json: its favorites, its
/// pinned tabs and its Today tabs, each top to bottom. Pin Tab moves a tab to the end of the pinned tabs and makes
/// its page the pinned page (SidebarStore.pinTab); Unpin puts it first in Today (unpinTab); Add to Favorites moves it
/// to the end of the favorites (addToFavorites). A tab keeps its item, and so its creation time, icon and name, when
/// it moves. Folders and splits among them stay as they are, after the tabs.
public enum SidebarTabs {
    public enum Section: String, Sendable, CaseIterable {
        case favorite, pinned, today
    }

    public struct Tab: Equatable, Sendable {
        public var section: Section
        /// The sidebar item's id, or nil for a tab the file doesn't hold yet.
        public var id: UUID?
        public var url: String
        public var title: String

        public init(section: Section, id: UUID?, url: String, title: String) {
            self.section = section
            self.id = id
            self.url = url
            self.title = title
        }
    }

    static func space(_ document: SidebarDocument, _ space: UUID?) -> Space? {
        if let space, let found = document.spaces.first(where: { $0.id == space }) { return found }
        return Spaces.ordered(document).first
    }

    static func container(_ space: Space, _ section: Section) -> UUID {
        switch section {
        case .favorite: return space.favoritesContainerID
        case .pinned: return space.pinnedContainerID
        case .today: return space.todayContainerID
        }
    }

    /// The tabs of `space` (nil: the first space): favorites, then pinned, then Today.
    public static func read(_ document: SidebarDocument, space id: UUID? = nil) -> [Tab] {
        guard let space = space(document, id) else { return [] }
        let byID = Dictionary(document.items.map { ($0.id, $0) }, uniquingKeysWith: { first, _ in first })
        return Section.allCases.flatMap { section -> [Tab] in
            guard let container = byID[container(space, section)] else { return [] }
            return container.children.compactMap { child in
                guard let item = byID[child], let tab = item.tab else { return nil }
                return Tab(section: section, id: item.id, url: tab.url, title: tab.savedTitle)
            }
        }
    }

    /// The document with `space`'s three places holding `tabs`, each section in the order given. A tab whose id is
    /// one of the space's tabs keeps that item, moved if its section changed; a tab newly pinned takes its page as
    /// the pinned page. Any other tab gets a new item, and the space's tabs not in `tabs` leave the file.
    public static func write(_ tabs: [Tab], into document: SidebarDocument, space id: UUID? = nil) -> SidebarDocument {
        var document = document
        guard let space = space(document, id) else { return document }
        let containers = Section.allCases.map { container(space, $0) }
        guard containers.allSatisfy({ c in document.items.contains { $0.id == c } }) else { return document }
        let index = { (id: UUID) in document.items.firstIndex { $0.id == id } }
        var oldTabs: [UUID: Section] = [:]
        for section in Section.allCases {
            guard let c = index(container(space, section)) else { continue }
            for child in document.items[c].children where document.items.contains(where: { $0.id == child && $0.isTab }) {
                oldTabs[child] = section
            }
        }
        var kept = Set<UUID>()
        var order: [Section: [UUID]] = [:]
        for tab in tabs {
            let parent = container(space, tab.section)
            if let id = tab.id, let was = oldTabs[id], !kept.contains(id), let i = index(id), case .tab(var data) = document.items[i].data {
                if data.url != tab.url { data.url = tab.url }
                if tab.section == .pinned && was != .pinned { data.makeCurrentPageHome() }
                data.noteTitle(tab.title, pinned: tab.section != .today)
                document.items[i].data = .tab(data)
                document.items[i].parentID = parent
                kept.insert(id)
                order[tab.section, default: []].append(id)
            } else {
                var item = SidebarItem.tab(tab.url, title: tab.title, parent: parent)
                if tab.section != .today, case .tab(var data) = item.data {
                    data.makeCurrentPageHome()
                    item.data = .tab(data)
                }
                document.items.append(item)
                order[tab.section, default: []].append(item.id)
            }
        }
        let gone = Set(oldTabs.keys).subtracting(kept)
        document.items.removeAll { gone.contains($0.id) }
        for section in Section.allCases {
            guard let c = index(container(space, section)) else { continue }
            let others = document.items[c].children.filter { oldTabs[$0] == nil }
            document.items[c].children = (order[section] ?? []) + others
        }
        return document
    }

    /// One line per tab, "section<TAB>id<TAB>url<TAB>title": the C interface's form.
    public static func lines(_ tabs: [Tab]) -> String {
        tabs.map { tab in
            let title = String(tab.title.map { $0 == "\t" || $0 == "\n" || $0 == "\r" ? " " : $0 })
            return "\(tab.section.rawValue)\t\(tab.id?.uuidString ?? "")\t\(tab.url)\t\(title)"
        }.joined(separator: "\n")
    }

    /// The tabs in `lines`' form; a line without a URL or a known section is skipped.
    public static func parse(_ text: String) -> [Tab] {
        text.split(whereSeparator: { $0 == "\n" || $0 == "\r\n" }).compactMap { line in
            let parts = line.split(separator: "\t", maxSplits: 3, omittingEmptySubsequences: false).map(String.init)
            guard parts.count >= 3, let section = Section(rawValue: parts[0]), !parts[2].isEmpty else { return nil }
            return Tab(section: section, id: UUID(uuidString: parts[1]), url: parts[2], title: parts.count > 3 ? parts[3] : "")
        }
    }
}

@_cdecl("argo_core_sidebar_tabs")
public func argo_core_sidebar_tabs(_ json: UnsafePointer<CChar>?, _ space: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(SidebarTabs.lines(SidebarTabs.read(document(json), space: UUID(uuidString: string(space)))))
}

@_cdecl("argo_core_sidebar_set_tabs")
public func argo_core_sidebar_set_tabs(_ json: UnsafePointer<CChar>?, _ space: UnsafePointer<CChar>?,
                                       _ tabs: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    encoded(SidebarTabs.write(SidebarTabs.parse(string(tabs)), into: document(json), space: UUID(uuidString: string(space))))
}
