import ArgoCore
import Foundation

/// The menu a right click on a page opens, and what a click with a key held or the middle button does. On the Mac
/// Chromium composes the menu and Argo changes a few items; the engine Windows runs on has only Undo to Select All, so
/// the rest is listed here, in Chrome's order and the Mac's words.
public enum PageMenu {
    public enum Media: Int32, Sendable { case none = 0, image, video, audio }

    /// What the click was on.
    public struct Place: Sendable {
        public var page = ""
        public var link = ""
        public var source = ""
        public var media = Media.none
        public var selection = ""
        public var editable = false
        public var canGoBack = false
        public var canGoForward = false
        /// An incognito or Stronghold window: nothing there opens in the person's own profile.
        public var isPrivate = false
        /// It is the tab on screen, which the window's own commands act on.
        public var shownTab = false
        /// The tab can be kept in the sidebar, and where it is now.
        public var pins = false
        public var pinned = false
        public var favorite = false
        public init() {}
    }

    /// An item: its id, its words, whether it can be picked. An empty id is a separator, ">" opens a submenu and "<" ends it.
    public struct Item: Equatable, Sendable {
        public var id: String
        public var title: String
        public var enabled = true
        static let separator = Item(id: "", title: "")
    }

    /// A page a tab can open: a menu item offers nothing for a javascript: link.
    static func opens(_ url: String) -> Bool {
        let lower = url.lowercased()
        return lower.hasPrefix("http://") || lower.hasPrefix("https://")
    }

    public static func items(_ place: Place, engine: SearchEngine) -> [Item] {
        var groups: [[Item]] = []
        if opens(place.link) {
            var open = [Item(id: "linkTab", title: LinkMenu.newTabTitle)]
            if !place.isPrivate {
                open += [Item(id: "linkSplit", title: "Open Link in Split View"),
                         Item(id: "linkLittle", title: "Open Link in Little Window"),
                         Item(id: "linkIncognito", title: "Open Link in Incognito Window")]
            }
            groups.append(open)
            groups.append([Item(id: "linkSave", title: "Save Link"), Item(id: "linkCopy", title: "Copy Link")])
        } else if !place.link.isEmpty {
            // Another app's address or a script: only its address.
            groups.append([Item(id: "linkCopy", title: "Copy Link")])
        }
        let sourced = opens(place.source)
        switch place.media {
        case .none: break
        case .image:
            var image = sourced ? [Item(id: "sourceTab", title: "Open Image in New Tab"), Item(id: "sourceSave", title: "Save Image")] : []
            if !place.source.isEmpty { image.append(Item(id: "imageCopy", title: "Copy Image")) }
            if sourced { image.append(Item(id: "sourceCopy", title: "Copy Image Address")) }
            groups.append(image)
        case .video, .audio:
            let name = place.media == .video ? "Video" : "Audio"
            // A video a script feeds (blob:) has no address of its own.
            if sourced {
                groups.append([Item(id: "sourceTab", title: "Open \(name) in New Tab"),
                               Item(id: "sourceSave", title: "Save \(name)"),
                               Item(id: "sourceCopy", title: "Copy \(name) Address")])
            }
        }
        let words = place.selection.split(whereSeparator: \.isWhitespace).joined(separator: " ")
        if !words.isEmpty {
            var selected: [Item] = []
            // The engine's own menu has Copy in a field.
            if !place.editable { selected.append(Item(id: "copy", title: "Copy")) }
            let shown = words.count > 40 ? words.prefix(40).trimmingCharacters(in: .whitespaces) + "…" : words
            selected.append(Item(id: "search", title: "Search \(engine.label) for “\(shown)”"))
            groups.append(selected)
        }
        if groups.isEmpty, !place.editable {
            groups.append([Item(id: "back", title: "Back", enabled: place.canGoBack),
                           Item(id: "forward", title: "Forward", enabled: place.canGoForward),
                           Item(id: "reload", title: "Reload")])
            var page = [Item(id: "savePageAs", title: "Save As…"), Item(id: "print", title: "Print…")]
            if opens(place.page) { page.append(Item(id: "viewSource", title: "View Page Source")) }
            groups.append(page)
            if place.shownTab, opens(place.page) { groups.append(tab(place)) }
        }
        groups.append([Item(id: "inspect", title: "Inspect")])
        return Array(groups.filter { !$0.isEmpty }.joined(separator: [.separator]))
    }

    /// What the Mac's menu bar has for the page: Windows has none, and nothing here should have to be typed in the bar.
    private static func tab(_ place: Place) -> [Item] {
        var items: [Item] = []
        if place.pins {
            items = [Item(id: "pinTab", title: place.pinned ? "Unpin Tab" : "Pin Tab"),
                     Item(id: "favoriteTab", title: place.favorite ? "Remove from Favorites" : "Add to Favorites")]
        }
        items += [Item(id: ">", title: "More"),
                  Item(id: "share", title: "Share…"),
                  Item(id: "copyURLMarkdown", title: "Copy URL as Markdown"),
                  Item(id: "capturePage", title: "Capture Part of the Page"),
                  Item(id: "captureFullPage", title: "Capture Full Page"),
                  Item(id: "capturePortrait", title: "Capture in Portrait Mode"),
                  Item(id: "pictureInPicture", title: "Picture in Picture"),
                  Item(id: "pageLens", title: "Page Lens")]
        if !place.isPrivate {
            items += [.separator, Item(id: "argoAskPage", title: "Ask About This Page"),
                      Item(id: "argoSummarizePage", title: "Summarize This Page"), Item(id: "newBoost", title: "New Boost")]
        }
        return items + [Item(id: "<", title: "")]
    }

    /// Where a link clicked with a key held or the middle button opens: "page" (as any click), "behind" (a tab behind,
    /// Ctrl or the middle button), "front" (a tab in front, Ctrl+Shift), "little" (Shift: the Mac peeks, which Windows
    /// doesn't have yet), "save" (Alt) or "nothing" (a new tab no click asked for).
    /// `disposition` is the engine's (cef_window_open_disposition_t).
    public static func click(disposition: Int32, userGesture: Bool, isPrivate: Bool) -> String {
        switch disposition {
        case 3, 4, 5, 6, 7, 8:
            guard userGesture else { return "nothing" }
            switch disposition {
            case 4: return "behind"
            case 6: return isPrivate ? "front" : "little"
            case 7: return "save"
            default: return "front"
            }
        default: return "page"
        }
    }
}

/// A page's menu (ABI 86): "<id>\t<0|1>\t<title>" lines, an empty one between groups. `flags`: 1 a field, 2 it can go
/// back, 4 forward, 8 an incognito or Stronghold window, 16 the tab on screen, 32 it can be pinned, 64 it is pinned, 128
/// it is a favorite.
@_cdecl("argo_core_page_menu")
public func argo_core_page_menu(_ engineID: UnsafePointer<CChar>?, _ page: UnsafePointer<CChar>?,
                                _ link: UnsafePointer<CChar>?, _ source: UnsafePointer<CChar>?, _ media: Int32,
                                _ selection: UnsafePointer<CChar>?, _ flags: Int32) -> UnsafeMutablePointer<CChar> {
    var place = PageMenu.Place()
    place.page = string(page)
    place.link = string(link)
    place.source = string(source)
    place.media = PageMenu.Media(rawValue: media) ?? .none
    place.selection = string(selection)
    place.editable = flags & 1 != 0
    place.canGoBack = flags & 2 != 0
    place.canGoForward = flags & 4 != 0
    place.isPrivate = flags & 8 != 0
    place.shownTab = flags & 16 != 0
    place.pins = flags & 32 != 0
    place.pinned = flags & 64 != 0
    place.favorite = flags & 128 != 0
    return returned(PageMenu.items(place, engine: engine(engineID))
        .map { $0.id.isEmpty ? "" : "\($0.id)\t\($0.enabled ? 1 : 0)\t\($0.title)" }.joined(separator: "\n"))
}

@_cdecl("argo_core_link_click")
public func argo_core_link_click(_ disposition: Int32, _ userGesture: Int32, _ isPrivate: Int32) -> UnsafeMutablePointer<CChar> {
    returned(PageMenu.click(disposition: disposition, userGesture: userGesture != 0, isPrivate: isPrivate != 0))
}

/// The file a site's icon is kept in under Favicons (the Mac's FaviconCache.fileName of its FaviconKey), "" for an
/// address without a site.
@_cdecl("argo_core_site_icon_file")
public func argo_core_site_icon_file(_ url: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let address = string(url)
    guard PageMenu.opens(address), let key = FaviconKey.key(for: address) else { return returned("") }
    let safe = key.map { $0.isLetter || $0.isNumber || $0 == "." || $0 == "-" ? String($0) : "_" }.joined()
    return returned(safe.count <= 120 ? safe + ".png" : "")
}
