import ArgoCore
import Foundation

/// The pop-up blocker, as the Mac's Chromium one (ArgoCore BlockedPopups): a window.open or target=_blank a page makes
/// without a click to back it, or past the one tab a click may open, is held back unless the site is always allowed
/// (Chromium's own pop-up setting for the site). The Mac's engine keeps the page's list; on Windows the shell keeps it
/// and this decides what it shows and opens: the button's help, the menu's heading, one row per address still
/// waiting, Open All and Always Allow, and the list after some are opened.
public enum PopupBlocker {
    /// Chromium's WindowOpenDisposition, as CEF passes it to OnBeforePopup: the ones a pop-up can ask for.
    static let newTabOrWindow: Set<Int> = [3, 4, 5, 6]  // new foreground tab, background tab, popup, window

    /// Whether a page's request for a new tab or window is held back: no click backs it, it asks for a new tab or
    /// window (a download, the same tab or picture in picture is not a pop-up) and its site isn't always allowed.
    public static func blocks(userGesture: Bool, disposition: Int, allowed: Bool) -> Bool {
        !userGesture && !allowed && newTabOrWindow.contains(disposition)
    }

    /// The key in settings.json for the sites whose pop-ups always open: the Mac keeps Chromium's own pop-up setting,
    /// which Windows can't read apart from its default (Argo sets that to allow, so every pop-up reaches Argo to be
    /// decided here), so the sites go in settings.json, which the Mac's Argo reads past.
    public static let allowedKey = "popupsAllowedSites"

    static func object(_ json: String?) -> [String: Any] {
        guard let json, let read = try? JSONSerialization.jsonObject(with: Data(json.utf8)) as? [String: Any] else { return [:] }
        return read
    }

    /// Whether `page`'s site always opens its pop-ups, by settings.json's text.
    public static func allowed(page: String, settings json: String?) -> Bool {
        guard let site = BlockedPopups.site(of: page) else { return false }
        return (object(json)[allowedKey] as? [String])?.contains(site) ?? false
    }

    /// settings.json's text with `page`'s site put in or taken out of the allowed sites, every other key kept; nil for
    /// a page without a site.
    public static func toggled(page: String, settings json: String?) -> String? {
        guard let site = BlockedPopups.site(of: page) else { return nil }
        var o = object(json)
        var sites = (o[allowedKey] as? [String]) ?? []
        if let i = sites.firstIndex(of: site) { sites.remove(at: i) } else { sites.append(site) }
        if sites.isEmpty { o.removeValue(forKey: allowedKey) } else { o[allowedKey] = sites.sorted() }
        guard let data = try? JSONSerialization.data(withJSONObject: o, options: [.prettyPrinted, .sortedKeys]) else { return nil }
        return String(decoding: data, as: UTF8.self)
    }

    /// The shell's list: "id\turl" a line, oldest first.
    static func list(_ text: String) -> BlockedPopups {
        var ids: [Int] = [], urls: [String] = []
        for line in text.split(separator: "\n") {
            let parts = line.split(separator: "\t", maxSplits: 1, omittingEmptySubsequences: false)
            guard parts.count == 2, let id = Int(parts[0]), !parts[1].isEmpty else { continue }
            ids.append(id)
            urls.append(String(parts[1]))
        }
        var popups = BlockedPopups()
        popups.update(ids: ids, urls: urls)
        return popups
    }

    /// The menu for the page at `page`: "b\t<button help>" and "h\t<heading>", then "p\t<id>\t<title>" for each
    /// pop-up still to open, "a\t<Open All…>" when there are two or more, and "s\t<Always Allow…>" for a web page.
    /// Nothing at all when none is waiting.
    public static func menu(list text: String, page: String) -> String {
        let waiting = list(text).waiting
        guard !waiting.isEmpty else { return "" }
        var lines = ["b\t\(BlockedPopups.buttonTitle(count: waiting.count))",
                     "h\t\(BlockedPopups.heading(count: waiting.count))"]
        lines += waiting.map { "p\t\($0.id)\t\(BlockedPopups.menuTitle(url: $0.url))" }
        if waiting.count > 1 { lines.append("a\t\(BlockedPopups.openAllTitle(count: waiting.count))") }
        if let allow = BlockedPopups.allowTitle(pageURL: page) { lines.append("s\t\(allow)") }
        return lines.joined(separator: "\n")
    }

    /// Opens pop-up `id`, or all of them for nil: "o\t<url>" for each to open as a tab, in the page's order, then
    /// "r\t<id>\t<url>" for each left on the list (an address the page asked for twice opens once).
    public static func open(list text: String, id: Int?) -> String {
        var popups = list(text)
        let picked = popups.open(id)
        var lines = picked.map { "o\t\($0.url)" }
        lines += popups.listed.filter { !popups.opened.contains($0.id) }.map { "r\t\($0.id)\t\($0.url)" }
        return lines.joined(separator: "\n")
    }

    /// The page opened `url` itself, with a click: the list without it.
    public static func opened(list text: String, url: String) -> String {
        var popups = list(text)
        popups.markOpened(url: url)
        return popups.listed.filter { !popups.opened.contains($0.id) }.map { "\($0.id)\t\($0.url)" }
            .joined(separator: "\n")
    }
}

/// Pop-up blocker (ABI 76): 1 when a page's request (CEF's `disposition`, with or without a click) is held back.
@_cdecl("argo_core_popup_blocks")
public func argo_core_popup_blocks(_ userGesture: Int32, _ disposition: Int32, _ allowed: Int32) -> Int32 {
    PopupBlocker.blocks(userGesture: userGesture != 0, disposition: Int(disposition), allowed: allowed != 0) ? 1 : 0
}

/// Pop-up blocker (ABI 76): the menu for `list` ("id\turl" lines) on the page at `page`.
@_cdecl("argo_core_popups_menu")
public func argo_core_popups_menu(_ list: UnsafePointer<CChar>?, _ page: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(PopupBlocker.menu(list: string(list), page: string(page)))
}

/// Pop-up blocker (ABI 76): pop-up `id` (-1: all) opened from `list`: what to open and what stays.
@_cdecl("argo_core_popups_open")
public func argo_core_popups_open(_ list: UnsafePointer<CChar>?, _ id: Int32) -> UnsafeMutablePointer<CChar> {
    returned(PopupBlocker.open(list: string(list), id: id < 0 ? nil : Int(id)))
}

/// Pop-up blocker (ABI 76): `list` without `url`, which the page opened itself.
@_cdecl("argo_core_popups_opened")
public func argo_core_popups_opened(_ list: UnsafePointer<CChar>?, _ url: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(PopupBlocker.opened(list: string(list), url: string(url)))
}


/// Pop-up blocker (ABI 76): 1 when `page`'s site always opens its pop-ups, by settings.json's text (NULL: none).
@_cdecl("argo_core_popups_allowed")
public func argo_core_popups_allowed(_ settings: UnsafePointer<CChar>?, _ page: UnsafePointer<CChar>?) -> Int32 {
    PopupBlocker.allowed(page: string(page), settings: settings.map { String(cString: $0) }) ? 1 : 0
}
