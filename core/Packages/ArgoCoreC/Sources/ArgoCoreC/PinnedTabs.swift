import ArgoCore
import Foundation

/// Reset Pinned Tab (the Mac's Tabs ▸ Reset Pinned Tab, Arc's resetTab): a pinned tab or favorite goes back to its home,
/// the page it was pinned on (TabData.savedURL), with the home's name (homeTitle) when it has one (TabData.returnHome).
public enum PinnedHome {
    public struct Home: Equatable, Sendable {
        public var url: String
        /// The home page's title, nil when it was never seen (the tab keeps its last one until the page reports).
        public var title: String?
    }

    /// The home of the pinned tab or favorite `item`, nil for a Today tab, a tab without a home or an unknown item.
    public static func home(_ document: SidebarDocument, item: UUID) -> Home? {
        let byID = Dictionary(document.items.map { ($0.id, $0) }, uniquingKeysWith: { first, _ in first })
        guard let tab = byID[item]?.tab, !tab.savedURL.isEmpty, tab.savedURL != "about:blank" else { return nil }
        // Pinned: under a space's pinned or favorites container, however deep in folders (SidebarStore.isPinned).
        let roots = Set(document.spaces.flatMap { [$0.pinnedContainerID, $0.favoritesContainerID] })
        var seen = Set<UUID>()
        var up = byID[item]?.parentID
        while let id = up, seen.insert(id).inserted {
            if roots.contains(id) { return Home(url: tab.savedURL, title: tab.homeTitle) }
            up = byID[id]?.parentID
        }
        return nil
    }

    /// Edit Pinned URL…: `item`'s home becomes what was typed, nil when that is no address or the tab has no home of its own
    /// to change (SidebarStore.setPinnedURL). A tab on its old home goes along; one on another page keeps that.
    public static func setting(_ typed: String, item: UUID, in document: SidebarDocument) -> SidebarDocument? {
        guard let url = TypedURL.pinnedDestination(typed) else { return nil }
        return changing(item, in: document) { tab in
            if tab.url == tab.savedURL, tab.url != url {
                tab.url = url
                tab.savedTitle = ""
                tab.faviconKey = FaviconKey.key(for: url)
            }
            if tab.savedURL != url { tab.homeTitle = nil }
            tab.savedURL = url
        }
    }

    /// Replace Pinned URL with Current: the page `item` is on becomes its home.
    public static func replacing(item: UUID, in document: SidebarDocument) -> SidebarDocument? {
        changing(item, in: document) { $0.makeCurrentPageHome() }
    }

    private static func changing(_ item: UUID, in document: SidebarDocument, _ change: (inout TabData) -> Void) -> SidebarDocument? {
        guard home(document, item: item) != nil, let at = document.items.firstIndex(where: { $0.id == item }),
              var tab = document.items[at].tab, tab.liveItemURL == nil else { return nil }
        change(&tab)
        var changed = document
        changed.items[at].data = .tab(tab)
        return changed
    }
}

/// Collapse Pinned Tabs / Expand Pinned Tabs (the Mac's View menu, a click on the space's name; Arc's
/// spacesWithCollapsedPinnedSections): kept as the Mac keeps it, windows.json's `collapsedPinnedSpaces` (WindowPrefs).
/// Collapsed, a space lists only the pinned row of the open tab and the one last open (PinnedPeek).
public enum PinnedSection {
    /// The spaces whose pinned section is collapsed; none for a missing or unreadable file.
    public static func collapsed(_ json: String?) -> Set<UUID> {
        guard let json, let data = json.data(using: .utf8),
              let prefs = try? Store.decoder.decode(WindowPrefs.self, from: data) else { return [] }
        return prefs.collapsedPinnedSpaces
    }

    /// `json` (nil: none yet) with `collapsedPinnedSpaces` set to `spaces`, every other key kept.
    public static func setting(_ spaces: Set<UUID>, in json: String?) -> String {
        var object: [String: Any] = [:]
        if let json, let data = json.data(using: .utf8),
           let read = try? JSONSerialization.jsonObject(with: data) as? [String: Any] {
            object = read
        }
        object["collapsedPinnedSpaces"] = spaces.map(\.uuidString).sorted()
        guard let data = try? JSONSerialization.data(withJSONObject: object, options: [.prettyPrinted, .sortedKeys]) else {
            return json ?? "{}"
        }
        return String(decoding: data, as: UTF8.self)
    }
}

func textLines(_ p: UnsafePointer<CChar>?) -> [String] {
    string(p).split(whereSeparator: { $0 == "\n" || $0 == "\r\n" }).map(String.init)
}

/// Reset Pinned Tab (ABI 48): "url\ttitle" for `item`'s home (title empty when never seen), "" for none.
@_cdecl("argo_core_sidebar_pinned_home")
public func argo_core_sidebar_pinned_home(_ json: UnsafePointer<CChar>?, _ item: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    guard let id = UUID(uuidString: string(item)), let home = PinnedHome.home(document(json), item: id) else { return returned("") }
    let title = String((home.title ?? "").map { $0 == "\t" || $0 == "\n" || $0 == "\r" ? " " : $0 })
    return returned("\(home.url)\t\(title)")
}

/// Edit Pinned URL… with what was typed, or with NULL Replace Pinned URL with Current (ABI 103): sidebar.json's new text,
/// "" when nothing changes.
@_cdecl("argo_core_sidebar_set_pinned_home")
public func argo_core_sidebar_set_pinned_home(_ json: UnsafePointer<CChar>?, _ item: UnsafePointer<CChar>?,
                                              _ typed: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    guard let id = UUID(uuidString: string(item)) else { return returned("") }
    let read = document(json)
    let changed = typed.map { PinnedHome.setting(String(cString: $0), item: id, in: read) } ?? PinnedHome.replacing(item: id, in: read)
    return changed.map(encoded) ?? returned("")
}

@_cdecl("argo_core_windows_collapsed_pinned")
public func argo_core_windows_collapsed_pinned(_ json: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(PinnedSection.collapsed(json.map { String(cString: $0) }).map(\.uuidString).sorted().joined(separator: "\n"))
}

@_cdecl("argo_core_windows_set_collapsed_pinned")
public func argo_core_windows_set_collapsed_pinned(_ json: UnsafePointer<CChar>?, _ ids: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let spaces = Set(textLines(ids).compactMap { UUID(uuidString: $0) })
    return returned(PinnedSection.setting(spaces, in: json.map { String(cString: $0) }))
}

/// The rows a collapsed pinned section lists (PinnedPeek.listed): of `rows` (the top-level pinned rows, one per line, in
/// sidebar order), the open tab's row `open` and the peeked one `peek` (either empty for none), in order.
@_cdecl("argo_core_pinned_listed")
public func argo_core_pinned_listed(_ open: UnsafePointer<CChar>?, _ peek: UnsafePointer<CChar>?,
                                    _ rows: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let o = string(open), p = string(peek)
    return returned(PinnedPeek.listed(open: o.isEmpty ? nil : o, peek: p.isEmpty ? nil : p, pinnedRows: textLines(rows))
        .joined(separator: "\n"))
}
