import ArgoCore
import Foundation

/// archive.json, the Mac app's archive of closed tabs (SidebarStore.archiveOne): a tab closed with Close Tab or
/// Clear Today goes in, newest first, up to ArchiveLimit.kept. Restore Last Closed Tab takes the newest back out,
/// and the command bar offers what's there as rows to restore (SuggestionEngine.archiveSuggestions). Kept here,
/// in memory, between calls on the shell's UI thread: the shell loads it once and writes `json()` back. A lock keeps
/// a read on one thread from meeting a change on another (the tests run suites side by side).
public enum Archive {
    private static let lock = NSLock()
    nonisolated(unsafe) private static var held: [ArchivedItem] = []
    static var entries: [ArchivedItem] {
        get { lock.withLock { held } }
        set { lock.withLock { held = newValue } }
    }
    private static func change<T>(_ body: (inout [ArchivedItem]) -> T) -> T {
        lock.withLock { body(&held) }
    }

    /// Replaces what's held with archive.json's text; nothing (or an unreadable file) is an empty archive.
    public static func load(_ json: String?) {
        let list = json.flatMap { try? Store.decoder.decode([ArchivedItem].self, from: Data($0.utf8)) }
        entries = list ?? []
    }

    /// A tab closed: `id` its item in sidebar.json when it has one (the archive keeps the same item), `space` the
    /// space it was in. A start page isn't kept.
    public static func add(url: String, title: String, id: String?, space: String?, reason: ArchiveReason,
                           now: Date = Date()) {
        guard url.hasPrefix("http") else { return }
        var item = SidebarItem.tab(url, title: title, parent: nil)
        if let id = id.flatMap(UUID.init(uuidString:)) { item.id = id }
        let entry = ArchivedItem(archivedAt: now, reason: reason, sourceSpaceID: space.flatMap(UUID.init(uuidString:)),
                                 wasPinned: false, item: item)
        change { entries in
            entries.insert(entry, at: 0)
            let over = ArchiveLimit.overflow(entries.count)
            if over > 0 { entries.removeLast(over) }
        }
    }

    /// Another browser's archive, in among what's held by date; how many were new.
    static func merge(_ imported: [ArchivedItem]) -> Int {
        struct Key: Hashable { var url: String, at: Int }
        func key(_ entry: ArchivedItem) -> Key { Key(url: entry.item.tab?.url ?? "", at: Int(entry.archivedAt.timeIntervalSince1970)) }
        return change { entries in
            var there = Set(entries.map(key))
            let new = imported.filter { there.insert(key($0)).inserted }
            entries = (entries + new).sorted { $0.archivedAt > $1.archivedAt }
            let over = ArchiveLimit.overflow(entries.count)
            if over > 0 { entries.removeLast(over) }
            return new.count
        }
    }

    /// Takes the newest tab back out (Restore Last Closed Tab): its address and title, nil for an empty archive.
    /// `space`: only a tab closed there (Settings ▸ "Reopen tabs from this Space only").
    public static func restoreLast(space: UUID? = nil) -> (url: String, title: String)? {
        change { entries in
            guard let i = entries.firstIndex(where: { $0.item.tab != nil && (space == nil || $0.sourceSpaceID == space) }), let tab = entries[i].item.tab else { return nil }
            let title = entries[i].item.displayTitle
            entries.remove(at: i)
            return (tab.url, title)
        }
    }

    /// Takes the newest entry for `url` back out (a command bar row picked); false when there is none.
    public static func restore(url: String) -> Bool {
        change { entries in
            guard let i = entries.firstIndex(where: { $0.item.tab?.url == url }) else { return false }
            entries.remove(at: i)
            return true
        }
    }

    /// View Archive…: the archived tabs, newest first, at most `limit`, as "url<TAB>title<TAB>archivedAt" lines
    /// (whole seconds since 1970), the form the history page's rows take.
    public static func list(limit: Int = 1000) -> String {
        func flat(_ s: String) -> String { String(s.map { $0 == "\t" || $0.isNewline ? " " : $0 }) }
        return entries.compactMap { entry -> String? in
            guard let tab = entry.item.tab, tab.url.hasPrefix("http") else { return nil }
            return "\(flat(tab.url))\t\(flat(entry.item.displayTitle))\t\(Int64(entry.archivedAt.timeIntervalSince1970))"
        }.prefix(max(0, limit)).joined(separator: "\n")
    }

    /// Tabs the archive pass took that sync brought back to the sidebar leave the archive (forgetAutoArchived).
    @discardableResult public static func forget(_ ids: Set<UUID>) -> Int {
        change { entries in
            let count = entries.count
            entries.removeAll { $0.reason == .auto && ids.contains($0.id) }
            return count - entries.count
        }
    }

    /// Clear Archive (SidebarStore.clearArchive): every entry goes. The number that went.
    @discardableResult public static func clear() -> Int {
        change { entries in
            let count = entries.count
            entries.removeAll()
            return count
        }
    }

    public static func json() -> String {
        let data = (try? Store.encoder.encode(entries)) ?? Data("[]".utf8)
        return String(decoding: data, as: UTF8.self)
    }

    /// The archive's rows for the command bar, scored as the Mac scores them: its text a little below an open
    /// tab's, with recency.
    static func rows(_ scored: CommandBarScore.Query, now: Date) -> [(row: CommandBar.Row, keys: [String])] {
        var out: [(CommandBar.Row, [String])] = []
        for (n, entry) in entries.enumerated() {
            guard let tab = entry.item.tab else { continue }
            let title = entry.item.displayTitle
            let text = CommandBarScore.score(scored, CommandBar.searchable(title: title, url: tab.url))
            var score = text * 0.85
            if score < 30 { continue }
            score += CommandBarRanking.recencyBoost(age: now.timeIntervalSince(entry.archivedAt)) * 0.5
            let id = "arch:\(n)"
            out.append((CommandBar.Row(id: id, kind: .archived, title: title.isEmpty ? CommandBar.humanURL(tab.url) : title,
                                       subtitle: "Restore", url: tab.url, score: score, loose: text < CommandBar.looseBelow),
                        CommandBarDedupe.keys(id: id, url: tab.url, title: title)))
        }
        return out
    }
}

@_cdecl("argo_core_archive_load")
public func argo_core_archive_load(_ json: UnsafePointer<CChar>?) {
    Archive.load(json.map { String(cString: $0) })
}

/// reason: "manual" (Close Tab) or "clear" (Clear Today).
@_cdecl("argo_core_archive_add")
public func argo_core_archive_add(_ url: UnsafePointer<CChar>?, _ title: UnsafePointer<CChar>?, _ id: UnsafePointer<CChar>?,
                                  _ space: UnsafePointer<CChar>?, _ reason: UnsafePointer<CChar>?) {
    let saved = string(id), spaceID = string(space)
    Archive.add(url: string(url), title: string(title), id: saved.isEmpty ? nil : saved,
                space: spaceID.isEmpty ? nil : spaceID, reason: ArchiveReason(rawValue: string(reason)) ?? .manual)
}

/// "url\ttitle" of the tab taken back out, or "" for none.
@_cdecl("argo_core_archive_restore_last")
public func argo_core_archive_restore_last(_ settings: UnsafePointer<CChar>?, _ space: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let here = settingsLoaded(settings.map { String(cString: $0) }).settings.reopenClosedTabCurrentSpaceOnly
    guard let tab = Archive.restoreLast(space: here ? UUID(uuidString: string(space)) : nil) else { return returned("") }
    return returned(tab.url + "\t" + tab.title.replacingOccurrences(of: "\t", with: " ").replacingOccurrences(of: "\n", with: " "))
}

@_cdecl("argo_core_archive_restore")
public func argo_core_archive_restore(_ url: UnsafePointer<CChar>?) -> Int32 {
    Archive.restore(url: string(url)) ? 1 : 0
}

@_cdecl("argo_core_archive_json")
public func argo_core_archive_json() -> UnsafeMutablePointer<CChar> {
    returned(Archive.json())
}

@_cdecl("argo_core_archive_list")
public func argo_core_archive_list(_ limit: Int32) -> UnsafeMutablePointer<CChar> {
    returned(Archive.list(limit: Int(limit)))
}

/// How many entries Clear Archive took out.
@_cdecl("argo_core_archive_clear")
public func argo_core_archive_clear() -> Int32 {
    Int32(clamping: Archive.clear())
}

/// Archive.forget for the ids, one to a line: how many went.
@_cdecl("argo_core_archive_forget")
public func argo_core_archive_forget(_ ids: UnsafePointer<CChar>?) -> Int32 {
    Int32(Archive.forget(Set(string(ids).split(whereSeparator: { $0 == "\n" }).compactMap { UUID(uuidString: String($0)) })))
}
