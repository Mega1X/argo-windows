import ArgoCore
import Foundation

/// Arc's spaces from its StorableSidebar.json, as the Mac reads them (ArcImporter in
/// Sources/Argo/Services/Import/Importers.swift): each with its name, icon and colours, its favorites (Arc keeps a list
/// for each profile), its pinned tabs and folders, and its open tabs in Today. A split comes as a folder of its tabs, and
/// a live folder as the tabs it had. The spaces share Argo's profile: Arc's profiles, archive, routes and settings, and
/// its icons of sites, stay behind on Windows.
public enum ArcImport {
    typealias Item = BookmarksImport.Item

    struct Found {
        var title: String
        var icon: SpaceIcon
        var theme: SpaceTheme
        var favorites: [Item] = [], pinned: [Item] = [], today: [Item] = []
    }

    /// Arc keeps an ordered dictionary as `[id, object, id, object…]`.
    private static func pairs(_ list: Any?) -> [(String, [String: Any])] {
        guard let list = list as? [Any] else { return [] }
        var out: [(String, [String: Any])] = []
        var i = 0
        while i + 1 < list.count {
            if let id = list[i] as? String, let object = list[i + 1] as? [String: Any] {
                out.append((id, object))
                i += 2
            } else {
                i += 1
            }
        }
        return out
    }

    /// Two profiles are one when Arc wrote them alike.
    private static func key(_ profile: Any?) -> String? {
        guard let profile = profile as? [String: Any],
              let data = try? JSONSerialization.data(withJSONObject: profile, options: [.sortedKeys]) else { return nil }
        return String(decoding: data, as: UTF8.self)
    }

    static func spaces(_ json: String) -> [Found] {
        guard let root = try? JSONSerialization.jsonObject(with: Data(json.utf8)) as? [String: Any],
              let containers = (root["sidebar"] as? [String: Any])?["containers"] as? [[String: Any]] else { return [] }
        // An older container can sit before the real one: the one with the most items, the first of equals.
        let holding = containers.filter { $0["spaces"] != nil }
        guard let most = holding.map({ pairs($0["items"]).count }).max(),
              let main = holding.first(where: { pairs($0["items"]).count == most }) else { return [] }
        let listed = pairs(main["items"])
        let items = Dictionary(listed, uniquingKeysWith: { _, later in later })

        /// `within`: the folders it is in, which a damaged file could list inside themselves.
        func convert(_ id: String, _ within: Set<String>) -> Item? {
            guard !within.contains(id), let item = items[id], let data = item["data"] as? [String: Any] else { return nil }
            let title = item["title"] as? String ?? ""
            let created = (item["createdAt"] as? Double).map { Date(timeIntervalSinceReferenceDate: $0) }
            if let tab = data["tab"] as? [String: Any] {
                guard let url = tab["savedURL"] as? String, ImportedAddress.keeps(url) else { return nil }
                return Item(name: title, url: url, created: created, page: tab["savedTitle"] as? String ?? "")
            }
            let kids = children(item, within.union([id]))
            if data["list"] != nil { return Item(name: title.isEmpty ? "Folder" : title, url: nil, children: kids, created: created) }
            guard data["splitView"] != nil || data["tabGroup"] != nil, !kids.isEmpty else { return nil }
            return kids.count == 1 ? kids[0] : Item(name: title.isEmpty ? "Split" : title, url: nil, children: kids, created: created)
        }
        func children(_ item: [String: Any]?, _ within: Set<String> = []) -> [Item] {
            (item?["childrenIds"] as? [String] ?? []).compactMap { convert($0, within) }
        }
        /// The tabs in a list without folders: favorites and Today have none on Windows.
        func tabs(_ items: [Item]) -> [Item] { items.flatMap { $0.url == nil ? tabs($0.children) : [$0] } }

        var lists: [(profile: String?, favorites: [Item])] = []
        for (id, item) in listed {
            guard let container = (item["data"] as? [String: Any])?["itemContainer"] as? [String: Any],
                  let top = (container["containerType"] as? [String: Any])?["topApps"] as? [String: Any] else { continue }
            lists.append((key(top["_0"]), tabs(children(items[id]))))
        }
        return pairs(main["spaces"]).map { _, space in
            let icon = ArcSpaceIcon.icon((space["customInfo"] as? [String: Any])?["iconType"] as? [String: Any],
                                         symbolExists: { SpaceIcons.glyph(for: $0) != nil })
            // A space without a theme of its own is Arc's dark purple, close to Ink.
            var found = Found(title: space["title"] as? String ?? "Space", icon: icon,
                              theme: ArcThemeImport.theme(from: space) ?? SpaceTheme.presets[0])
            let profile = key(space["profile"])
            found.favorites = lists.first { $0.profile != nil && $0.profile == profile }?.favorites ?? lists.flatMap(\.favorites)
            let ids = space["containerIDs"] as? [Any] ?? []
            for i in stride(from: 0, to: ids.count - 1, by: 2) {
                guard let id = ids[i + 1] as? String else { continue }
                if ids[i] as? String == "pinned" { found.pinned = children(items[id]) }
                if ids[i] as? String == "unpinned" { found.today = tabs(children(items[id])) }
            }
            return found
        }
    }

    /// The document with Arc's spaces after its own, in Arc's order; nil when the file holds no tabs. `count`: the
    /// favorites, pinned tabs and those in folders; `tabs`: the ones in Today.
    public static func adding(_ json: String, to document: SidebarDocument, now: Date = Date())
        -> (document: SidebarDocument, count: Int, tabs: Int)? {
        let spaces = spaces(json)
        var out = (document: document, count: 0, tabs: 0)
        for space in spaces {
            guard let added = BookmarksImport.adding(title: Space.limitedTitle(space.title), emoji: "", favorites: space.favorites,
                                                     pinned: space.pinned, open: space.today, empty: true, to: out.document,
                                                     now: now) else { continue }
            out = (added.document, out.count + added.count, out.tabs + added.tabs)
            if let i = out.document.spaces.firstIndex(where: { $0.id == added.space }) {
                out.document.spaces[i].icon = space.icon
                out.document.spaces[i].theme = space.theme
            }
        }
        return out.count + out.tabs > 0 ? out : nil
    }
}

/// argo_core_import_profile for Arc (ABI 107): every space in its StorableSidebar.json's text. `count` gets the favorites
/// and pinned tabs that came over, `tabs` the ones in Today.
@_cdecl("argo_core_import_arc")
public func argo_core_import_arc(_ json: UnsafePointer<CChar>?, _ arc: UnsafePointer<CChar>?, _ count: UnsafeMutablePointer<Int32>?,
                                 _ tabs: UnsafeMutablePointer<Int32>?) -> UnsafeMutablePointer<CChar> {
    let added = ArcImport.adding(string(arc), to: document(json))
    count?.pointee = Int32(added?.count ?? 0)
    tabs?.pointee = Int32(added?.tabs ?? 0)
    return added.map { encoded($0.document) } ?? returned("")
}
