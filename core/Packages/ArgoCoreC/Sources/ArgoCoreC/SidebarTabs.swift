import ArgoCore
import Foundation

/// The window's tabs in all three of a space's places, as the Mac keeps them in sidebar.json: its favorites, its
/// pinned tabs and its Today tabs, each top to bottom, with the plain folders among them and the tabs inside those.
/// Pin Tab moves a tab to the end of the pinned tabs and makes its page the pinned page (SidebarStore.pinTab); Unpin
/// puts it first in Today (unpinTab); Add to Favorites moves it to the end of the favorites (addToFavorites). A tab
/// or folder keeps its item, and so its creation time, icon and name, when it moves. Live folders, Today's groups
/// and splits stay as they are, after the rest.
public enum SidebarTabs {
    public enum Section: String, Sendable, CaseIterable {
        case favorite, pinned, today
    }

    public enum Kind: String, Sendable {
        case tab, folder
    }

    /// A tab, or a folder (`url` empty, `title` its name), in the order the sidebar draws them: a folder comes
    /// before what it holds, which names it as `folder`.
    public struct Tab: Equatable, Sendable {
        public var section: Section
        /// The sidebar item's id, or nil for a tab the file doesn't hold yet. A new folder may bring its own.
        public var id: UUID?
        public var url: String
        public var title: String
        public var kind: Kind
        /// The folder it is in, nil at the top of its place.
        public var folder: UUID?
        /// When it was last shown (TabData.timeLastActiveAt), what the archive clock counts from; nil if never.
        public var lastActive: Date?
        /// A tab's own name from Rename Tab… (SidebarItem.title), shown in place of the page's title; nil for none.
        public var name: String?
        /// Mute / Unmute Tab (TabData.muted): its page plays no sound.
        public var muted: Bool

        public init(section: Section, id: UUID?, url: String, title: String, kind: Kind = .tab, folder: UUID? = nil,
                    lastActive: Date? = nil, name: String? = nil, muted: Bool = false) {
            self.section = section
            self.id = id
            self.url = url
            self.title = title
            self.kind = kind
            self.folder = folder
            self.lastActive = lastActive
            self.name = name
            self.muted = muted
        }

        /// Rename Tab…'s name as the Mac keeps it (SidebarStore.rename): trimmed, and none when nothing is left.
        public static func named(_ typed: String?) -> String? {
            let trimmed = typed?.trimmingCharacters(in: .whitespacesAndNewlines)
            return (trimmed?.isEmpty ?? true) ? nil : trimmed
        }

        public static func folder(_ section: Section, id: UUID?, name: String, in parent: UUID? = nil) -> Tab {
            Tab(section: section, id: id, url: "", title: name, kind: .folder, folder: parent)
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

    /// A folder the window shows among favorites and pinned tabs: not a live folder, not one of Today's groups.
    /// Today's folders stay as they are, with what they hold.
    static func plainFolder(_ item: SidebarItem) -> Bool {
        item.isFolder && !item.isLiveFolder && !item.isTabGroup
    }

    /// The tabs and plain folders of `space` (nil: the first space): favorites, then pinned, then Today, each
    /// folder followed by what it holds.
    public static func read(_ document: SidebarDocument, space id: UUID? = nil) -> [Tab] {
        guard let space = space(document, id) else { return [] }
        let byID = Dictionary(document.items.map { ($0.id, $0) }, uniquingKeysWith: { first, _ in first })
        var out: [Tab] = []
        var seen = Set<UUID>()
        func walk(_ children: [UUID], _ section: Section, _ folder: UUID?) {
            for child in children {
                guard let item = byID[child], seen.insert(child).inserted else { continue }
                if let tab = item.tab {
                    out.append(Tab(section: section, id: item.id, url: tab.url, title: tab.savedTitle, folder: folder,
                                   lastActive: tab.timeLastActiveAt, name: Tab.named(item.title), muted: tab.muted))
                } else if plainFolder(item), section != .today {
                    out.append(.folder(section, id: item.id, name: item.displayTitle, in: folder))
                    walk(item.children, section, item.id)
                }
            }
        }
        for section in Section.allCases {
            if let container = byID[container(space, section)] { walk(container.children, section, nil) }
        }
        return out
    }

    /// The document with `space`'s three places holding `tabs`, in the order given. A tab or folder whose id is
    /// one of the space's keeps that item, moved if its place changed; a tab newly pinned takes its page as the
    /// pinned page. Any other tab gets a new item, a new folder the id it brings, and the space's tabs and
    /// folders not in `tabs` leave the file with what they held.
    public static func write(_ tabs: [Tab], into document: SidebarDocument, space id: UUID? = nil) -> SidebarDocument {
        var document = document
        guard let space = space(document, id) else { return document }
        let containers = Section.allCases.map { container(space, $0) }
        guard containers.allSatisfy({ c in document.items.contains { $0.id == c } }) else { return document }
        let index = { (id: UUID) in document.items.firstIndex { $0.id == id } }
        // What the window manages now: each tab and plain folder, and where it was.
        var old: [UUID: Section] = [:]
        var oldFolders = Set<UUID>()
        func walk(_ parent: UUID, _ section: Section) {
            guard let p = index(parent) else { return }
            for child in document.items[p].children {
                guard old[child] == nil, let i = index(child) else { continue }
                if document.items[i].isTab {
                    old[child] = section
                } else if plainFolder(document.items[i]), section != .today {
                    old[child] = section
                    oldFolders.insert(child)
                    walk(child, section)
                }
            }
        }
        for section in Section.allCases { walk(container(space, section), section) }

        var kept = Set<UUID>()
        var folders: [UUID: Section] = [:]  // the folders written so far, and their places
        var order: [UUID: [UUID]] = [:]  // parent → its window-managed children, in order
        for tab in tabs {
            // A folder named before this tab, in the same place, holds it; otherwise its place does.
            let parent: UUID
            if let f = tab.folder, folders[f] == tab.section {
                parent = f
            } else {
                parent = container(space, tab.section)
            }
            switch tab.kind {
            case .folder where tab.section == .today:
                continue
            case .folder:
                if let id = tab.id, oldFolders.contains(id), !kept.contains(id), let i = index(id) {
                    document.items[i].title = tab.title
                    document.items[i].parentID = parent
                    kept.insert(id)
                    folders[id] = tab.section
                    order[parent, default: []].append(id)
                } else {
                    var item = SidebarItem.folder(tab.title, parent: parent)
                    if let id = tab.id, index(id) == nil { item.id = id }
                    document.items.append(item)
                    folders[item.id] = tab.section
                    order[parent, default: []].append(item.id)
                }
            case .tab:
                let pinned = tab.section != .today
                if let id = tab.id, let was = old[id], !oldFolders.contains(id), !kept.contains(id), let i = index(id),
                   case .tab(var data) = document.items[i].data {
                    if data.url != tab.url { data.url = tab.url }
                    if tab.section == .pinned && was != .pinned { data.makeCurrentPageHome() }
                    data.noteTitle(tab.title, pinned: pinned)
                    if let at = tab.lastActive { data.timeLastActiveAt = at }
                    data.muted = tab.muted
                    document.items[i].data = .tab(data)
                    document.items[i].parentID = parent
                    document.items[i].title = Tab.named(tab.name)
                    kept.insert(id)
                    order[parent, default: []].append(id)
                } else {
                    var item = SidebarItem.tab(tab.url, title: tab.title, parent: parent)
                    if case .tab(var data) = item.data {
                        if pinned { data.makeCurrentPageHome() }
                        data.timeLastActiveAt = tab.lastActive
                        data.muted = tab.muted
                        item.data = .tab(data)
                    }
                    item.title = Tab.named(tab.name)
                    document.items.append(item)
                    order[parent, default: []].append(item.id)
                }
            }
        }
        // What left, with everything a folder that left held.
        var gone = Set(old.keys).subtracting(kept)
        var queue = Array(gone.filter { oldFolders.contains($0) })
        while let f = queue.popLast() {
            guard let i = index(f) else { continue }
            for child in document.items[i].children where !kept.contains(child) && gone.insert(child).inserted {
                queue.append(child)
            }
        }
        document.items.removeAll { gone.contains($0.id) }
        let managed = Set(old.keys).union(kept)
        for parent in containers + Array(folders.keys) {
            guard let i = index(parent) else { continue }
            let others = document.items[i].children.filter { !managed.contains($0) && !gone.contains($0) }
            document.items[i].children = (order[parent] ?? []) + others
        }
        return document
    }

    /// One line per tab or folder, "section<TAB>id<TAB>url<TAB>title<TAB>kind<TAB>folder<TAB>lastActive<TAB>name<TAB>muted"
    /// (lastActive in whole seconds since 1970, empty for never; name a tab's own, empty for none; muted "1" or empty):
    /// the C interface's form.
    public static func lines(_ tabs: [Tab]) -> String {
        func flat(_ s: String) -> String { String(s.map { $0 == "\t" || $0 == "\n" || $0 == "\r" ? " " : $0 }) }
        return tabs.map { tab in
            let active = tab.lastActive.map { String(Int64($0.timeIntervalSince1970.rounded(.down))) } ?? ""
            return "\(tab.section.rawValue)\t\(tab.id?.uuidString ?? "")\t\(tab.url)\t\(flat(tab.title))\t\(tab.kind.rawValue)\t\(tab.folder?.uuidString ?? "")\t\(active)\t\(flat(tab.name ?? ""))\t\(tab.muted ? "1" : "")"
        }.joined(separator: "\n")
    }

    /// The tabs in `lines`' form (kind and folder may be left off); a tab without a URL, or a line without a
    /// known section, is skipped.
    public static func parse(_ text: String) -> [Tab] {
        text.split(whereSeparator: { $0 == "\n" || $0 == "\r\n" }).compactMap { line in
            let parts = line.split(separator: "\t", omittingEmptySubsequences: false).map(String.init)
            guard parts.count >= 3, let section = Section(rawValue: parts[0]) else { return nil }
            let kind = parts.count > 4 ? Kind(rawValue: parts[4]) ?? .tab : .tab
            guard kind == .folder || !parts[2].isEmpty else { return nil }
            return Tab(section: section, id: UUID(uuidString: parts[1]), url: kind == .folder ? "" : parts[2],
                       title: parts.count > 3 ? parts[3] : "", kind: kind,
                       folder: parts.count > 5 ? UUID(uuidString: parts[5]) : nil,
                       lastActive: parts.count > 6 ? Int64(parts[6]).map { Date(timeIntervalSince1970: TimeInterval($0)) } : nil,
                       name: kind == .tab && parts.count > 7 ? Tab.named(parts[7]) : nil,
                       muted: kind == .tab && parts.count > 8 && parts[8] == "1")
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
