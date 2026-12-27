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

    /// One line per space, "id<TAB>title<TAB>emoji<TAB>sidebar<TAB>shown<TAB>colour<TAB>engine<TAB>profile<TAB>symbol<TAB>glyph<TAB>picture",
    /// in order: the C interface's form. `sidebar` and `shown` are the window's colours for the space (`style`), `colour` the editor's
    /// swatch, `engine` the space's own search engine (`engine(of:)`), empty for the default, `profile` its profile's Chromium folder (`Profiles.folder`), empty for Default, `symbol`
    /// its SF Symbol and `glyph` Windows' glyph for it (`SpaceIcons`), and `picture` 1 when it has a picture.
    public static func lines(_ document: SidebarDocument) -> String {
        ordered(document).map { space in
            let clean = { (text: String) in
                text.replacingOccurrences(of: "\t", with: " ").replacingOccurrences(of: "\n", with: " ")
                    .replacingOccurrences(of: "\r", with: " ")
            }
            let look = style(space.theme)
            return "\(space.id.uuidString)\t\(clean(space.title))\t\(clean(space.emoji))\t\(look.sidebar)\t\(look.shown)\t\(swatch(of: space.theme) ?? -1)\t\(engine(of: space)?.rawValue ?? "")\t\(Profiles.folder(of: space, in: document))\t\(space.symbol ?? "")\t\(SpaceIcons.emoji(for: space.symbol) ?? "")\t\(space.iconImage?.isEmpty == false ? 1 : 0)"
        }.joined(separator: "\n")
    }

    /// The engine the command bar searches in this space (GitHub #306): `Space.searchEngine` holds its Chromium
    /// keyword, as the Mac writes it (ChromiumSearchEngine); nil, or a keyword Windows doesn't know, is the default.
    public static func engine(of space: Space) -> SearchEngine? {
        guard let keyword = space.searchEngine?.lowercased(), !keyword.isEmpty else { return nil }
        return SearchEngine.allCases.first { ChromiumSearchEngine($0).keyword == keyword }
    }

    /// The space searching with `engine` (nil: the default again), saved as its keyword for the Mac to read.
    public static func settingEngine(_ space: UUID, to engine: SearchEngine?, in document: SidebarDocument) -> SidebarDocument {
        var document = document
        guard let i = document.spaces.firstIndex(where: { $0.id == space }) else { return document }
        document.spaces[i].searchEngine = engine.map { ChromiumSearchEngine($0).keyword }
        return document
    }

    /// The colours the editor offers, Arc's bright first page (SpaceColorPresets.brand): a pick makes the theme a
    /// new space gets from it (newSpaceTheme).
    public static let swatches = SpaceColorPresets.brand

    /// The swatch a theme was made from, if it was.
    public static func swatch(of theme: SpaceTheme) -> Int? {
        guard let key = theme.key, key.count == 1 else { return nil }
        return swatches.firstIndex { $0.caseInsensitiveCompare(key[0]) == .orderedSame }
    }

    /// The window's light look for a theme: the sidebar in the theme's light tint (tintedLight, as the Mac's
    /// palette builds it from the theme's colour), as strong as the theme editor has it, and the shown tab's row three quarters of the way to white, as the Mac's
    /// selected row is white at 0.74 over it.
    public static func style(_ theme: SpaceTheme) -> (sidebar: String, shown: String) {
        let light = ThemeEditor.tint(theme)
        return (hex(light), hex(RGB.white.mixed(with: light, 0.26)))
    }

    static func hex(_ c: RGB) -> String {
        let byte = { (v: Double) in Int((min(1, max(0, v)) * 255).rounded()) }
        return String(format: "#%02X%02X%02X", byte(c.r), byte(c.g), byte(c.b))
    }

    /// The editor's icon and colour saved: the first character typed becomes the emoji (in place of a symbol or
    /// picture), an empty field takes an emoji away but leaves a symbol or picture the window can't show, and a
    /// swatch (0..<swatches.count) gives the space that colour's theme; any other number keeps the theme.
    public static func styling(_ space: UUID, emoji: String, swatch: Int, in document: SidebarDocument) -> SidebarDocument {
        var document = document
        guard let i = document.spaces.firstIndex(where: { $0.id == space }) else { return document }
        let typed = emoji.trimmingCharacters(in: .whitespacesAndNewlines)
        if let first = typed.first {
            document.spaces[i].icon = .emoji(String(first))
        } else if case .emoji = document.spaces[i].icon {
            document.spaces[i].icon = .none
        }
        if swatches.indices.contains(swatch), Spaces.swatch(of: document.spaces[i].theme) != swatch {
            document.spaces[i].theme = SpaceColorPresets.newSpaceTheme(index: swatch)
        }
        return document
    }

    /// A new space after the others, as SidebarStore.createSpace makes one: its own favorites, pinned and Today
    /// containers and the next preset theme. It's named by its place, "Space 2", until the editor that opens with
    /// it names it.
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

    /// Manage Spaces put the space at `index` of the sidebar's order, as the Mac's SidebarStore.moveSpace: clamped
    /// to the order, which first takes in any space it left out, as `ordered` shows them.
    public static func moving(_ space: UUID, to index: Int, in document: SidebarDocument) -> SidebarDocument {
        var document = document
        document.spaceOrder = ordered(document).map(\.id)
        guard let from = document.spaceOrder.firstIndex(of: space) else { return document }
        document.spaceOrder.remove(at: from)
        document.spaceOrder.insert(space, at: min(max(0, index), document.spaceOrder.count))
        return document
    }

    /// The space's editor saved a name (SpaceEditorView): at most Space.maximumTitleLength characters, and
    /// "Space" for none.
    public static func renaming(_ space: UUID, to title: String, in document: SidebarDocument) -> SidebarDocument {
        var document = document
        guard let i = document.spaces.firstIndex(where: { $0.id == space }) else { return document }
        let name = Space.limitedTitle(title.trimmingCharacters(in: .whitespacesAndNewlines))
        document.spaces[i].title = name.isEmpty ? "Space" : name
        return document
    }

    /// Every tab the space holds, its favorites (unless another space shares them), pinned tabs and folders and
    /// Today tabs, in the sidebar's order: what deleting it sends to the archive.
    public static func tabs(of space: UUID, in document: SidebarDocument) -> [TodayTab] {
        containedItems(of: space, in: document).compactMap { item in
            item.tab.map { TodayTab(id: item.id, url: $0.url, title: item.displayTitle) }
        }
    }

    static func containedItems(of space: UUID, in document: SidebarDocument) -> [SidebarItem] {
        guard let s = document.spaces.first(where: { $0.id == space }) else { return [] }
        let byID = Dictionary(document.items.map { ($0.id, $0) }, uniquingKeysWith: { first, _ in first })
        // A profile's favorites stay with the profile (Arc): another space with the same list keeps them.
        let shared = document.spaces.contains { $0.id != space && $0.favoritesContainerID == s.favoritesContainerID }
        var seen = Set<UUID>()
        var out: [SidebarItem] = []
        func walk(_ id: UUID) {
            guard seen.insert(id).inserted, let item = byID[id] else { return }
            out.append(item)
            item.children.forEach(walk)
        }
        for container in (shared ? [] : [s.favoritesContainerID]) + [s.pinnedContainerID, s.todayContainerID] { walk(container) }
        return out
    }

    /// The document without the space and everything it held (SidebarStore.deleteSpace); nil when it's the only
    /// space or isn't there. Its tabs go to the archive first (`tabs(of:in:)`).
    public static func deleting(_ space: UUID, from document: SidebarDocument) -> SidebarDocument? {
        guard ordered(document).count > 1, document.spaces.contains(where: { $0.id == space }) else { return nil }
        var document = document
        let gone = Set(containedItems(of: space, in: document).map(\.id))
        document.items.removeAll { gone.contains($0.id) }
        document.spaces.removeAll { $0.id == space }
        document.spaceOrder.removeAll { $0 == space }
        return document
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

/// Manage Spaces (ABI 56): `space` goes to `index` of the order.
@_cdecl("argo_core_sidebar_move_space")
public func argo_core_sidebar_move_space(_ json: UnsafePointer<CChar>?, _ space: UnsafePointer<CChar>?,
                                         _ index: Int32) -> UnsafeMutablePointer<CChar> {
    guard let id = UUID(uuidString: string(space)) else { return encoded(document(json)) }
    return encoded(Spaces.moving(id, to: Int(index), in: document(json)))
}

@_cdecl("argo_core_sidebar_rename_space")
public func argo_core_sidebar_rename_space(_ json: UnsafePointer<CChar>?, _ space: UnsafePointer<CChar>?,
                                           _ title: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    guard let id = UUID(uuidString: string(space)) else { return encoded(document(json)) }
    return encoded(Spaces.renaming(id, to: string(title), in: document(json)))
}

@_cdecl("argo_core_sidebar_space_engine")
public func argo_core_sidebar_space_engine(_ json: UnsafePointer<CChar>?, _ space: UnsafePointer<CChar>?,
                                           _ engine: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    guard let id = UUID(uuidString: string(space)) else { return encoded(document(json)) }
    return encoded(Spaces.settingEngine(id, to: SearchEngine(rawValue: string(engine).lowercased()), in: document(json)))
}

@_cdecl("argo_core_space_swatches")
public func argo_core_space_swatches() -> UnsafeMutablePointer<CChar> {
    returned(Spaces.swatches.joined(separator: "\n"))
}

@_cdecl("argo_core_sidebar_style_space")
public func argo_core_sidebar_style_space(_ json: UnsafePointer<CChar>?, _ space: UnsafePointer<CChar>?,
                                          _ emoji: UnsafePointer<CChar>?, _ swatch: Int32) -> UnsafeMutablePointer<CChar> {
    guard let id = UUID(uuidString: string(space)) else { return encoded(document(json)) }
    return encoded(Spaces.styling(id, emoji: string(emoji), swatch: Int(swatch), in: document(json)))
}

/// "id\turl\ttitle" lines, as argo_core_sidebar_today_tabs gives them, for every tab the space holds.
@_cdecl("argo_core_sidebar_space_tabs")
public func argo_core_sidebar_space_tabs(_ json: UnsafePointer<CChar>?, _ space: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    guard let id = UUID(uuidString: string(space)) else { return returned("") }
    return returned(TodayTabs.lines(Spaces.tabs(of: id, in: document(json))))
}

/// The document without the space, or "" when it can't go (the only space, or not there).
@_cdecl("argo_core_sidebar_delete_space")
public func argo_core_sidebar_delete_space(_ json: UnsafePointer<CChar>?, _ space: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    guard let id = UUID(uuidString: string(space)), let left = Spaces.deleting(id, from: document(json)) else { return returned("") }
    return encoded(left)
}
