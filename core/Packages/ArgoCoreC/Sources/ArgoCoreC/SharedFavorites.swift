import ArgoCore
import Foundation

/// Settings ▸ Tabs ▸ "Share Favorites across Spaces with the same profile" (settings.json `sharedFavorites`, off by
/// default), as the Mac's SidebarStore shapes sidebar.json for it: on, every space shows its profile's list
/// (`profileFavorites`) and its own favorites join that list (`FavoritesSharing.share`); off, each space showing a list
/// gets one of its own, the first taking the favorites and the others copies (`FavoritesSharing.unshare`). The Mac
/// does this when sidebar.json loads, when the setting changes and when a space is added; Windows asks after each.
public enum SharedFavorites {
    /// settings.json's switch; off for a missing or unreadable file, as on the Mac.
    public static func isOn(_ settings: String?) -> Bool { settingsLoaded(settings).settings.sharedFavorites }

    /// settings.json (nil: none yet) with `sharedFavorites` set, every other key kept.
    public static func setting(_ on: Bool, in json: String?) -> String {
        var object: [String: Any] = [:]
        if let json, let read = try? JSONSerialization.jsonObject(with: Data(json.utf8)) as? [String: Any] { object = read }
        object["sharedFavorites"] = on
        guard let data = try? JSONSerialization.data(withJSONObject: object, options: [.prettyPrinted, .sortedKeys]) else {
            return json ?? "{}"
        }
        return String(decoding: data, as: UTF8.self)
    }

    /// The document shaped for the switch: shared lists when `on`, a list per space when not. Already in that shape,
    /// nothing changes.
    public static func shaped(_ document: SidebarDocument, on: Bool, newID: () -> UUID = UUID.init) -> SidebarDocument {
        var tree = Tree(document)
        on ? tree.share(newID: newID) : tree.unshare(newID: newID)
        return tree.document
    }

    /// sidebar.json's items by id, edited as SidebarStore edits them.
    struct Tree {
        var document: SidebarDocument
        var items: [UUID: SidebarItem]

        init(_ document: SidebarDocument) {
            self.document = document
            items = Dictionary(document.items.map { ($0.id, $0) }, uniquingKeysWith: { first, _ in first })
        }

        func children(of id: UUID) -> [SidebarItem] { (items[id]?.children ?? []).compactMap { items[$0] } }

        func entries(_ container: UUID) -> [FavoritesSharing.Entry] {
            children(of: container).map {
                FavoritesSharing.Entry(id: $0.id, key: FavoritesSharing.key(of: $0, children: children(of: $0.id)))
            }
        }

        func favoritesBySpace() -> [FavoritesSharing.SpaceFavorites] {
            Spaces.ordered(document).map {
                FavoritesSharing.SpaceFavorites(spaceID: $0.id, profileID: $0.profileID, containerID: $0.favoritesContainerID,
                                                items: entries($0.favoritesContainerID))
            }
        }

        mutating func detach(_ id: UUID) {
            guard let p = items[id]?.parentID else { return }
            items[p]?.children.removeAll { $0 == id }
        }

        mutating func reparent(_ id: UUID, to parent: UUID) {
            guard items[id] != nil else { return }
            detach(id)
            items[id]?.parentID = parent
            items[parent]?.children.append(id)
        }

        mutating func drop(_ id: UUID) {
            for c in items[id]?.children ?? [] { drop(c) }
            items[id] = nil
        }

        mutating func copySubtree(_ id: UUID, into parent: UUID, newID: () -> UUID) {
            guard var it = items[id] else { return }
            let kids = it.children
            it.id = newID()
            it.parentID = parent
            it.children = []
            items[it.id] = it
            items[parent]?.children.append(it.id)
            for k in kids { copySubtree(k, into: it.id, newID: newID) }
        }

        mutating func setContainer(_ container: UUID, of space: UUID) {
            guard let i = document.spaces.firstIndex(where: { $0.id == space }) else { return }
            document.spaces[i].favoritesContainerID = container
        }

        /// SidebarStore.shareFavorites.
        mutating func share(newID: () -> UUID) {
            var lists = (document.profileFavorites ?? []).filter { items[$0.containerID] != nil }
            let plan = FavoritesSharing.share(favoritesBySpace(),
                                              lists: lists.map { FavoritesSharing.ProfileList($0, items: entries($0.containerID)) },
                                              newID: newID)
            for c in plan.created { items[c] = SidebarItem.container(.favorites(spaceID: ContainerKind.sharedFavoritesSpaceID), id: c) }
            // A favorite keeps its home as it moves.
            for m in plan.moves { reparent(m.item, to: m.container) }
            for (duplicate, _) in plan.duplicates {
                detach(duplicate)
                drop(duplicate)
            }
            for c in plan.dropped { items[c] = nil }
            lists = plan.lists
            for (space, container) in plan.containers { setContainer(container, of: space) }
            finish(lists)
        }

        /// SidebarStore.unshareFavorites.
        mutating func unshare(newID: () -> UUID) {
            var lists = (document.profileFavorites ?? []).filter { items[$0.containerID] != nil }
            let splits = FavoritesSharing.unshare(favoritesBySpace(), lists: lists)
            guard !splits.isEmpty else { return }
            var own: [UUID: UUID] = [:]
            for s in splits {
                let c = SidebarItem.container(.favorites(spaceID: s.spaceID), id: newID())
                items[c.id] = c
                own[s.spaceID] = c.id
            }
            // Copies first: the space that takes the favorites empties the list.
            for s in splits where !s.takes {
                for child in items[s.from]?.children ?? [] { copySubtree(child, into: own[s.spaceID]!, newID: newID) }
            }
            for s in splits where s.takes {
                for child in items[s.from]?.children ?? [] { reparent(child, to: own[s.spaceID]!) }
            }
            for s in splits { setContainer(own[s.spaceID]!, of: s.spaceID) }
            let emptied = Set(splits.map(\.from))
            for c in emptied { items[c] = nil }
            lists.removeAll { emptied.contains($0.containerID) }
            finish(lists)
        }

        /// The items back in the document: the ones it had in their order, then new ones.
        mutating func finish(_ lists: [ProfileFavorites]) {
            var seen = Set<UUID>()
            var out: [SidebarItem] = []
            for old in document.items {
                if let item = items[old.id], seen.insert(old.id).inserted { out.append(item) }
            }
            // New items in the order they hang in the tree, so a file reads the same each time.
            func walk(_ id: UUID) {
                guard let item = items[id] else { return }
                if seen.insert(id).inserted { out.append(item) }
                item.children.forEach(walk)
            }
            for list in lists { walk(list.containerID) }
            for space in document.spaces { walk(space.favoritesContainerID) }
            document.items = out
            document.profileFavorites = lists.isEmpty && document.profileFavorites == nil ? nil : lists
        }
    }
}

@_cdecl("argo_core_settings_shared_favorites")
public func argo_core_settings_shared_favorites(_ settings: UnsafePointer<CChar>?) -> Int32 {
    SharedFavorites.isOn(settings.map { String(cString: $0) }) ? 1 : 0
}

@_cdecl("argo_core_settings_set_shared_favorites")
public func argo_core_settings_set_shared_favorites(_ settings: UnsafePointer<CChar>?, _ on: Int32) -> UnsafeMutablePointer<CChar> {
    returned(SharedFavorites.setting(on != 0, in: settings.map { String(cString: $0) }))
}

@_cdecl("argo_core_sidebar_share_favorites")
public func argo_core_sidebar_share_favorites(_ json: UnsafePointer<CChar>?, _ on: Int32) -> UnsafeMutablePointer<CChar> {
    encoded(SharedFavorites.shaped(document(json), on: on != 0))
}
