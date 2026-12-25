import ArgoCore
import Foundation

/// Firefox's bookmarks and open tabs, and the sites visited most in a browser imported from, as the Mac reads them
/// (Sources/Argo/Services/Import/FirefoxImporter.swift and ChromiumImporter.topSites). The shell copies the databases and
/// asks them; the rows come here as text: fields between U+001F, rows between U+001E.
public enum FirefoxImport {
    static func rows(_ text: String) -> [[String]] {
        text.split(separator: "\u{1E}").map { $0.split(separator: "\u{1F}", omittingEmptySubsequences: false).map(String.init) }
    }

    /// Where the default profile may be, best first: profiles.ini's [Install…] Default, else the [Profile…] with
    /// Default=1, else the others in turn. `relative`: to the folder profiles.ini is in.
    public static func profiles(ini: String) -> [(path: String, relative: Bool)] {
        var sections: [(name: String, values: [String: String])] = []
        for raw in ini.split(whereSeparator: \.isNewline) {
            let line = raw.trimmingCharacters(in: .whitespaces)
            if line.hasPrefix("[") {
                sections.append((String(line.dropFirst().dropLast()), [:]))
            } else if let equals = line.firstIndex(of: "="), !sections.isEmpty {
                sections[sections.count - 1].values[String(line[..<equals])] = String(line[line.index(after: equals)...])
            }
        }
        func absolute(_ path: String) -> Bool { path.hasPrefix("/") || path.hasPrefix("\\") || path.dropFirst().hasPrefix(":") }
        var found: [(path: String, relative: Bool)] = []
        if let path = sections.first(where: { $0.name.hasPrefix("Install") })?.values["Default"] { found.append((path, !absolute(path))) }
        let listed = sections.filter { $0.name.hasPrefix("Profile") }
        for section in listed.filter({ $0.values["Default"] == "1" }) + listed.filter({ $0.values["Default"] != "1" }) {
            if let path = section.values["Path"] { found.append((path, section.values["IsRelative"] != "0")) }
        }
        return found
    }

    /// places.sqlite's bookmarks (id, type, parent, title, guid, dateAdded, url, the page's title): the toolbar's, then the
    /// menu's and the unsorted ones as folders. An empty folder and a page Argo doesn't keep are left out.
    public static func bookmarks(_ text: String) -> [BookmarksImport.Item] {
        typealias Item = BookmarksImport.Item
        var children: [String: [[String]]] = [:]
        var ids: [String: String] = [:]
        for row in rows(text) where row.count >= 8 {
            ids[row[4]] = row[0]
            children[row[2], default: []].append(row)
        }
        /// `within`: the folders it is in, which a damaged file could list inside themselves.
        func convert(_ row: [String], _ within: Set<String>) -> Item? {
            let created = Double(row[5]).map { Date(timeIntervalSince1970: $0 / 1_000_000) }  // µs since 1970
            switch row[1] {
            case "1":
                guard ImportedAddress.keeps(row[6]) else { return nil }
                return Item(name: row[3], url: row[6], created: created, page: row[7])
            case "2" where !within.contains(row[0]):
                let kids = (children[row[0]] ?? []).compactMap { convert($0, within.union([row[0]])) }
                return kids.isEmpty ? nil : Item(name: row[3], url: nil, children: kids, created: created)
            default: return nil
            }
        }
        func items(_ guid: String) -> [Item] { ids[guid].map { (children[$0] ?? []).compactMap { convert($0, []) } } ?? [] }
        return items("toolbar_____") + [("menu________", "Bookmarks Menu"), ("unfiled_____", "Other Bookmarks")].compactMap { guid, name in
            let kids = items(guid)
            return kids.isEmpty ? nil : Item(name: name, url: nil, children: kids)
        }
    }

    /// The open tabs of a session store (.jsonlz4), each on the page it shows.
    public static func openTabs(_ data: [UInt8]) -> [BookmarksImport.Item] {
        guard let json = mozLz4(data), let root = try? JSONSerialization.jsonObject(with: Data(json)) as? [String: Any] else { return [] }
        return (root["windows"] as? [[String: Any]] ?? []).flatMap { $0["tabs"] as? [[String: Any]] ?? [] }.compactMap { tab in
            guard let entries = tab["entries"] as? [[String: Any]], !entries.isEmpty else { return nil }
            let shown = entries[min(max((tab["index"] as? Int ?? entries.count) - 1, 0), entries.count - 1)]
            guard let url = shown["url"] as? String, ImportedAddress.keeps(url) else { return nil }
            return BookmarksImport.Item(name: shown["title"] as? String ?? "", url: url)
        }
    }

    /// "mozLz40\0", the size as a uint32, then one raw LZ4 block; nil for anything else or a damaged one.
    static func mozLz4(_ data: [UInt8]) -> [UInt8]? {
        guard data.count > 12, data.starts(with: Array("mozLz40\0".utf8)) else { return nil }
        let size = (0..<4).reduce(0) { $0 | Int(data[8 + $1]) << (8 * $1) }
        guard size > 0, size < 512 << 20 else { return nil }
        var out: [UInt8] = []
        out.reserveCapacity(min(size, data.count * 8))
        var p = 12
        /// A length of 15 goes on in the bytes after it, up to one that isn't 255.
        func length(_ short: Int) -> Int? {
            var length = short
            guard short == 15 else { return length }
            while p < data.count {
                let more = Int(data[p])
                p += 1
                length += more
                if more != 255 { return length }
            }
            return nil
        }
        while p < data.count {
            let token = Int(data[p])
            p += 1
            guard let literals = length(token >> 4), p + literals <= data.count, out.count + literals <= size else { return nil }
            out += data[p..<(p + literals)]
            p += literals
            if p == data.count { break }  // the last run has no match
            guard p + 2 <= data.count else { return nil }
            let back = Int(data[p]) | Int(data[p + 1]) << 8
            p += 2
            guard back > 0, back <= out.count, let copied = length(token & 15), out.count + copied + 4 <= size else { return nil }
            for _ in 0..<(copied + 4) { out.append(out[out.count - back]) }
        }
        return out.count == size ? out : nil
    }

    /// The sites visited most (rows of url, title, visits), one for each host with its visits added up, without search
    /// engines and sign-in pages: at most six, as the Mac's onboarding offers.
    public static func topSites(_ text: String, limit: Int = 6) -> [Welcome.Site] {
        struct Visited { var url: String, title: String, visits: Int, place: Int }
        let skipped = ["google.", "bing.com", "duckduckgo.com", "localhost", "127.0.0.1", "accounts.", "login.", "auth."]
        var sites: [String: Visited] = [:]
        for (place, row) in rows(text).enumerated() where row.count >= 3 {
            guard let url = URL(string: row[0]), let scheme = url.scheme?.lowercased(), scheme == "http" || scheme == "https",
                  let full = url.host?.lowercased(), !full.isEmpty else { continue }
            let host = full.hasPrefix("www.") ? String(full.dropFirst(4)) : full
            if skipped.contains(where: { host.hasPrefix($0) }) { continue }
            sites[host, default: Visited(url: "\(scheme)://\(full)/", title: row[1], visits: 0, place: place)].visits += Int(row[2]) ?? 0
        }
        return sites.sorted { ($1.value.visits, $0.value.place) < ($0.value.visits, $1.value.place) }.prefix(limit).map { host, site in
            Welcome.sites.first { $0.host == host || $0.host == "www.\(host)" } ?? Welcome.Site(name: name(host, title: site.title), url: site.url)
        }
    }

    /// A short title's first part, else the host's own word: "bbc.co.uk" is Bbc.
    static func name(_ host: String, title: String) -> String {
        let short = title.split(whereSeparator: { "|–—-·:".contains($0) }).first.map { $0.trimmingCharacters(in: .whitespaces) } ?? ""
        if !short.isEmpty, short.count <= 18, !short.contains(where: \.isNewline) { return short.replacingOccurrences(of: "\t", with: " ") }
        let parts = host.split(separator: ".").map(String.init)
        let word = parts.count > 2 && parts[parts.count - 2].count <= 3 ? parts[parts.count - 3] : parts.dropLast().last ?? host
        return word.prefix(1).uppercased() + word.dropFirst()
    }
}

/// The places Firefox's default profile may be, from profiles.ini, best first: "path<TAB>relative (1/0)" lines (ABI 107).
@_cdecl("argo_core_firefox_profiles")
public func argo_core_firefox_profiles(_ ini: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(FirefoxImport.profiles(ini: string(ini)).map { "\($0.path)\t\($0.relative ? 1 : 0)" }.joined(separator: "\n"))
}

/// argo_core_import_profile for Firefox: places.sqlite's bookmark rows and a .jsonlz4 session store.
@_cdecl("argo_core_import_firefox")
public func argo_core_import_firefox(_ json: UnsafePointer<CChar>?, _ title: UnsafePointer<CChar>?, _ bookmarks: UnsafePointer<CChar>?,
                                     _ session: UnsafePointer<UInt8>?, _ length: Int32, _ count: UnsafeMutablePointer<Int32>?,
                                     _ tabs: UnsafeMutablePointer<Int32>?) -> UnsafeMutablePointer<CChar> {
    let bytes = session.map { Array(UnsafeBufferPointer(start: $0, count: Int(max(0, length)))) }
    let added = BookmarksImport.adding(title: string(title), emoji: "🦊", pinned: FirefoxImport.bookmarks(string(bookmarks)),
                                       open: bytes.map(FirefoxImport.openTabs) ?? [], to: document(json), now: Date())
    count?.pointee = Int32(added?.count ?? 0)
    tabs?.pointee = Int32(added?.tabs ?? 0)
    return added.map { encoded($0.document) } ?? returned("")
}

/// The welcome's sites once a browser was imported: the ones visited most in it (rows of url, title, visits), then the
/// usual ones, twelve in all, as "name<TAB>url<TAB>visited (1/0)" lines.
@_cdecl("argo_core_welcome_sites")
public func argo_core_welcome_sites(_ visited: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(Welcome.sites(visited: FirefoxImport.topSites(string(visited))).map { "\($0.site.name)\t\($0.site.url)\t\($0.visited ? 1 : 0)" }
        .joined(separator: "\n"))
}
