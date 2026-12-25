import ArgoCore
import Foundation

/// Zen's spaces, as the Mac reads them (Sources/Argo/Services/Import/ZenImporter.swift). Zen is Firefox with a sidebar: since
/// 1.15 zen-sessions.jsonlz4 holds its spaces, tabs and folders; before, Firefox's session store held the tabs and
/// places.sqlite the spaces. Its Essentials become every space's favorites, and a split's tabs come one by one.
enum ZenImport {
    typealias Item = BookmarksImport.Item
    typealias Object = [String: Any]

    /// Folders by their path, each made once and in the order its first tab comes.
    private final class Tree {
        let name: String
        var nodes: [(id: String?, item: Item?, tree: Tree?)] = []
        init(_ name: String) { self.name = name }

        func insert(_ item: Item, path: ArraySlice<(id: String, name: String)>) {
            guard let next = path.first else { return nodes.append((nil, item, nil)) }
            let tree = nodes.first { $0.id == next.id }?.tree ?? Tree(next.name)
            if !nodes.contains(where: { $0.id == next.id }) { nodes.append((next.id, nil, tree)) }
            tree.insert(item, path: path.dropFirst())
        }

        var items: [Item] { nodes.compactMap { $0.item ?? $0.tree.map { Item(name: $0.name, url: nil, children: $0.items) } } }
    }

    /// Older Zen wrote some flags as text.
    private static func flag(_ value: Any?) -> Bool { (value as? Bool) ?? ((value as? String) == "true") }

    static func json(_ data: [UInt8]?) -> Object? {
        data.flatMap(FirefoxImport.mozLz4).flatMap { try? JSONSerialization.jsonObject(with: Data($0)) as? Object }
    }

    /// Zen's own session: nil without spaces in it.
    static func session(_ data: [UInt8]?) -> (spaces: [Object], tabs: [Object], folders: [Object])? {
        guard let root = json(data), let spaces = root["spaces"] as? [Object], !spaces.isEmpty else { return nil }
        return (spaces, root["tabs"] as? [Object] ?? [], root["folders"] as? [Object] ?? [])
    }

    /// An older profile: Firefox's session store, and zen_workspaces' rows (uuid, name, icon, theme colors, opacity, texture).
    static func older(_ store: [UInt8]?, workspaces: String) -> (spaces: [Object], tabs: [Object], folders: [Object]) {
        let windows = json(store)?["windows"] as? [Object] ?? []
        // Every window holds the pinned tabs: one of each.
        var seen = Set<String>()
        let tabs = windows.flatMap { $0["tabs"] as? [Object] ?? [] }.filter { tab in
            guard let id = (tab["zenSyncId"] ?? tab["zenPinnedId"]) as? String else { return true }
            return seen.insert(id).inserted
        }
        var spaces = windows.first?["spaces"] as? [Object] ?? []
        if spaces.isEmpty {
            spaces = FirefoxImport.rows(workspaces).enumerated().compactMap { place, row in
                guard row.count >= 3 else { return nil }
                var space: Object = ["uuid": row[0], "name": row[1], "icon": row[2], "position": Double(place)]
                if row.count >= 6, let colors = try? JSONSerialization.jsonObject(with: Data(row[3].utf8)) {
                    space["theme"] = ["gradientColors": colors, "opacity": Double(row[4]) ?? 0.5, "texture": Double(row[5]) ?? 0] as Object
                }
                return space
            }
        }
        return (spaces, tabs, windows.first?["folders"] as? [Object] ?? [])
    }

    /// A pinned tab comes with the page it was pinned on, unless that can't come: then with the one it shows.
    private static func item(_ tab: Object) -> Item? {
        if flag(tab["zenIsEmpty"]) || flag(tab["zenIsGlance"]) { return nil }
        let entries = tab["entries"] as? [Object] ?? []
        let shown = entries.isEmpty ? nil : entries[min(max((tab["index"] as? Int ?? entries.count) - 1, 0), entries.count - 1)]
        let home = (tab["_zenPinnedInitialState"] as? Object)?["entry"] as? Object
        let pages = [flag(tab["pinned"]) || flag(tab["zenEssential"]) ? home : nil, shown].compactMap { $0 }
        guard let page = pages.first(where: { ($0["url"] as? String).map(ImportedAddress.keeps) ?? false }),
              let url = page["url"] as? String else { return nil }
        let title = (page["title"] as? String).flatMap { $0.isEmpty ? nil : $0 } ?? shown?["title"] as? String ?? ""
        return Item(name: tab["zenStaticLabel"] as? String ?? "", url: url, page: title)
    }

    /// Up to three dots of colour over the window at an opacity, with grain: Argo takes the first two.
    private static func theme(_ theme: Object?) -> SpaceTheme? {
        let colors = (theme?["gradientColors"] as? [Object] ?? []).compactMap { dot -> String? in
            if let c = dot["c"] as? [Double], c.count >= 3 {
                return "#" + c.prefix(3).map { String(format: "%02X", Int(max(0, min(255, $0)).rounded())) }.joined()
            }
            return (dot["c"] as? String).flatMap { HexColor.components($0) == nil ? nil : $0.uppercased() }
        }
        guard let first = colors.first else { return nil }
        return SpaceTheme(colors: Array((colors + [first]).prefix(2)), intensity: max(0.3, min(1, theme?["opacity"] as? Double ?? 0.5)),
                          noise: max(0, min(1, theme?["texture"] as? Double ?? 0)), appearance: "auto", accent: first)
    }

    static func spaces(_ sidebar: (spaces: [Object], tabs: [Object], folders: [Object]), bookmarks: [Item]) -> [ImportedSpace] {
        let listed = sidebar.spaces.sorted { ($0["position"] as? Double ?? 0) < ($1["position"] as? Double ?? 0) }
        var spaces = listed.map { space -> ImportedSpace in
            let icon = space["icon"] as? String ?? "", name = space["name"] as? String ?? ""
            // An emoji, or the path of one of Zen's own pictures.
            return ImportedSpace(title: name.isEmpty ? "Space" : name, icon: .emoji(icon.isEmpty || icon.contains("/") ? ArcSpaceIcon.fallback : icon),
                                 theme: theme(space["theme"] as? Object))
        }
        if spaces.isEmpty { spaces = [ImportedSpace(title: "Zen", icon: .emoji(ArcSpaceIcon.fallback))] }
        let places = Dictionary(listed.enumerated().compactMap { i, space in (space["uuid"] as? String).map { ($0, i) } },
                                uniquingKeysWith: { first, _ in first })
        // A folder names the one it is in; a split in a folder is one too, and goes away.
        let folders = Dictionary(sidebar.folders.compactMap { folder in (folder["id"] as? String).map { ($0, folder) } },
                                 uniquingKeysWith: { _, later in later })
        func path(_ group: String?) -> [(id: String, name: String)] {
            var path: [(id: String, name: String)] = [], seen = Set<String>(), next = group
            while let id = next, let folder = folders[id], seen.insert(id).inserted {
                if !flag(folder["splitViewGroup"]) { path.insert((id, folder["name"] as? String ?? "Folder"), at: 0) }
                next = folder["parentId"] as? String
            }
            return path
        }
        let trees = spaces.map { _ in Tree("") }
        var essentials: [Item] = []
        for tab in sidebar.tabs {
            guard let item = item(tab) else { continue }
            let place = (tab["zenWorkspace"] as? String).flatMap { places[$0] } ?? 0
            let folders = path(tab["groupId"] as? String)
            if flag(tab["zenEssential"]) {
                essentials.append(item)
            } else if flag(tab["pinned"]) || !folders.isEmpty {
                trees[place].insert(item, path: folders[...])
            } else {
                spaces[place].today.append(item)
            }
        }
        for i in spaces.indices {
            spaces[i].favorites = essentials
            spaces[i].pinned = trees[i].items
        }
        if !bookmarks.isEmpty { spaces[0].pinned.append(Item(name: "Bookmarks", url: nil, children: bookmarks)) }
        return spaces.filter { !$0.favorites.isEmpty || !$0.pinned.isEmpty || !$0.today.isEmpty }
    }
}

/// argo_core_import_profile for Zen (ABI 108): its spaces from zen-sessions.jsonlz4 (`session`), or with that NULL from an
/// older profile: `store`, Firefox's session store, and zen_workspaces' rows (uuid, name, icon, theme_colors, theme_opacity,
/// theme_texture). `bookmarks`: as argo_core_import_firefox takes them. Empty text for nothing, or a session without spaces.
@_cdecl("argo_core_import_zen")
public func argo_core_import_zen(_ json: UnsafePointer<CChar>?, _ session: UnsafePointer<UInt8>?, _ sessionLength: Int32,
                                 _ store: UnsafePointer<UInt8>?, _ storeLength: Int32, _ workspaces: UnsafePointer<CChar>?,
                                 _ bookmarks: UnsafePointer<CChar>?, _ count: UnsafeMutablePointer<Int32>?,
                                 _ tabs: UnsafeMutablePointer<Int32>?) -> UnsafeMutablePointer<CChar> {
    func bytes(_ data: UnsafePointer<UInt8>?, _ length: Int32) -> [UInt8]? {
        data.map { Array(UnsafeBufferPointer(start: $0, count: Int(max(0, length)))) }
    }
    let sidebar = session == nil ? ZenImport.older(bytes(store, storeLength), workspaces: string(workspaces))
        : ZenImport.session(bytes(session, sessionLength))
    let added = sidebar.flatMap {
        ImportedSpace.adding(ZenImport.spaces($0, bookmarks: FirefoxImport.bookmarks(string(bookmarks))), to: document(json), now: Date())
    }
    count?.pointee = Int32(added?.count ?? 0)
    tabs?.pointee = Int32(added?.tabs ?? 0)
    return added.map { encoded($0.document) } ?? returned("")
}
