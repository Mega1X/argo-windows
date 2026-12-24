import ArgoCore
import Foundation

/// Settings ▸ Privacy's downloaded lists, as the Mac keeps them (Sources/Argo/Services/BlockLists.swift): the
/// lists switched on in settings.json's customBlocklists (EasyList, EasyPrivacy and uBlock's filters by default)
/// are fetched from their publishers by the shell, kept in the data folder's Blocklists folder in the Mac's format
/// (`CachedBlocklist`, named by `CustomBlocklist.cacheFileName`), and fetched again once old
/// (`CustomBlocklist.isDue`). The blocker gets their request rules and domains with Argo's own.
public enum BlockLists {
    /// A list bigger than this isn't a block list.
    public static let maxBytes = 64 << 20

    /// The lists switched on that can be fetched: http(s) addresses.
    public static func addresses(_ settings: AppSettings) -> [String] {
        settings.customBlocklists.filter { address in
            guard let scheme = URL(string: address)?.scheme?.lowercased() else { return false }
            return scheme == "https" || scheme == "http"
        }
    }

    public static func file(in folder: URL, for address: String) -> URL {
        folder.appendingPathComponent(CustomBlocklist.cacheFileName(for: address))
    }

    /// When the kept copy of `address` was fetched, from its first lines; nil without a copy, or for a copy an
    /// older Argo wrote with domains only (the Mac fetches those again too).
    public static func fetched(in folder: URL, for address: String) -> Date? {
        guard let kept = head(in: folder, for: address), kept.hasNetworkSource else { return nil }
        return kept.fetched
    }

    /// The kept copy's own name, from its first lines.
    static func title(in folder: URL, for address: String) -> String? { head(in: folder, for: address)?.name }

    private static func head(in folder: URL, for address: String) -> CachedBlocklist? {
        guard let handle = try? FileHandle(forReadingFrom: file(in: folder, for: address)) else { return nil }
        defer { try? handle.close() }
        guard let data = try? handle.read(upToCount: 16 << 10), !data.isEmpty else { return nil }
        var head = String(decoding: data, as: UTF8.self)
        if data.count == 16 << 10, let end = head.lastIndex(of: "\n") { head = String(head[..<end]) }
        guard let kept = CachedBlocklist(text: head), kept.url == address else { return nil }
        return kept
    }

    /// The lists to fetch now: those without a copy, and those whose copy is old.
    public static func due(settings: AppSettings, folder: URL, now: Date, atLaunch: Bool) -> [String] {
        let wanted = addresses(settings)
        var fetched: [String: Date] = [:]
        for address in wanted { fetched[address] = Self.fetched(in: folder, for: address) }
        return CustomBlocklist.due(wanted, fetched: fetched, now: now, atLaunch: atLaunch)
    }

    /// Keeps a fetched list. A list with no rules Argo can use isn't kept, and the copy it had stays.
    public static func store(_ text: String, for address: String, in folder: URL, now: Date) -> String {
        guard text.utf8.count <= maxBytes else { return "too big" }
        let list = DesktopHidingRules.read(text, address: address, fetched: now)
        guard !list.domains.isEmpty || !list.networkRules.isEmpty || !list.hidingRules.isEmpty else { return "no rules" }
        do {
            try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
            try list.text.write(to: file(in: folder, for: address), atomically: true, encoding: .utf8)
        } catch {
            return "not kept: \(error.localizedDescription)"
        }
        return "kept, \(list.networkRules.count) request rules, \(list.plainDomains.count) domains"
    }

    /// The kept copies of the lists switched on.
    public static func kept(settings: AppSettings, folder: URL) -> [CachedBlocklist] {
        addresses(settings).compactMap { address in
            (try? String(contentsOf: file(in: folder, for: address), encoding: .utf8))
                .flatMap(CachedBlocklist.init(text:))
                .flatMap { $0.url == address ? $0 : nil }
        }
    }
}

@_cdecl("argo_core_block_lists_due")
public func argo_core_block_lists_due(_ settings: UnsafePointer<CChar>?, _ folder: UnsafePointer<CChar>?,
                                      _ atLaunch: Int32) -> UnsafeMutablePointer<CChar> {
    let s = settingsLoaded(settings.map { String(cString: $0) }).settings
    // Update Enabled Lists (2): all of them, however fresh their copies.
    if atLaunch == 2 { return returned(BlockLists.addresses(s).joined(separator: "\n")) }
    let due = BlockLists.due(settings: s, folder: URL(fileURLWithPath: string(folder), isDirectory: true),
                             now: Date(), atLaunch: atLaunch != 0)
    return returned(due.joined(separator: "\n"))
}

@_cdecl("argo_core_block_list_store")
public func argo_core_block_list_store(_ folder: UnsafePointer<CChar>?, _ address: UnsafePointer<CChar>?,
                                       _ text: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(BlockLists.store(string(text), for: string(address),
                              in: URL(fileURLWithPath: string(folder), isDirectory: true), now: Date()))
}
