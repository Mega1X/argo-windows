import ArgoCore
import Foundation

/// The Mac's Settings ▸ Privacy ▸ Block lists ▸ Advanced…: every list with its switch, lists added by their address, and
/// the person's own filters. Its changes are settings.json's customBlocklists, disabledCustomBlocklists,
/// personalBlockFilters and personalFiltersEnabled, which the Mac reads as well.
public enum BlockListsPage {
    static let sections: [(DesktopFilterList.Category, String)] = [
        (.ads, "Ads"), (.tracking, "Trackers"), (.annoyances, "Cookie notices and page annoyances"),
        (.mixed, "Security and privacy lists"), (.regional, "Regional lists"),
    ]

    /// What the page shows. A list goes by its address; `fetched` says which of those switched on have a copy here.
    public static func state(json: String?, folder: URL, note: String = "", busy: Bool = false) -> String {
        let s = settingsLoaded(json).settings
        let on = Set(s.customBlocklists)
        func row(_ address: String, _ name: String, _ detail: String) -> [String: Any] {
            ["id": address, "name": name, "detail": detail, "on": on.contains(address),
             "waiting": on.contains(address) && BlockLists.fetched(in: folder, for: address) == nil]
        }
        var groups: [[String: Any]] = sections.map { category, title in
            var lists = DesktopFilterList.catalog.filter { $0.category == category }
            if category == .regional { lists.sort { ($0.name, $0.detail) < ($1.name, $1.detail) } }
            var rows = lists.map { row($0.address, $0.name, $0.detail) }
            if category == .ads {
                rows.insert(["id": "argo", "name": "Argo’s own list", "detail": "Built in. Blocks third-party ad and tracker domains.",
                             "on": s.blockAdsAndTrackers, "waiting": false], at: 0)
            }
            return ["title": title, "rows": rows, "folded": category == .regional]
        }
        let own = s.customFilterAddresses
        if !own.isEmpty {
            groups.append(["title": "Your lists", "folded": false, "removable": true, "rows": own.map { address in
                row(address, BlockLists.title(in: folder, for: address) ?? URL(string: address)?.host ?? address, address)
            }])
        }
        let state: [String: Any] = ["groups": groups, "note": note, "busy": busy, "filters": s.personalBlockFilters ?? "",
                                    "useFilters": s.personalFiltersEnabled]
        guard let data = try? JSONSerialization.data(withJSONObject: state, options: [.sortedKeys]) else { return "{}" }
        return String(decoding: data, as: UTF8.self)
    }

    /// settings.json's text after a change on the page, nil for none, and what to tell the person: "on" and "off" a list's
    /// address (or "argo"), "add" one typed, "remove" one added, "filters" the text, "useFilters" 1 or 0.
    public static func changing(_ key: String, _ value: String, json: String?, folder: URL) -> (json: String?, note: String) {
        var s = settingsLoaded(json).settings
        let known = Set(DesktopFilterList.catalog.map(\.address)).union(s.customFilterAddresses)
        switch key {
        case "on", "off":
            if value == "argo" {
                s.blockAdsAndTrackers = key == "on"
            } else {
                guard known.contains(value) else { return (nil, "") }
                s.setFilterList(value, enabled: key == "on")
            }
        case "add":
            switch CustomBlocklist.adding(value, to: known.sorted(), httpsOnly: false) {
            case .invalid: return (nil, "Enter the address of a list, such as https://example.com/list.txt.")
            case .alreadyAdded: return (nil, "That list is already here.")
            case .added(let all): s.setFilterList(all.last ?? "", enabled: true)
            }
        case "remove":
            guard s.customFilterAddresses.contains(value) else { return (nil, "") }
            s.forgetFilterList(value)
            try? FileManager.default.removeItem(at: BlockLists.file(in: folder, for: value))
        case "filters":
            guard value.utf8.count <= 1 << 20 else { return (nil, "Your filters are too long.") }
            s.personalBlockFilters = value.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty ? nil : value
            return (written(s, json), "Your filters are saved.")
        case "useFilters":
            guard value == "0" || value == "1" else { return (nil, "") }
            s.personalFiltersEnabled = value == "1"
        default: return (nil, "")
        }
        return (written(s, json), "")
    }

    private static func written(_ s: AppSettings, _ json: String?) -> String? { SettingsPage.written(s, over: json) }
}

/// The block lists page's state (ABI 100): settings.json's text, the Blocklists folder, a note, and whether lists are
/// being fetched.
@_cdecl("argo_core_block_lists_state")
public func argo_core_block_lists_state(_ json: UnsafePointer<CChar>?, _ folder: UnsafePointer<CChar>?, _ note: UnsafePointer<CChar>?,
                                        _ busy: Int32) -> UnsafeMutablePointer<CChar> {
    returned(BlockListsPage.state(json: json.map { String(cString: $0) }, folder: URL(fileURLWithPath: string(folder), isDirectory: true),
                                  note: string(note), busy: busy != 0))
}

/// A change on it: the note, a line break, then settings.json's new text (empty when nothing changed).
@_cdecl("argo_core_block_lists_change")
public func argo_core_block_lists_change(_ json: UnsafePointer<CChar>?, _ folder: UnsafePointer<CChar>?, _ key: UnsafePointer<CChar>?,
                                         _ value: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let change = BlockListsPage.changing(string(key), string(value), json: json.map { String(cString: $0) },
                                         folder: URL(fileURLWithPath: string(folder), isDirectory: true))
    return returned("\(change.note)\n\(change.json ?? "")")
}

/// The value the settings page has for `key` ("1" or "0" for a switch), "" for one it doesn't have.
@_cdecl("argo_core_setting_value")
public func argo_core_setting_value(_ json: UnsafePointer<CChar>?, _ key: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(SettingsPage.rows(json.map { String(cString: $0) }).first { $0.key == string(key) }?.value ?? "")
}
