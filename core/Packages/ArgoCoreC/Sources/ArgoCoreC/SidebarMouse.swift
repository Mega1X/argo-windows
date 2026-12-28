import ArgoCore
import Foundation

/// The menus of the sidebar's rows (the Mac's SidebarMenus): right-click a tab, a pinned tab or favorite, a split and its
/// panes, a group, a folder, a live folder, several picked tabs, or the space. What Windows has no way to do yet is left out.
/// Windows has no menu bar, so what the Mac keeps there for a tab or a space (Pin Tab, Add to Favorites, Reset Pinned Tab,
/// Collapse All Folders…) is in these menus: nothing about them has to be typed in the bar.
public enum SidebarMenu {
    /// What was clicked, as the shell's JSON gives it; a missing key is off.
    public struct Place: Decodable, Equatable {
        /// tab, pinned, favorite, pane, split, group, folder, live, picked, space or toolbar.
        public var kind: String
        public var web = false        // its page is a website's
        public var open = false       // it is the tab on screen
        public var muted = false
        public var named = false      // it has a name of its own
        public var customIcon = false
        public var vertical = false   // a split's panes are stacked
        public var others = false     // Today has other tabs
        public var below = false      // Today has tabs below it
        public var home = false       // a pinned tab or favorite with a page of its own, which can change
        public var away = false       // and it is on another page
        public var count = 0          // how many tabs are picked
        public var inSplit = false    // one of them is a split's pane
        public var panes = 0          // the most a split holds
        public var isPrivate = false  // an incognito window's, or a Blank Window's
        public var icon = ""          // a folder's symbol
        public var space = ""
        public var spaces: [[String]] = []  // id and title
        public var pins = false       // it can be pinned; of picked tabs, one of them can
        public var pinned = false     // every picked tab is pinned already; of a space, it has pinned tabs or folders
        public var collapsed = false  // the space's pinned tabs are folded away
        public var folder = ""        // the folder the tab is in
        public var folders: [[String]] = []  // the space's pinned folders, id and name
        public var engine = ""        // the space's own search engine, none for the default
        public var toolbar = false    // of a space, the toolbar is above the page
        public var field = false      // of the toolbar, the pointer is on its address field
        public var selected = false   // and some of the address is selected
        public var hides = false      // the toolbar stays out of sight until it is needed; `open`: it is above the page

        enum CodingKeys: String, CodingKey {
            case kind, web, open, muted, named, customIcon, vertical, others, below, home, away, count, inSplit, panes, isPrivate, icon, space, spaces
            case pins, pinned, collapsed, folder, folders, engine, hides, toolbar, field, selected
        }

        public init(kind: String) { self.kind = kind }

        public init(from decoder: Decoder) throws {
            let c = try decoder.container(keyedBy: CodingKeys.self)
            func flag(_ key: CodingKeys) -> Bool { (try? c.decode(Bool.self, forKey: key)) ?? false }
            kind = try c.decode(String.self, forKey: .kind)
            web = flag(.web); open = flag(.open); muted = flag(.muted); named = flag(.named)
            customIcon = flag(.customIcon); vertical = flag(.vertical); others = flag(.others); below = flag(.below)
            home = flag(.home); away = flag(.away); inSplit = flag(.inSplit)
            count = (try? c.decode(Int.self, forKey: .count)) ?? 0
            panes = (try? c.decode(Int.self, forKey: .panes)) ?? 0
            isPrivate = flag(.isPrivate)
            icon = (try? c.decode(String.self, forKey: .icon)) ?? ""
            space = (try? c.decode(String.self, forKey: .space)) ?? ""
            spaces = (try? c.decode([[String]].self, forKey: .spaces)) ?? []
            pins = flag(.pins); pinned = flag(.pinned); collapsed = flag(.collapsed)
            hides = flag(.hides); toolbar = flag(.toolbar); field = flag(.field); selected = flag(.selected)
            folder = (try? c.decode(String.self, forKey: .folder)) ?? ""
            folders = (try? c.decode([[String]].self, forKey: .folders)) ?? []
            engine = (try? c.decode(String.self, forKey: .engine)) ?? ""
        }
    }

    public struct Row: Equatable {
        public var id: String, title: String
        public var enabled = true
        public var checked = false
        public init(_ id: String, _ title: String, enabled: Bool = true, checked: Bool = false) {
            self.id = id; self.title = title; self.enabled = enabled; self.checked = checked
        }
        static let line = Row("-", "")
    }

    public static func rows(_ p: Place) -> [Row] {
        var sections: [[Row]]
        switch p.kind {
        case "tab", "pinned", "favorite":
            var look: [Row] = []
            if !p.isPrivate {
                look.append(Row("changeIcon", "Change Icon…"))
                if p.customIcon { look.append(Row("siteIcon", "Use Site Icon")) }
                look.append(Row("rename", "Rename…"))
                if p.named { look.append(Row("pageTitle", "Use Page Title")) }
                if p.home {
                    look.append(Row("editPinnedURL", "Edit Pinned URL…"))
                    look.append(Row("replacePinnedURL", "Replace Pinned URL with Current", enabled: p.away))
                }
            }
            look.append(Row("mute", p.muted ? "Unmute" : "Mute"))
            if p.open, p.web, !p.isPrivate { look.append(Row("customize", "Customize Page…")) }
            var more = p.open && !p.isPrivate ? [Row("addSplit", "Add Split View")] : []
            more.append(Row("duplicate", "Duplicate"))
            more += moveTo(p)
            var end: [Row]
            switch p.kind {
            // The Mac's Remove Pin archives; beside Unpin Tab, which keeps the tab, it says so.
            case "pinned", "favorite": end = [Row("archive", "Archive Tab")]
            default:
                end = [Row("archive", p.isPrivate ? "Close Tab" : "Archive Tab"),
                       Row("archiveOthers", p.isPrivate ? "Close Other Tabs" : "Archive Other Tabs", enabled: p.others),
                       Row("archiveBelow", p.isPrivate ? "Close Tabs Below" : "Archive Tabs Below", enabled: p.below)]
            }
            sections = [[Row("copyLink", "Copy Link", enabled: p.web)], keep(p), look, more, end]
        case "picked":
            sections = picked(p)
        case "pane":
            sections = [[Row("separate", "Separate from Split View")] + (p.open ? [Row("expandPane", "Expand This Pane")] : []),
                        keep(p),
                        [Row("mute", p.muted ? "Unmute" : "Mute"), Row("copyLink", "Copy Link", enabled: p.web),
                         Row("copyMarkdown", "Copy link as Markdown", enabled: p.web)],
                        [Row("archive", "Archive Item")]]
        case "previewed":
            // A tab in a folder's preview (FolderPreviewAction.ContextMenuAction).
            sections = [[Row("copyLink", "Copy Link", enabled: p.web), Row("splitWithOpen", "Open in Split View"), Row("duplicate", "Duplicate")],
                        [Row("archive", "Archive")]]
        case "split":
            sections = [[Row("separateAll", "Separate All Tabs"),
                         Row("flip", p.vertical ? "Convert to Horizontal Split View" : "Convert to Vertical Split View")]
                            + (p.open && !p.isPrivate ? [Row("copySplit", "Copy Split as Markdown")] : []),
                        [Row("archive", "Archive Item")]]
        case "group":
            sections = [[Row("removeHeader", "Remove header")]]
        case "folder":
            sections = [FolderIcons.menu(current: p.icon) + [Row("rename", "Rename…"), Row("newFolderInside", "New Folder Inside")],
                        [Row("deleteFolder", "Delete Folder (archives tabs)")]]
        case "live":
            sections = [[Row("liveOpen", "Live Folder…"), Row("liveRefresh", "Refresh"), Row("rename", "Rename…")]]
        case "space":
            guard !p.isPrivate else { return [Row("newTab", "New Tab")] }
            var listed: [Row] = []
            if p.pinned {
                listed = [Row("collapsePinned", p.collapsed ? "Expand Pinned Tabs" : "Collapse Pinned Tabs"),
                          Row("resetSpaceTabs", "Reset All Pinned Tabs")]
            }
            if !p.folders.isEmpty {
                listed += [Row("collapseAllFolders", "Collapse All Folders"), Row("expandAllFolders", "Expand All Folders")]
            }
            sections = [[Row("editSpace", "Edit Space…"), Row("editTheme", "Edit Theme Color…")] + searchWith(p),
                        [Row("newTab", "New Tab"), Row("newFolder", "New Folder"), Row("newLiveFolder", "New Live Folder…")],
                        listed,
                        [Row("clearToday", "Clear Today", enabled: p.others)],
                        [Row("newSpace", "New Space…"), Row("manageSpaces", "Manage Spaces…"),
                         Row("deleteSpace", "Delete Space…", enabled: p.spaces.count > 1)],
                        [toggleToolbar(shown: p.toolbar)]]
        case "toolbar":
            // The Mac's menu on the toolbar's address; a split's toolbar never hides by itself.
            let hides = p.open && !p.inSplit ? [Row("autoHideToolbar", "Automatically Hide Toolbar", checked: p.hides)] : []
            // This menu takes the place of the field's own, so it edits the address too.
            let edits = p.field ? [Row("fieldCut", "Cut", enabled: p.selected), Row("fieldCopy", "Copy", enabled: p.selected),
                                   Row("fieldPaste", "Paste"), Row("pasteAndGo", "Paste and Go")] : []
            sections = [edits, [Row("copyURL", "Copy URL", enabled: p.web)], hides + [toggleToolbar(shown: p.open)]]
        default: return []
        }
        return Array(sections.filter { !$0.isEmpty }.joined(separator: [Row.line]))
    }

    private static func toggleToolbar(shown: Bool) -> Row {
        Row("toggleToolbar", shown ? "Hide Toolbar" : "Show Toolbar Above the Page")
    }

    /// Where the tab is kept: pinned, among the favorites, in a folder, and back on the page it was pinned on.
    private static func keep(_ p: Place) -> [Row] {
        guard p.pins, !p.isPrivate else { return [] }
        var rows = [Row("pin", p.kind == "pinned" ? "Unpin Tab" : "Pin Tab"),
                    Row("favorite", p.kind == "favorite" ? "Remove from Favorites" : "Add to Favorites")]
        if p.home { rows.append(Row("reset", "Reset Pinned Tab", enabled: p.away)) }
        // Its own folder is ticked.
        let folders = p.folders.filter { $0.count == 2 }
        rows.append(Row(">", "Move to Folder"))
        rows += folders.map { Row("toFolder:" + $0[0], $0[1].isEmpty ? "Untitled" : $0[1], checked: $0[0] == p.folder) }
        if !folders.isEmpty { rows.append(.line) }
        return rows + [Row("toNewFolder", "New Folder…"), Row("<", "")]
    }

    /// Search With ▸: the space's own engine, the settings' one first.
    private static func searchWith(_ p: Place) -> [Row] {
        let engines = [("", "Default Engine"), ("google", "Google"), ("duckduckgo", "DuckDuckGo"), ("bing", "Bing"), ("kagi", "Kagi")]
        return [Row(">", "Search With")] + engines.map { Row("spaceEngine:" + $0.0, $0.1, checked: $0.0 == p.engine) } + [Row("<", "")]
    }

    /// Several tabs picked with Ctrl- or Shift-click: PickedTabsMenu's rows, without the ones it always dims (Change Icon…,
    /// Archive Tabs Below) and Share, which the Mac's Argo leaves out too. A private window's tabs are only closed.
    private static func picked(_ p: Place) -> [[Row]] {
        // The shell doesn't follow which tabs play sound, so Mute stays lit, as on one tab.
        let picks = PickedTabsMenu.Picks(count: p.count, allMuted: p.muted, anySound: true, anyInSplit: p.inSplit,
                                         paneLimit: p.panes > 0 ? p.panes : PickedTabsMenu.maxPanes)
        return PickedTabsMenu.shown(for: picks).map { section in
            section.flatMap { id -> [Row] in
                let row = Row(id, PickedTabsMenu.title(id, for: picks), enabled: PickedTabsMenu.isEnabled(id, for: picks))
                switch id {
                case "copyLinks": return [Row(id, row.title, enabled: p.web)]
                case "mute", "duplicate": return [row]
                case "openInSplitView": return p.isPrivate ? [] : [row]
                case "newFolder":
                    guard !p.isPrivate else { return [] }
                    return (p.pins ? [Row("pin", p.pinned ? "Unpin Tabs" : "Pin Tabs")] : []) + [row]
                case "moveTo": return moveTo(p)
                case "archive": return [Row(id, p.isPrivate ? "Close Tabs" : row.title)]
                default: return []
                }
            }
        }
    }

    /// Move to ▸: every space, the tab's own ticked, then a new one. ">" opens a submenu and "<" ends it.
    private static func moveTo(_ p: Place) -> [Row] {
        let spaces = p.spaces.filter { $0.count == 2 }
        guard !p.isPrivate, p.web, !spaces.isEmpty else { return [] }
        return [Row(">", "Move to")]
            + spaces.map { Row("moveTo:" + $0[0], $0[1].isEmpty ? "Space" : $0[1], checked: $0[0] == p.space) }
            + [Row.line, Row("moveToNew", "New Space…"), Row("<", "")]
    }

    /// "id<TAB>title<TAB>flags" lines, flags "d" for dimmed and "c" for ticked.
    public static func lines(_ json: String) -> String {
        guard let place = try? JSONDecoder().decode(Place.self, from: Data(json.utf8)) else { return "" }
        return rows(place).map { row in
            let title = String(row.title.map { $0.isNewline || $0 == "\t" ? " " : $0 })
            return "\(row.id)\t\(title)\t\(row.enabled ? "" : "d")\(row.checked ? "c" : "")"
        }.joined(separator: "\n")
    }
}

/// Tabs picked in the sidebar with Ctrl- or Shift-click, which its menu and a drag then act on together (the Mac's
/// SidebarUIState.pick).
public enum SidebarPicks {
    /// What is picked once `id` was clicked, in the order of `rows` (the tabs listed, from the top). Ctrl picks a tab or lets
    /// it go; Shift (`range`) adds the run from `anchor`, the last one clicked. The open tab counts as picked at the start.
    public static func picking(_ id: String, range: Bool, rows: [String], picked: [String], open: String, anchor: String) -> [String] {
        var picks = Set(picked).intersection(rows)
        guard let place = rows.firstIndex(of: id) else { return rows.filter(picks.contains) }
        if picks.isEmpty, rows.contains(open) { picks = [open] }
        if range {
            let from = rows.firstIndex(of: anchor) ?? rows.firstIndex(of: open) ?? place
            picks.formUnion(rows[min(from, place)...max(from, place)])
        } else if picks.remove(id) == nil {
            picks.insert(id)
        }
        return rows.filter(picks.contains)
    }
}

/// Where a tab or folder dragged over the sidebar's rows would land (the Mac's SidebarListDrop): between two rows, or in
/// the folder whose middle it is over.
public enum SidebarRowDrop {
    /// A row on screen, from the top. `key`: "t<tab>", "f<folder>", "g<group>", "s<split>" or "d" for the line above Today.
    public struct Row: Equatable {
        public var key: String
        /// t tab, x a live folder's tab, f folder, l live folder, p a split's pane, s split, g group, d the line.
        public var kind: Character
        public var section: String
        public var parent: String   // its folder; a split's or group's first tab
        public var group: String
        public var depth: Int
        public var open: Bool
        public var top: Double, height: Double
        var bottom: Double { top + height }
        /// The tab or folder an insertion before this row goes before.
        var first: String { kind == "s" || kind == "g" ? parent : key }
    }

    public struct Landing: Equatable {
        public var section: String
        public var folder = ""
        public var group = ""
        public var before = ""      // "" for the end of the folder, group's neighbours or section
        public var line: Double     // where to draw it
        public var depth: Int
        public init(section: String, folder: String = "", group: String = "", before: String = "", line: Double, depth: Int) {
            self.section = section; self.folder = folder; self.group = group
            self.before = before; self.line = line; self.depth = depth
        }
    }

    public static func rows(_ text: String) -> [Row] {
        text.split(separator: "\n").compactMap { line in
            let f = line.split(separator: "\t", omittingEmptySubsequences: false).map(String.init)
            guard f.count == 9, let kind = f[1].first, let depth = Int(f[5]), let top = Double(f[7]), let height = Double(f[8]) else {
                return nil
            }
            return Row(key: f[0], kind: kind, section: f[2], parent: f[3], group: f[4], depth: depth, open: f[6] == "1",
                       top: top, height: height)
        }
    }

    /// nil where a drop would change nothing or isn't allowed.
    public static func landing(_ dragged: String, y: Double, rows: [Row]) -> Landing? {
        guard let from = rows.firstIndex(where: { $0.key == dragged }), "tf".contains(rows[from].kind), !rows.isEmpty else { return nil }
        let folder = rows[from].kind == "f"
        // The row under the pointer, or the nearest one.
        var at = rows.lastIndex { $0.top <= y } ?? 0
        var lower = y >= rows[at].top + rows[at].height / 2
        if rows[at].kind == "p" {
            // A split takes a drop above or below it, never among its panes.
            let last = rows[at...].prefix { $0.kind == "p" }.count + at - 1
            guard let split = rows[..<at].lastIndex(where: { $0.kind == "s" }) else { return nil }
            let middle = (rows[split].top + rows[last].bottom) / 2
            (at, lower) = (split, y >= middle)
        }
        if rows[at].kind == "x" {
            guard let live = rows[..<at].lastIndex(where: { $0.kind == "l" }) else { return nil }
            (at, lower) = (live, true)
        }
        let row = rows[at]
        // Neither onto itself nor into what it holds.
        if at == from { return nil }
        if folder, at > from, !rows[(from + 1)...at].contains(where: { $0.depth <= rows[from].depth }) { return nil }

        var landing: Landing
        switch row.kind {
        case "d":
            guard at > 0 else { return nil }
            landing = Landing(section: rows[at - 1].section, line: row.top, depth: 0)
        case "f" where y > row.top + row.height / 4 && y < row.bottom - row.height / 4:
            landing = Landing(section: row.section, folder: String(row.key.dropFirst()), line: row.bottom, depth: row.depth + 1)
            if rows[from].parent == landing.folder { return nil }
        case "f" where lower && row.open:
            let next = at + 1 < rows.count ? rows[at + 1] : nil
            let id = String(row.key.dropFirst())
            landing = Landing(section: row.section, folder: id, before: next?.parent == id && next?.section == row.section ? next!.key : "",
                              line: row.bottom, depth: row.depth + 1)
        case "g" where lower && row.open:
            landing = Landing(section: "today", group: String(row.key.dropFirst()), before: row.parent, line: row.bottom, depth: 1)
        default:
            let inFolder = row.kind == "s" || row.kind == "g" ? "" : row.parent
            landing = Landing(section: row.section, folder: inFolder, group: row.kind == "g" ? "" : row.group,
                              before: lower ? "" : row.first, line: lower ? row.bottom : row.top, depth: row.depth)
            if lower {
                // The next row at its level, past what it holds.
                var next = at + 1
                while next < rows.count, rows[next].kind != "d", rows[next].depth > row.depth { next += 1 }
                landing.line = rows[next - 1].bottom
                if next < rows.count, rows[next].section == row.section, rows[next].kind != "d",
                   row.section == "today" || rows[next].parent == inFolder {
                    landing.before = rows[next].first
                }
            }
        }
        if folder, landing.section == "today" { return nil }
        // Where it already is.
        let own = rows[from]
        if landing.before == dragged { return nil }
        if own.section == landing.section, own.group == landing.group, own.section == "today" || own.parent == landing.folder {
            var next = from + 1
            while next < rows.count, rows[next].kind != "d", rows[next].depth > own.depth { next += 1 }
            let after = next < rows.count && rows[next].section == own.section && rows[next].kind != "d"
                && (own.section == "today" || rows[next].parent == own.parent) ? rows[next].first : ""
            if after == landing.before { return nil }
        }
        return landing
    }
}

/// A drag of the sidebar's edge (the Mac's SidebarResize), one at a time.
final class SidebarEdge: @unchecked Sendable {
    static let shared = SidebarEdge()
    private let lock = NSLock()
    private var drag = SidebarResize(startWidth: SidebarResize.snapWidth)

    func begin(_ width: Double) { lock.withLock { drag = SidebarResize(startWidth: width) } }
    /// The width, 0 while the sidebar is hidden.
    func move(_ translation: Double, speed: Double) -> Double {
        lock.withLock {
            if case .width(let width) = drag.update(translation: translation, speed: speed) { return width }
            return 0
        }
    }
}

/// windows.json's sidebarWidth. Windows draws a sidebar nobody resized at 248, so a width the Mac opens with counts as none.
public enum KeptSidebarWidth {
    public static func read(_ json: String?) -> Double {
        guard let json, let object = try? JSONSerialization.jsonObject(with: Data(json.utf8)) as? [String: Any],
              let width = (object["sidebarWidth"] as? NSNumber)?.doubleValue,
              width != WindowPrefs.defaultSidebarWidth, width != WindowPrefs.previousDefaultSidebarWidth else { return 0 }
        return SidebarWidth.clamped(width)
    }

    public static func setting(_ width: Double, in json: String?) -> String {
        var object: [String: Any] = [:]
        if let json, let read = try? JSONSerialization.jsonObject(with: Data(json.utf8)) as? [String: Any] { object = read }
        let kept = SidebarWidth.clamped(width)
        // One of the Mac's own widths, dragged to here: a point over, so it's still a width that was chosen.
        object["sidebarWidth"] = kept == WindowPrefs.defaultSidebarWidth || kept == WindowPrefs.previousDefaultSidebarWidth ? kept + 1 : kept
        object["sidebarWidthStyle"] = 1
        guard let data = try? JSONSerialization.data(withJSONObject: object, options: [.prettyPrinted, .sortedKeys]) else {
            return json ?? "{}"
        }
        return String(decoding: data, as: UTF8.self)
    }
}

/// The menu for what was right-clicked in the sidebar (ABI 101), as SidebarMenu.lines.
@_cdecl("argo_core_sidebar_menu")
public func argo_core_sidebar_menu(_ place: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(SidebarMenu.lines(string(place)))
}

/// Where a drag lands: "section, folder, group, before, line, depth" by tabs, or "". `rows`: a line for each on screen,
/// "key, kind, section, parent, group, depth, open, top, height" by tabs.
@_cdecl("argo_core_sidebar_drop")
public func argo_core_sidebar_drop(_ rows: UnsafePointer<CChar>?, _ dragged: UnsafePointer<CChar>?, _ y: Double) -> UnsafeMutablePointer<CChar> {
    guard let l = SidebarRowDrop.landing(string(dragged), y: y, rows: SidebarRowDrop.rows(string(rows))) else { return returned("") }
    return returned("\(l.section)\t\(l.folder)\t\(l.group)\t\(l.before)\t\(Int(l.line.rounded()))\t\(l.depth)")
}

@_cdecl("argo_core_sidebar_resize_begin")
public func argo_core_sidebar_resize_begin(_ width: Double) { SidebarEdge.shared.begin(width) }

/// The width for a drag `translation` from its start at `speed` points a second; 0 hides the sidebar.
@_cdecl("argo_core_sidebar_resize_move")
public func argo_core_sidebar_resize_move(_ translation: Double, _ speed: Double) -> Double {
    SidebarEdge.shared.move(translation, speed: speed)
}

/// The width windows.json keeps, 0 for none.
@_cdecl("argo_core_windows_sidebar_width")
public func argo_core_windows_sidebar_width(_ json: UnsafePointer<CChar>?) -> Double {
    KeptSidebarWidth.read(json.map { String(cString: $0) })
}

@_cdecl("argo_core_windows_set_sidebar_width")
public func argo_core_windows_set_sidebar_width(_ json: UnsafePointer<CChar>?, _ width: Double) -> UnsafeMutablePointer<CChar> {
    returned(KeptSidebarWidth.setting(width, in: json.map { String(cString: $0) }))
}

/// `rows` and `picked`: tab ids, one a line. The picked ones after a click on `id`, one a line (ABI 103).
@_cdecl("argo_core_sidebar_pick")
public func argo_core_sidebar_pick(_ id: UnsafePointer<CChar>?, _ range: Int32, _ rows: UnsafePointer<CChar>?,
                                   _ picked: UnsafePointer<CChar>?, _ open: UnsafePointer<CChar>?,
                                   _ anchor: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(SidebarPicks.picking(string(id), range: range != 0, rows: textLines(rows), picked: textLines(picked),
                                  open: string(open), anchor: string(anchor)).joined(separator: "\n"))
}
