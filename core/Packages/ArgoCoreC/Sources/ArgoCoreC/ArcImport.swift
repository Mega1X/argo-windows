import ArgoCore
import Foundation

/// Arc's spaces from its StorableSidebar.json, as the Mac reads them (ArcImporter in
/// Sources/Argo/Services/Import/Importers.swift): each with its name, icon and colours, its favorites (Arc keeps a list
/// for each profile), its pinned tabs and folders, and its open tabs in Today. A split comes as a folder of its tabs, and
/// a live folder as the tabs it had. A space on a profile of its own gets one here, by its name, and Air Traffic Control's
/// routes and the archive join Argo's. Its other settings and its icons of sites stay behind on Windows.
public enum ArcImport {
    typealias Item = BookmarksImport.Item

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

    /// The names Arc shows for its profiles, by folder, from User Data's Local State.
    static func profileNames(_ localState: String) -> [String: String] {
        let root = try? JSONSerialization.jsonObject(with: Data(localState.utf8)) as? [String: Any]
        let cache = (root?["profile"] as? [String: Any])?["info_cache"] as? [String: Any] ?? [:]
        return cache.compactMapValues { ($0 as? [String: Any])?["name"] as? String }
    }

    static func spaces(_ json: String, localState: String = "") -> [(id: String, space: ImportedSpace)] {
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
        let names = profileNames(localState)
        return pairs(main["spaces"]).map { id, space in
            let icon = ArcSpaceIcon.icon((space["customInfo"] as? [String: Any])?["iconType"] as? [String: Any],
                                         symbolExists: { SpaceIcons.glyph(for: $0) != nil })
            // A space without a theme of its own is Arc's dark purple, close to Ink.
            var found = ImportedSpace(title: space["title"] as? String ?? "Space", icon: icon,
                                      theme: ArcThemeImport.theme(from: space) ?? SpaceTheme.presets[0])
            found.profile = ImportProfileMap.arcProfileFolder(space["profile"]).map { names[$0] ?? $0 }
            let profile = key(space["profile"])
            found.favorites = lists.first { $0.profile != nil && $0.profile == profile }?.favorites ?? lists.flatMap(\.favorites)
            let ids = space["containerIDs"] as? [Any] ?? []
            for i in stride(from: 0, to: ids.count - 1, by: 2) {
                guard let id = ids[i + 1] as? String else { continue }
                if ids[i] as? String == "pinned" { found.pinned = children(items[id]) }
                if ids[i] as? String == "unpinned" { found.today = tabs(children(items[id])) }
            }
            return (id, found)
        }
    }

    /// The document with Arc's spaces after its own, in Arc's order; nil when the file holds no tabs.
    static func adding(_ json: String, localState: String = "", to document: SidebarDocument, now: Date = Date())
        -> (document: SidebarDocument, count: Int, tabs: Int)? {
        ImportedSpace.adding(spaces(json, localState: localState).map(\.space), to: document, now: now)
    }

    /// The settings with Air Traffic Control's default and routes from StorableLinkRouting.json after Argo's own, a route
    /// already here left out; nil when that file holds none. `made`: the spaces Arc's own became, in the order of `sidebar`'s.
    static func routing(_ json: String, sidebar: String, made: [UUID], in settings: AppSettings) -> AppSettings? {
        guard let root = try? JSONSerialization.jsonObject(with: Data(json.utf8)) as? [String: Any] else { return nil }
        let spaces = Dictionary(zip(spaces(sidebar).map(\.id), made), uniquingKeysWith: { first, _ in first })
        /// A space is named by its id somewhere inside a destination.
        func space(_ value: Any?) -> UUID? {
            if let id = value as? String { return spaces[id] }
            if let object = value as? [String: Any] { return object.values.lazy.compactMap(space).first }
            return (value as? [Any])?.lazy.compactMap(space).first
        }
        func destination(_ value: Any?) -> LinkDestination? {
            guard let value = value as? [String: Any] else { return nil }
            if let little = value["littleArc"] { return .littleWindow(space: space(little)) }
            return value["space"].map { space($0).map { .space($0) } ?? .mostRecentSpace }
        }
        var out = settings
        let fallback = destination(root["defaultDestination"])
        if let fallback { out.defaultLinkDestination = fallback }
        let rules = root["rules"] as? [[String: Any]] ?? []
        for rule in rules {
            let component = (rule["sourceComponents"] as? [[String: Any]])?.first?["componentType"] as? [String: Any]
            guard let to = destination(rule["destination"]), let match = component?["urlMatch"] as? [String: Any],
                  let text = match["_1"] as? String, !text.isEmpty, text.count <= LinkRoutes.longest,
                  out.linkRoutes.count < LinkRoutes.most else { continue }
            let style: LinkMatchStyle = (match["_0"] as? [String: Any])?["matches"] != nil ? .equals : .contains
            guard !out.linkRoutes.contains(where: { $0.match == style && $0.text == text }) else { continue }
            out.linkRoutes.append(LinkRoute(match: style, text: text, destination: to))
        }
        return fallback == nil && rules.isEmpty ? nil : out
    }

    /// The tabs in Arc's StorableArchiveItems.json, newest first, 1500 at most as on the Mac. `made`: the spaces Arc's own
    /// became, in the order of `sidebar`'s.
    static func archive(_ json: String, sidebar: String, made: [UUID]) -> [ArchivedItem] {
        guard let root = try? JSONSerialization.jsonObject(with: Data(json.utf8)) as? [String: Any] else { return [] }
        let spaces = Dictionary(zip(spaces(sidebar).map(\.id), made), uniquingKeysWith: { first, _ in first })
        let entries = (root["items"] as? [Any] ?? []).compactMap { entry -> ArchivedItem? in
            guard let entry = entry as? [String: Any], let old = entry["sidebarItem"] as? [String: Any],
                  let tab = (old["data"] as? [String: Any])?["tab"] as? [String: Any], let url = tab["savedURL"] as? String,
                  url.hasPrefix("http"), let archived = entry["archivedAt"] as? Double else { return nil }
            var item = SidebarItem.tab(url, title: tab["savedTitle"] as? String ?? "", parent: nil)
            item.title = old["title"] as? String
            let space = ((entry["source"] as? [String: Any])?["space"] as? [String: Any])?["_0"] as? String
            return ArchivedItem(archivedAt: Date(timeIntervalSinceReferenceDate: archived), reason: entry["reason"] as? String == "auto" ? .auto : .manual,
                                sourceSpaceID: space.flatMap { spaces[$0] }, wasPinned: false, item: item)
        }
        return Array(entries.sorted { $0.archivedAt > $1.archivedAt }.prefix(1500))
    }
}

/// argo_core_import_profile for Arc (ABI 107; `localState`, its User Data's Local State, ABI 110): every space in its
/// StorableSidebar.json's text. `count` gets the favorites and pinned tabs that came over, `tabs` the ones in Today.
@_cdecl("argo_core_import_arc")
public func argo_core_import_arc(_ json: UnsafePointer<CChar>?, _ arc: UnsafePointer<CChar>?, _ localState: UnsafePointer<CChar>?,
                                 _ count: UnsafeMutablePointer<Int32>?,
                                 _ tabs: UnsafeMutablePointer<Int32>?) -> UnsafeMutablePointer<CChar> {
    let added = ArcImport.adding(string(arc), localState: string(localState), to: document(json))
    count?.pointee = Int32(added?.count ?? 0)
    tabs?.pointee = Int32(added?.tabs ?? 0)
    return added.map { encoded($0.document) } ?? returned("")
}

/// Arc's StorableArchiveItems.json into the archive held (ABI 108), by date; how many tabs came over. `spaces`: the ids of the
/// spaces argo_core_import_arc made from `sidebar`, one a line. A tab Arc's archive brought before doesn't come twice.
@_cdecl("argo_core_archive_import_arc")
public func argo_core_archive_import_arc(_ archive: UnsafePointer<CChar>?, _ sidebar: UnsafePointer<CChar>?,
                                         _ spaces: UnsafePointer<CChar>?) -> Int32 {
    let made = string(spaces).split(separator: "\n").compactMap { UUID(uuidString: String($0)) }
    return Int32(Archive.merge(ArcImport.archive(string(archive), sidebar: string(sidebar), made: made)))
}

/// settings.json's text with Arc's StorableLinkRouting.json's routes (ABI 110), "" when nothing changes; `sidebar` and
/// `spaces` as argo_core_archive_import_arc takes them.
@_cdecl("argo_core_settings_import_arc")
public func argo_core_settings_import_arc(_ settings: UnsafePointer<CChar>?, _ routing: UnsafePointer<CChar>?, _ sidebar: UnsafePointer<CChar>?,
                                          _ spaces: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let json = settings.map { String(cString: $0) }
    let made = string(spaces).split(separator: "\n").compactMap { UUID(uuidString: String($0)) }
    let changed = ArcImport.routing(string(routing), sidebar: string(sidebar), made: made, in: settingsLoaded(json).settings)
    return returned(changed.flatMap { SettingsPage.written($0, over: json) } ?? "")
}
