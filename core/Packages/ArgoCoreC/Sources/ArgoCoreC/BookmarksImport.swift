import ArgoCore
import Foundation

/// Import Bookmarks…: another browser's bookmarks come over as the Mac's import brings a Chromium browser's
/// (Sources/Argo/Services/Import/ChromiumImporter.swift and Importers.swift): each of its profiles becomes a new space
/// named for the browser ("Chrome", or "Chrome · Work" when it has more than one profile; a taken name gets a number,
/// "Chrome 2"), its bookmarks bar as the space's pinned tabs and folders, and its other and synced bookmarks in an "Other
/// Bookmarks" folder after them. Folders come over closed, and a bookmark keeps its name as the tab's own. A blank or
/// new tab page and a blob: are left out (ImportedAddress), as is a folder left empty. The profile's last session's
/// open tabs come over in the space's Today, as the Mac's ChromiumImporter.openTabs reads them.
/// Windows reads the Chromium browsers there are on Windows, Firefox (FirefoxImport), Arc
/// (ArcImport) and Zen (ZenImport); the Mac's favicons, passwords and the other browsers' formats aren't on Windows yet.
public enum BookmarksImport {
    /// A browser to import from: its name and its "User Data" folder (Opera keeps its one profile in the folder itself).
    public struct Source: Equatable, Sendable {
        public var name: String
        public var folder: String
        public var kind = "chromium"  // or "firefox", "zen", or "arc", whose folder's name goes on after a "*"
    }

    /// The browsers Windows looks for, in the Mac's order, under %LOCALAPPDATA% and (Opera) %APPDATA%.
    public static func sources(localAppData: String, appData: String) -> [Source] {
        func under(_ root: String, _ path: String) -> String {
            root.isEmpty ? "" : root + (root.hasSuffix("\\") || root.hasSuffix("/") ? "" : "\\") + path
        }
        return [
            Source(name: "Arc", folder: under(localAppData, "Packages\\TheBrowserCompany.Arc_*\\LocalCache\\Local\\Arc"), kind: "arc"),
            Source(name: "Chrome", folder: under(localAppData, "Google\\Chrome\\User Data")),
            Source(name: "Brave", folder: under(localAppData, "BraveSoftware\\Brave-Browser\\User Data")),
            Source(name: "Edge", folder: under(localAppData, "Microsoft\\Edge\\User Data")),
            Source(name: "Opera", folder: under(appData, "Opera Software\\Opera Stable")),
            Source(name: "Opera GX", folder: under(appData, "Opera Software\\Opera GX Stable")),
            Source(name: "Vivaldi", folder: under(localAppData, "Vivaldi\\User Data")),
            Source(name: "Chromium", folder: under(localAppData, "Chromium\\User Data")),
            Source(name: "Firefox", folder: under(appData, "Mozilla\\Firefox"), kind: "firefox"),
            Source(name: "Zen", folder: under(appData, "zen"), kind: "zen"),
        ].filter { !$0.folder.isEmpty }
    }

    /// Whether a folder under "User Data" is a profile: Chrome's "Default" and "Profile <n>".
    public static func isProfileFolder(_ name: String) -> Bool {
        name == "Default" || name.hasPrefix("Profile ")
    }

    /// The profile folders in the order the Mac lists them: Default first, then by name as Finder sorts ("Profile 2"
    /// before "Profile 10").
    public static func ordered(_ folders: [String]) -> [String] {
        folders.filter(isProfileFolder).sorted {
            if $0 == "Default" || $1 == "Default" { return $0 == "Default" && $1 != "Default" }
            return $0.compare($1, options: [.numeric, .caseInsensitive]) == .orderedAscending
        }
    }

    /// Local State's profile.info_cache: the name the browser shows for each profile folder.
    public static func profileNames(localState: String?) -> [String: String] {
        guard let localState, let root = try? JSONSerialization.jsonObject(with: Data(localState.utf8)) as? [String: Any],
              let cache = (root["profile"] as? [String: Any])?["info_cache"] as? [String: Any] else { return [:] }
        return cache.compactMapValues { ($0 as? [String: Any])?["name"] as? String }
    }

    /// The space's name for a profile: the browser's, with the profile's when there are several.
    public static func spaceTitle(browser: String, profile: String, profiles: Int) -> String {
        profiles <= 1 ? browser : "\(browser) · \(profile)"
    }

    /// A bookmark, or a folder of them.
    public struct Item: Equatable, Sendable {
        public var name: String
        public var url: String?
        public var children: [Item] = []
        public var created: Date?
        /// The page's own title, for a bookmark without a name.
        public var page = ""

        public var count: Int { url != nil ? 1 : children.reduce(0) { $0 + $1.count } }
    }

    /// Chromium's microseconds since 1601 as a date.
    static func date(_ micros: String?) -> Date? {
        guard let micros, let value = Int64(micros), value > 0 else { return nil }
        return Date(timeIntervalSince1970: Double(value) / 1_000_000 - 11_644_473_600)
    }

    /// A Bookmarks file's bar and other bookmarks (the other and synced roots together); nothing for one that isn't.
    public static func bookmarks(_ json: String?) -> (bar: [Item], other: [Item]) {
        guard let json, let root = try? JSONSerialization.jsonObject(with: Data(json.utf8)) as? [String: Any],
              let roots = root["roots"] as? [String: Any] else { return ([], []) }
        func convert(_ node: [String: Any]) -> Item? {
            let name = node["name"] as? String ?? ""
            let created = date(node["date_added"] as? String)
            if node["type"] as? String == "url", let url = node["url"] as? String, ImportedAddress.keeps(url) {
                return Item(name: name, url: url, created: created)
            }
            if node["type"] as? String == "folder" {
                let children = (node["children"] as? [[String: Any]] ?? []).compactMap(convert)
                return children.isEmpty ? nil : Item(name: name, url: nil, children: children, created: created)
            }
            return nil
        }
        func children(_ key: String) -> [Item] {
            ((roots[key] as? [String: Any])?["children"] as? [[String: Any]] ?? []).compactMap(convert)
        }
        return (children("bookmark_bar"), children("other") + children("synced"))
    }

    /// The tabs of a profile's last session (the newest Sessions/Session_* file, or an older Chromium's "Current
    /// Session"), in window and tab order, as the Mac's ChromiumImporter.parseSession reads it: commands are `uint16
    /// size, uint8 id, payload` (session_service_commands.cc); a closed tab or window is left out, and so is a page
    /// ImportedAddress doesn't keep. Each tab's shown page is its selected navigation, else its newest. Nothing for a
    /// file that isn't a session, or an encrypted one (versions 2 and 4).
    public static func openTabs(_ data: [UInt8]) -> [Item] {
        let b = data
        guard b.count > 8, b[0] == 0x53, b[1] == 0x4E, b[2] == 0x53, b[3] == 0x53 else { return [] }
        func le32(_ i: Int) -> Int32 {
            Int32(bitPattern: UInt32(b[i]) | UInt32(b[i + 1]) << 8 | UInt32(b[i + 2]) << 16 | UInt32(b[i + 3]) << 24)
        }
        let version = le32(4)
        guard version == 1 || version == 3 else { return [] }
        struct Tab { var window: Int32 = 0; var index: Int32 = 0; var selected: Int32 = -1; var navs: [Int32: (String, String)] = [:] }
        var tabs: [Int32: Tab] = [:]
        var closedTabs = Set<Int32>()
        var closedWindows = Set<Int32>()
        var p = 8
        while p + 3 <= b.count {
            let size = Int(UInt16(b[p]) | UInt16(b[p + 1]) << 8)
            guard size >= 1, p + 2 + size <= b.count else { break }
            let id = b[p + 2]
            let body = p + 3  // the payload, size - 1 bytes
            let length = size - 1
            p += 2 + size
            switch id {
            case 0 where length >= 8:  // SetTabWindow {window, tab}
                tabs[le32(body + 4), default: Tab()].window = le32(body)
            case 2 where length >= 8:  // SetTabIndexInWindow {tab, index}
                tabs[le32(body), default: Tab()].index = le32(body + 4)
            case 6:  // UpdateTabNavigation: a base::Pickle (uint32 payload size, then 4-byte aligned fields)
                var r = body + 4
                let end = body + length
                func int32() -> Int32? {
                    guard r + 4 <= end else { return nil }
                    defer { r += 4 }
                    return le32(r)
                }
                func utf8() -> String? {
                    guard let n = int32(), n >= 0, r + Int(n) <= end else { return nil }
                    defer { r += (Int(n) + 3) & ~3 }
                    return String(decoding: b[r..<(r + Int(n))], as: UTF8.self)
                }
                func utf16() -> String? {
                    guard let n = int32(), n >= 0, r + Int(n) * 2 <= end else { return nil }
                    let units = stride(from: r, to: r + Int(n) * 2, by: 2).map { UInt16(b[$0]) | UInt16(b[$0 + 1]) << 8 }
                    r += (Int(n) * 2 + 3) & ~3
                    return String(decoding: units, as: UTF16.self)
                }
                guard length >= 4, let tab = int32(), let index = int32(), let url = utf8() else { continue }
                tabs[tab, default: Tab()].navs[index] = (url, utf16() ?? "")
            case 7 where length >= 8:  // SetSelectedNavigationIndex {tab, index}
                tabs[le32(body), default: Tab()].selected = le32(body + 4)
            case 16 where length >= 4:  // TabClosed
                closedTabs.insert(le32(body))
            case 17 where length >= 4:  // WindowClosed
                closedWindows.insert(le32(body))
            default: break
            }
        }
        return tabs.filter { !closedTabs.contains($0.key) && !closedWindows.contains($0.value.window) }
            .sorted { ($0.value.window, $0.value.index, $0.key) < ($1.value.window, $1.value.index, $1.key) }
            .compactMap { _, t -> Item? in
                guard let nav = t.navs[t.selected] ?? t.navs.max(by: { $0.key < $1.key })?.value,
                      ImportedAddress.keeps(nav.0) else { return nil }
                return Item(name: nav.1, url: nav.0)
            }
    }

    /// The document with a new space named `title` (numbered when the name is taken) holding the bookmarks of the
    /// profile's Bookmarks and AccountBookmarks files and the open tabs of its last session (`session`, nil for none),
    /// with how many bookmarks and open tabs came over; nil when it holds neither.
    public static func adding(title: String, files: [String?], session: [UInt8]? = nil, to document: SidebarDocument,
                              now: Date = Date()) -> (document: SidebarDocument, space: UUID, count: Int, tabs: Int)? {
        var bar: [Item] = []
        var other: [Item] = []
        for file in files {
            let read = bookmarks(file)
            bar += read.bar
            other += read.other
        }
        var pinned = bar
        if !other.isEmpty { pinned.append(Item(name: "Other Bookmarks", url: nil, children: other)) }
        return adding(title: title, emoji: "🌐", pinned: pinned, open: session.map(openTabs) ?? [], to: document, now: now)
    }

    /// The same with the pinned tabs and open tabs already read, and `favorites` for the space's own. `empty`: a space
    /// holding nothing comes over too.
    static func adding(title: String, emoji: String, favorites: [Item] = [], pinned: [Item], open: [Item], empty: Bool = false,
                       to document: SidebarDocument, now: Date) -> (document: SidebarDocument, space: UUID, count: Int, tabs: Int)? {
        guard empty || !favorites.isEmpty || !pinned.isEmpty || !open.isEmpty else { return nil }

        let made = Spaces.adding(to: document, now: now)
        var document = made.document
        guard let s = document.spaces.firstIndex(where: { $0.id == made.id }) else { return nil }
        let taken = Set(document.spaces.filter { $0.id != made.id }.map { $0.title.lowercased() })
        var name = title
        var n = 2
        while taken.contains(name.lowercased()) {
            name = "\(title) \(n)"
            n += 1
        }
        document.spaces[s].title = name
        document.spaces[s].emoji = emoji
        var count = 0
        func insert(_ items: [Item], into parent: UUID) {
            var seen = Set<String>()  // one tab for an address in a folder, as the Mac's existingURLs
            var children: [UUID] = []
            for item in items {
                if let url = item.url {
                    guard seen.insert(url).inserted else { continue }
                    var tab = SidebarItem.tab(url, title: item.name.isEmpty ? item.page : item.name, parent: parent)
                    tab.title = item.name.isEmpty ? nil : item.name
                    tab.createdAt = item.created ?? now
                    if case .tab(var data) = tab.data {
                        data.makeCurrentPageHome()
                        data.timeLastActiveAt = item.created ?? now
                        tab.data = .tab(data)
                    }
                    document.items.append(tab)
                    children.append(tab.id)
                    count += 1
                } else if let existing = children.first(where: { id in
                    document.items.first { $0.id == id }.map { $0.isFolder && ($0.title ?? "") == item.name } ?? false
                }) {
                    // A folder name twice in one place: one folder, as the Mac reuses it.
                    insertMore(item.children, into: existing)
                } else {
                    var folder = SidebarItem.folder(item.name, parent: parent)
                    folder.createdAt = item.created ?? now
                    document.items.append(folder)
                    children.append(folder.id)
                    insert(item.children, into: folder.id)
                }
            }
            if let p = document.items.firstIndex(where: { $0.id == parent }) { document.items[p].children += children }
        }
        func insertMore(_ items: [Item], into folder: UUID) {
            let had = Set(document.items.filter { $0.parentID == folder }.compactMap { $0.tab?.url })
            insert(items.filter { $0.url.map { !had.contains($0) } ?? true }, into: folder)
        }
        insert(favorites, into: document.spaces[s].favoritesContainerID)
        insert(pinned, into: document.spaces[s].pinnedContainerID)
        // The open tabs, in Today: the page's own title, and alive from now, so auto-archive counts from the import
        // (the Mac's insert with pinned false).
        var seen = Set<String>()
        var today: [UUID] = []
        for item in open {
            guard let url = item.url, seen.insert(url).inserted else { continue }
            var tab = SidebarItem.tab(url, title: item.name, parent: document.spaces[s].todayContainerID)
            tab.createdAt = now
            if case .tab(var data) = tab.data {
                data.timeLastActiveAt = now
                tab.data = .tab(data)
            }
            document.items.append(tab)
            today.append(tab.id)
        }
        if let t = document.items.firstIndex(where: { $0.id == document.spaces[s].todayContainerID }) {
            document.items[t].children += today
        }
        return (document, made.id, count, today.count)
    }
}

/// A space of a browser that has spaces of its own (ArcImport, ZenImport).
struct ImportedSpace {
    var title: String
    var icon: SpaceIcon
    var theme: SpaceTheme?
    /// The name of the profile it was on, nil for Default.
    var profile: String?
    var favorites: [BookmarksImport.Item] = [], pinned: [BookmarksImport.Item] = [], today: [BookmarksImport.Item] = []

    /// The document with `spaces` after its own, in their order; nil when they hold no tabs. `count`: the favorites, pinned
    /// tabs and those in folders; `tabs`: the ones in Today.
    static func adding(_ spaces: [ImportedSpace], to document: SidebarDocument, now: Date)
        -> (document: SidebarDocument, count: Int, tabs: Int)? {
        var out = (document: document, count: 0, tabs: 0)
        for space in spaces {
            guard let added = BookmarksImport.adding(title: Space.limitedTitle(space.title), emoji: "", favorites: space.favorites,
                                                     pinned: space.pinned, open: space.today, empty: true, to: out.document,
                                                     now: now) else { continue }
            out = (added.document, out.count + added.count, out.tabs + added.tabs)
            if let i = out.document.spaces.firstIndex(where: { $0.id == added.space }) {
                out.document.spaces[i].icon = space.icon
                if let theme = space.theme { out.document.spaces[i].theme = theme }
                // One of Argo's of the same name, as an import before this may have made, else a new one.
                if let name = space.profile.flatMap(ProfileNames.cleaned) {
                    let known = out.document.profiles ?? []
                    let profile = known.first { $0.name == name } ?? BrowserProfile(id: UUID(), name: name)
                    if !known.contains(profile) { out.document.profiles = known + [profile] }
                    out.document.spaces[i].profileID = profile.id
                }
            }
        }
        return out.count + out.tabs > 0 ? out : nil
    }
}

/// Import Bookmarks… (ABI 38, the kind ABI 107): the browsers to look in, as "name\tfolder\tkind" lines, for %LOCALAPPDATA% and %APPDATA%.
@_cdecl("argo_core_import_sources")
public func argo_core_import_sources(_ localAppData: UnsafePointer<CChar>?, _ appData: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(BookmarksImport.sources(localAppData: string(localAppData), appData: string(appData))
        .map { "\($0.name)\t\($0.folder)\t\($0.kind)" }.joined(separator: "\n"))
}

/// The profiles to import of a "User Data" folder: its folder names (one a line) and Local State's text (NULL: none), as
/// "folder\tspace title" lines in the Mac's order.
@_cdecl("argo_core_import_profiles")
public func argo_core_import_profiles(_ browser: UnsafePointer<CChar>?, _ folders: UnsafePointer<CChar>?,
                                      _ localState: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let names = BookmarksImport.profileNames(localState: localState.map { String(cString: $0) })
    let ordered = BookmarksImport.ordered(string(folders).split(whereSeparator: { $0 == "\n" }).map(String.init))
    return returned(ordered.map { folder in
        let shown = names[folder] ?? (folder == "Default" ? "Default" : folder)
        return "\(folder)\t\(BookmarksImport.spaceTitle(browser: string(browser), profile: shown, profiles: ordered.count))"
    }.joined(separator: "\n"))
}

/// Import Browser Data (ABI 66): sidebar.json's text with a new space `title` holding the bookmarks of a profile's
/// Bookmarks and AccountBookmarks (either NULL: none) and the open tabs of its last session (`session`, `length` bytes;
/// NULL: none); `count` gets how many bookmarks came over and `tabs` how many open tabs. Empty text when neither did.
@_cdecl("argo_core_import_profile")
public func argo_core_import_profile(_ json: UnsafePointer<CChar>?, _ title: UnsafePointer<CChar>?,
                                     _ local: UnsafePointer<CChar>?, _ account: UnsafePointer<CChar>?,
                                     _ session: UnsafePointer<UInt8>?, _ length: Int32,
                                     _ count: UnsafeMutablePointer<Int32>?,
                                     _ tabs: UnsafeMutablePointer<Int32>?) -> UnsafeMutablePointer<CChar> {
    let bytes = session.map { Array(UnsafeBufferPointer(start: $0, count: Int(max(0, length)))) }
    guard let added = BookmarksImport.adding(title: string(title), files: [local.map { String(cString: $0) },
                                                                            account.map { String(cString: $0) }],
                                             session: bytes, to: document(json)) else {
        count?.pointee = 0
        tabs?.pointee = 0
        return returned("")
    }
    count?.pointee = Int32(added.count)
    tabs?.pointee = Int32(added.tabs)
    return encoded(added.document)
}

/// sidebar.json's text with a new space `title` holding the bookmarks of a profile's Bookmarks and AccountBookmarks
/// (either NULL: none); `count` gets how many came over. Empty text when none did.
@_cdecl("argo_core_import_bookmarks")
public func argo_core_import_bookmarks(_ json: UnsafePointer<CChar>?, _ title: UnsafePointer<CChar>?,
                                       _ local: UnsafePointer<CChar>?, _ account: UnsafePointer<CChar>?,
                                       _ count: UnsafeMutablePointer<Int32>?) -> UnsafeMutablePointer<CChar> {
    guard let added = BookmarksImport.adding(title: string(title), files: [local.map { String(cString: $0) },
                                                                            account.map { String(cString: $0) }],
                                             to: document(json)) else {
        count?.pointee = 0
        return returned("")
    }
    count?.pointee = Int32(added.count)
    return encoded(added.document)
}
