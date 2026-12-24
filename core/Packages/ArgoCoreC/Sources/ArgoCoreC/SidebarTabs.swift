import ArgoCore
import Foundation

/// The window's tabs in all three of a space's places, as the Mac keeps them in sidebar.json: its favorites, its
/// pinned tabs and its Today tabs, each top to bottom, with the plain folders among them and the tabs inside those.
/// Pin Tab moves a tab to the end of the pinned tabs and makes its page the pinned page (SidebarStore.pinTab); Unpin
/// puts it first in Today (unpinTab); Add to Favorites moves it to the end of the favorites (addToFavorites). A tab
/// or folder keeps its item, and so its creation time, icon and name, when it moves. Today's groups (Arc's tab groups,
/// as Tidy Tabs makes them) are Today's folders, each followed by its tabs. A pinned live folder is a folder too (`live`), whose
/// tabs come from LiveFolders: a tab that leaves it isn't brought back, and no other tab goes in. A Today split (Arc's SidebarSplitViewData) is a `.split` entry followed by its panes,
/// which name it as `folder`; favorites' and pinned splits stay as they are.
public enum SidebarTabs {
    public enum Section: String, Sendable, CaseIterable {
        case favorite, pinned, today
    }

    public enum Kind: String, Sendable {
        case tab, folder, split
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
        /// Change Icon…'s picture (TabData.customIconKey), shown in place of the site's icon; nil for none.
        public var icon: String? = nil
        /// A split's panes stacked top to bottom (SplitOrientation.vertical), not side by side.
        public var vertical: Bool = false
        /// A split's pane with the keys (SplitData.focusTabID), counted among its panes from 0.
        public var focus: Int = 0
        /// A split's panes' shares of its length (SplitData.widthFactors), in pane order, nil for a pane without
        /// one: [1, 0] after the Mac's Expand Current Split. Nil: leave what the file holds.
        public var widths: [Double?]? = nil
        /// A folder that fills itself.
        public var live: Bool = false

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

        /// A Today split: its own name (empty for none, when the sidebar shows "Split View"), how its panes lie, and
        /// which has the keys. Its panes follow it, each naming it as `folder`.
        public static func split(id: UUID?, name: String? = nil, vertical: Bool = false, focus: Int = 0,
                                 widths: [Double?]? = nil) -> Tab {
            var tab = Tab(section: .today, id: id, url: "", title: "", kind: .split, name: named(name))
            tab.vertical = vertical
            tab.focus = focus
            tab.widths = widths
            return tab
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

    /// A folder the window shows among favorites and pinned tabs: not one of Today's groups, and a live folder only
    /// among pinned tabs.
    /// Today's folders stay as they are, with what they hold.
    static func plainFolder(_ item: SidebarItem, _ section: Section) -> Bool {
        item.isFolder && !item.isTabGroup && (!item.isLiveFolder || (section == .pinned && LiveFolders.shown(item)))
    }

    /// A new tab from another computer, without a page yet (SettingsSyncing): the window has nothing to show for it, and
    /// leaves it in the file, where the other computer still has it open.
    static func held(_ item: SidebarItem) -> Bool { item.isEmptyTab }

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
                if held(item) { continue }
                if let tab = item.tab {
                    out.append(Tab(section: section, id: item.id, url: tab.url, title: tab.savedTitle, folder: folder,
                                   lastActive: tab.timeLastActiveAt, name: Tab.named(item.title), muted: tab.muted))
                    out[out.count - 1].icon = tab.customIconKey
                } else if plainFolder(item, section), section != .today {
                    out.append(.folder(section, id: item.id, name: item.displayTitle, in: folder))
                    out[out.count - 1].live = item.isLiveFolder
                    walk(item.children, section, item.id)
                } else if item.isTabGroup, section == .today, folder == nil {
                    out.append(.folder(.today, id: item.id, name: item.displayTitle))
                    walk(item.children.filter { byID[$0].map { $0.isTab && !held($0) } == true }, section, item.id)
                } else if let split = item.split, section == .today, folder == nil {
                    let panes = item.children.filter { byID[$0].map { $0.isTab && !held($0) } == true }
                    out.append(.split(id: item.id, name: item.title, vertical: split.orientation == .vertical,
                                      focus: item.focusedPaneID.flatMap { panes.firstIndex(of: $0) } ?? 0,
                                      widths: panes.map { split.widthFactors[$0] }))
                    walk(panes, section, item.id)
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
        var oldSplits = Set<UUID>()
        var oldGroups = Set<UUID>()
        func walk(_ parent: UUID, _ section: Section) {
            guard let p = index(parent) else { return }
            for child in document.items[p].children {
                guard old[child] == nil, let i = index(child), !held(document.items[i]) else { continue }
                if document.items[i].isTab {
                    old[child] = section
                } else if plainFolder(document.items[i], section), section != .today {
                    old[child] = section
                    oldFolders.insert(child)
                    walk(child, section)
                } else if document.items[i].isTabGroup, section == .today, parent == container(space, .today) {
                    old[child] = section
                    oldGroups.insert(child)
                    // Only its tabs are the window's; anything else in it stays.
                    for tab in document.items[i].children where old[tab] == nil {
                        if let t = index(tab), document.items[t].isTab, !held(document.items[t]) { old[tab] = section }
                    }
                } else if document.items[i].isSplit, section == .today, parent == container(space, .today) {
                    old[child] = section
                    oldSplits.insert(child)
                    walk(child, section)
                }
            }
        }
        for section in Section.allCases { walk(container(space, section), section) }

        // What a live folder holds: its tabs, and which item each came from.
        var liveItems: [UUID: (folder: UUID, url: String)] = [:]
        let liveFolders = Set(document.items.filter(LiveFolders.shown).map(\.id)).intersection(oldFolders)
        for item in document.items {
            if let f = item.parentID, liveFolders.contains(f), let url = item.tab?.liveItemURL { liveItems[item.id] = (f, url) }
        }
        let inside = Dictionary(document.items.filter { $0.parentID.map(liveFolders.contains) == true }.map { ($0.id, $0.parentID) },
                                uniquingKeysWith: { first, _ in first })

        var kept = Set<UUID>()
        var folders: [UUID: Section] = [:]  // the folders and splits written so far, and their places
        var splits: [(id: UUID, focus: Int, widths: [Double?]?)] = []  // the splits written, the pane with the keys, widths
        var order: [UUID: [UUID]] = [:]  // parent → its window-managed children, in order
        for tab in tabs {
            // A folder named before this tab, in the same place, holds it; otherwise its place does.
            let parent: UUID
            if let f = tab.folder, folders[f] == tab.section, !liveFolders.contains(f) || tab.id.map({ inside[$0] == f }) == true {
                parent = f
            } else {
                parent = container(space, tab.section)
            }
            switch tab.kind {
            case .split where tab.section != .today, .split where tab.folder != nil:
                continue
            case .split:
                var item: SidebarItem
                if let id = tab.id, oldSplits.contains(id), !kept.contains(id), let i = index(id) {
                    item = document.items[i]
                    kept.insert(id)
                } else {
                    item = SidebarItem.split(parent: parent)
                    if let id = tab.id, index(id) == nil { item.id = id }
                    if case .split(var data) = item.data {
                        data.timeLastActiveAt = tab.lastActive
                        item.data = .split(data)
                    }
                    document.items.append(item)
                }
                if case .split(var data) = item.data {
                    data.orientation = tab.vertical ? .vertical : .horizontal
                    item.data = .split(data)
                }
                item.title = Tab.named(tab.name)
                item.parentID = parent
                if let i = index(item.id) { document.items[i] = item }
                folders[item.id] = .today
                splits.append((item.id, tab.focus, tab.widths))
                order[parent, default: []].append(item.id)
            case .folder where tab.section == .today:
                // One of Today's groups, at Today's top level.
                guard tab.folder == nil else { continue }
                if let id = tab.id, oldGroups.contains(id), !kept.contains(id), let i = index(id) {
                    document.items[i].title = tab.title
                    kept.insert(id)
                    folders[id] = .today
                    order[parent, default: []].append(id)
                } else {
                    var item = SidebarItem.tabGroup(tab.title, parent: parent)
                    if let id = tab.id, index(id) == nil { item.id = id }
                    document.items.append(item)
                    folders[item.id] = .today
                    order[parent, default: []].append(item.id)
                }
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
                if let id = tab.id, let was = old[id], !oldFolders.contains(id), !oldGroups.contains(id), !kept.contains(id),
                   let i = index(id),
                   case .tab(var data) = document.items[i].data {
                    if data.url != tab.url { data.url = tab.url }
                    if tab.section == .pinned && was != .pinned { data.makeCurrentPageHome() }
                    data.noteTitle(tab.title, pinned: pinned)
                    if let at = tab.lastActive { data.timeLastActiveAt = at }
                    data.muted = tab.muted
                    data.customIconKey = tab.icon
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
                        data.customIconKey = tab.icon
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
        var queue = Array(gone.filter { oldFolders.contains($0) || oldSplits.contains($0) || oldGroups.contains($0) })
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
        // A tab closed or moved out of its live folder doesn't come back with the next refresh (hideLiveItem).
        for (id, item) in liveItems {
            let now = index(id)
            guard now.map({ document.items[$0].parentID != item.folder }) ?? true else { continue }
            if let now, case .tab(var data) = document.items[now].data {
                data.liveItemURL = nil
                data.liveSubtitle = nil
                data.liveGoneAt = nil
                document.items[now].data = .tab(data)
            }
            guard let f = index(item.folder), var live = document.items[f].liveFolder, !live.hiddenItems.contains(item.url) else { continue }
            live.hiddenItems.append(item.url)
            if live.hiddenItems.count > 200 { live.hiddenItems.removeFirst(live.hiddenItems.count - 200) }
            document.items[f].liveFolder = live
        }
        // Each split's pane with the keys and its panes' widths; a split left with one pane or none goes, and its
        // pane takes its place (SidebarStore.collapseSplitIfNeeded).
        for (id, focus, widths) in splits {
            guard let i = index(id), case .split(var data) = document.items[i].data else { continue }
            let panes = document.items[i].children
            if panes.count >= 2 {
                data.focusTabID = panes[min(max(0, focus), panes.count - 1)]
                if let widths {
                    data.widthFactors = [:]
                    for (pane, width) in zip(panes, widths) { if let width { data.widthFactors[pane] = width } }
                } else {
                    data.widthFactors = data.widthFactors.filter { panes.contains($0.key) }
                }
                document.items[i].data = .split(data)
                continue
            }
            let today = container(space, .today)
            guard let t = index(today) else { continue }
            let at = document.items[t].children.firstIndex(of: id) ?? document.items[t].children.count
            document.items[t].children.removeAll { $0 == id }
            for pane in panes.reversed() {
                if let p = index(pane) { document.items[p].parentID = today }
                document.items[t].children.insert(pane, at: min(at, document.items[t].children.count))
            }
            document.items.removeAll { $0.id == id }
        }
        return document
    }

    /// One line per tab, folder or split,
    /// "section<TAB>id<TAB>url<TAB>title<TAB>kind<TAB>folder<TAB>lastActive<TAB>name<TAB>muted<TAB>orientation<TAB>focus"
    /// (lastActive in whole seconds since 1970, empty for never; name a tab's or split's own, empty for none; muted "1"
    /// or empty; a split's orientation "horizontal" or "vertical", its focused pane's place and its panes' widths, comma
    /// separated in pane order with an empty entry for a pane without one; "live" for a live folder): the C interface's form.
    public static func lines(_ tabs: [Tab]) -> String {
        func flat(_ s: String) -> String { String(s.map { $0 == "\t" || $0 == "\n" || $0 == "\r" ? " " : $0 }) }
        return tabs.map { tab in
            let active = tab.lastActive.map { String(Int64($0.timeIntervalSince1970.rounded(.down))) } ?? ""
            let widths = (tab.widths ?? []).map { $0.map { String($0) } ?? "" }.joined(separator: ",")
            let split = tab.kind == .split ? "\t\(tab.vertical ? "vertical" : "horizontal")\t\(tab.focus)\t\(widths)"
                : tab.live ? "\tlive" : tab.kind == .tab && tab.icon != nil ? "\t\(flat(tab.icon ?? ""))" : ""
            return "\(tab.section.rawValue)\t\(tab.id?.uuidString ?? "")\t\(tab.url)\t\(flat(tab.title))\t\(tab.kind.rawValue)\t\(tab.folder?.uuidString ?? "")\t\(active)\t\(flat(tab.name ?? ""))\t\(tab.muted ? "1" : "")\(split)"
        }.joined(separator: "\n")
    }

    /// A split's widths field: "" for none stored, else one entry per pane, empty for a pane without one.
    static func widthList(_ field: String) -> [Double?] {
        field.isEmpty ? [] : field.split(separator: ",", omittingEmptySubsequences: false).map { Double($0).flatMap { $0.isFinite && $0 >= 0 ? $0 : nil } }
    }

    /// The tabs in `lines`' form (kind and folder may be left off); a tab without a URL, or a line without a
    /// known section, is skipped.
    public static func parse(_ text: String) -> [Tab] {
        text.split(whereSeparator: { $0 == "\n" || $0 == "\r\n" }).compactMap { line in
            let parts = line.split(separator: "\t", omittingEmptySubsequences: false).map(String.init)
            guard parts.count >= 3, let section = Section(rawValue: parts[0]) else { return nil }
            let kind = parts.count > 4 ? Kind(rawValue: parts[4]) ?? .tab : .tab
            guard kind != .tab || !parts[2].isEmpty else { return nil }
            if kind == .split {
                return .split(id: UUID(uuidString: parts[1]), name: parts.count > 7 ? parts[7] : nil,
                              vertical: parts.count > 9 && parts[9] == "vertical", focus: parts.count > 10 ? Int(parts[10]) ?? 0 : 0,
                              widths: parts.count > 11 ? widthList(parts[11]) : nil)
            }
            var tab = Tab(section: section, id: UUID(uuidString: parts[1]), url: kind == .folder ? "" : parts[2],
                       title: parts.count > 3 ? parts[3] : "", kind: kind,
                       folder: parts.count > 5 ? UUID(uuidString: parts[5]) : nil,
                       lastActive: parts.count > 6 ? Int64(parts[6]).map { Date(timeIntervalSince1970: TimeInterval($0)) } : nil,
                       name: kind == .tab && parts.count > 7 ? Tab.named(parts[7]) : nil,
                       muted: kind == .tab && parts.count > 8 && parts[8] == "1")
            if kind == .tab, parts.count > 9, !parts[9].isEmpty { tab.icon = parts[9] }
            return tab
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
