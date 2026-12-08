import ArgoCore
import Foundation

/// Import Bookmarks…: another browser's bookmarks come over as the Mac's import brings a Chromium browser's
/// (Sources/Argo/Services/Import/ChromiumImporter.swift and Importers.swift): each of its profiles becomes a new space
/// named for the browser ("Chrome", or "Chrome · Work" when it has more than one profile; a taken name gets a number,
/// "Chrome 2"), its bookmarks bar as the space's pinned tabs and folders, and its other and synced bookmarks in an "Other
/// Bookmarks" folder after them. Folders come over closed, and a bookmark keeps its name as the tab's own. A blank or
/// new tab page and a blob: are left out (ImportedAddress), as is a folder left empty.
/// Windows reads the Chromium browsers there are on Windows; the Mac's open tabs, favicons, passwords and the other
/// browsers' formats aren't on Windows yet.
public enum BookmarksImport {
    /// A browser to import from: its name and its "User Data" folder (Opera keeps its one profile in the folder itself).
    public struct Source: Equatable, Sendable {
        public var name: String
        public var folder: String
    }

    /// The browsers Windows looks for, in the Mac's order, under %LOCALAPPDATA% and (Opera) %APPDATA%.
    public static func sources(localAppData: String, appData: String) -> [Source] {
        func under(_ root: String, _ path: String) -> String {
            root.isEmpty ? "" : root + (root.hasSuffix("\\") || root.hasSuffix("/") ? "" : "\\") + path
        }
        return [
            Source(name: "Chrome", folder: under(localAppData, "Google\\Chrome\\User Data")),
            Source(name: "Brave", folder: under(localAppData, "BraveSoftware\\Brave-Browser\\User Data")),
            Source(name: "Edge", folder: under(localAppData, "Microsoft\\Edge\\User Data")),
            Source(name: "Opera", folder: under(appData, "Opera Software\\Opera Stable")),
            Source(name: "Opera GX", folder: under(appData, "Opera Software\\Opera GX Stable")),
            Source(name: "Vivaldi", folder: under(localAppData, "Vivaldi\\User Data")),
            Source(name: "Chromium", folder: under(localAppData, "Chromium\\User Data")),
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

    /// The document with a new space named `title` (numbered when the name is taken) holding the bookmarks of the
    /// profile's Bookmarks and AccountBookmarks files, and how many bookmarks came over; nil when they hold none.
    public static func adding(title: String, files: [String?], to document: SidebarDocument, now: Date = Date())
        -> (document: SidebarDocument, space: UUID, count: Int)? {
        var bar: [Item] = []
        var other: [Item] = []
        for file in files {
            let read = bookmarks(file)
            bar += read.bar
            other += read.other
        }
        var pinned = bar
        if !other.isEmpty { pinned.append(Item(name: "Other Bookmarks", url: nil, children: other)) }
        guard !pinned.isEmpty else { return nil }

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
        document.spaces[s].emoji = "🌐"
        var count = 0
        func insert(_ items: [Item], into parent: UUID) {
            var seen = Set<String>()  // one tab for an address in a folder, as the Mac's existingURLs
            var children: [UUID] = []
            for item in items {
                if let url = item.url {
                    guard seen.insert(url).inserted else { continue }
                    var tab = SidebarItem.tab(url, title: item.name, parent: parent)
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
        insert(pinned, into: document.spaces[s].pinnedContainerID)
        return (document, made.id, count)
    }
}

/// Import Bookmarks… (ABI 38): the browsers to look in, as "name\tfolder" lines, for %LOCALAPPDATA% and %APPDATA%.
@_cdecl("argo_core_import_sources")
public func argo_core_import_sources(_ localAppData: UnsafePointer<CChar>?, _ appData: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(BookmarksImport.sources(localAppData: string(localAppData), appData: string(appData))
        .map { "\($0.name)\t\($0.folder)" }.joined(separator: "\n"))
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
