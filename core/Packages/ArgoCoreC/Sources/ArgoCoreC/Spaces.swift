import ArgoCore
import Foundation

/// The spaces of sidebar.json, for the command bar's "Switch to" and "Move Tab to" rows and its New Space command.
/// The window shows one space's Today tabs at a time (TodayTabs); everything else a space holds stays as it is.
public enum Spaces {
    /// The spaces in the sidebar's order; any the order leaves out follow, as the Mac shows them.
    public static func ordered(_ document: SidebarDocument) -> [Space] {
        let listed = document.spaceOrder.compactMap { id in document.spaces.first { $0.id == id } }
        return listed + document.spaces.filter { !document.spaceOrder.contains($0.id) }
    }

    /// One line per space, "id<TAB>title", in order: the C interface's form.
    public static func lines(_ document: SidebarDocument) -> String {
        ordered(document).map { space in
            let title = space.title.replacingOccurrences(of: "\t", with: " ").replacingOccurrences(of: "\n", with: " ")
                .replacingOccurrences(of: "\r", with: " ")
            return "\(space.id.uuidString)\t\(title)"
        }.joined(separator: "\n")
    }

    /// A new space after the others, as SidebarStore.createSpace makes one: its own favorites, pinned and Today
    /// containers and the next preset theme. Windows has no space editor yet, so it's named by its place,
    /// "Space 2", and renamed on the Mac or later here.
    public static func adding(to document: SidebarDocument, now: Date = Date()) -> (document: SidebarDocument, id: UUID) {
        var document = document
        let id = UUID()
        let favorites = SidebarItem.container(.favorites(spaceID: id))
        let pinned = SidebarItem.container(.pinned(spaceID: id))
        let today = SidebarItem.container(.today(spaceID: id))
        let count = ordered(document).count
        let taken = Set(document.spaces.map(\.title))
        var n = count + 1
        while taken.contains("Space \(n)") { n += 1 }
        let theme = SpaceTheme.presets[document.spaceOrder.count % SpaceTheme.presets.count]
        let space = Space(id: id, title: "Space \(n)", emoji: "", theme: theme, favoritesContainerID: favorites.id,
                          pinnedContainerID: pinned.id, todayContainerID: today.id, createdAt: now)
        document.items += [favorites, pinned, today]
        document.spaces.append(space)
        document.spaceOrder.append(id)
        return (document, id)
    }

    /// The document with a tab for `url` added at the end of `space`'s Today tabs: "Move Tab to" a space.
    public static func addingTab(url: String, title: String, to space: UUID, in document: SidebarDocument) -> SidebarDocument {
        guard document.spaces.contains(where: { $0.id == space }) else { return document }
        var tabs = TodayTabs.read(document, space: space)
        tabs.append(TodayTab(id: nil, url: url, title: title))
        return TodayTabs.write(tabs, into: document, space: space)
    }
}

@_cdecl("argo_core_sidebar_spaces")
public func argo_core_sidebar_spaces(_ json: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(Spaces.lines(document(json)))
}

@_cdecl("argo_core_sidebar_add_space")
public func argo_core_sidebar_add_space(_ json: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    encoded(Spaces.adding(to: document(json)).document)
}

@_cdecl("argo_core_sidebar_add_today_tab")
public func argo_core_sidebar_add_today_tab(_ json: UnsafePointer<CChar>?, _ space: UnsafePointer<CChar>?,
                                            _ url: UnsafePointer<CChar>?, _ title: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    guard let id = UUID(uuidString: string(space)) else { return encoded(document(json)) }
    return encoded(Spaces.addingTab(url: string(url), title: string(title), to: id, in: document(json)))
}
