import ArgoCore
import Foundation

/// history.json, the Mac app's list of visited pages (SidebarStore.recordVisit and recordTyped): what
/// the command bar suggests from. Kept here, in memory, between calls: the shell loads it once, records
/// each visit, and writes `json()` back to the data folder.
public enum History {
    /// The newest pages kept, as the Mac app keeps them.
    public static let limit = 5000

    nonisolated(unsafe) static var entries: [String: HistoryEntry] = [:]

    /// Replaces what's held with history.json's text; nothing (or an unreadable file) is an empty history.
    public static func load(_ json: String?) {
        entries = [:]
        guard let json, let list = try? Store.decoder.decode([HistoryEntry].self, from: Data(json.utf8)) else { return }
        for e in list { entries[e.url] = e }
    }

    /// A page loaded (SidebarStore.recordVisit): one more visit, now, with its title if it has one.
    public static func visit(url: String, title: String, now: Date = Date()) {
        guard url.hasPrefix("http") else { return }
        var e = entries[url] ?? HistoryEntry(url: url, title: title, lastVisit: now, visitCount: 0)
        e.visitCount += 1
        e.lastVisit = now
        if !title.isEmpty { e.title = title }
        entries[url] = e
        if entries.count > limit {
            for d in entries.values.sorted(by: { $0.lastVisit < $1.lastVisit }).prefix(entries.count - limit) {
                entries[d.url] = nil
            }
        }
    }

    /// The page named itself after it loaded: the title only, no new visit.
    public static func title(url: String, title: String) {
        guard !title.isEmpty, var e = entries[url] else { return }
        e.title = title
        entries[url] = e
    }

    /// An address entered in the bar (SidebarStore.recordTyped): counted on its page, as Chromium's
    /// typed_count, so the bar completes the site's name to it. Not a search.
    public static func typed(url: String, now: Date = Date()) {
        guard url.hasPrefix("http") else { return }
        let key = TypedCompletion.key(url)
        var e = entries[key] ?? HistoryEntry(url: key, title: "", lastVisit: now, visitCount: 0)
        e.typedCount = (e.typedCount ?? 0) + 1
        entries[key] = e
    }

    /// The pages, the latest visit first (and by address for the same moment), so rows rank the same
    /// way each time.
    public static func newestFirst() -> [HistoryEntry] {
        entries.values.sorted { $0.lastVisit != $1.lastVisit ? $0.lastVisit > $1.lastVisit : $0.url < $1.url }
    }

    /// history.json's text, newest first.
    public static func json() -> String {
        guard let data = try? Store.encoder.encode(newestFirst()) else { return "[]" }
        return String(decoding: data, as: UTF8.self)
    }
}

@_cdecl("argo_core_history_load")
public func argo_core_history_load(_ json: UnsafePointer<CChar>?) {
    History.load(json.map { String(cString: $0) })
}

@_cdecl("argo_core_history_record")
public func argo_core_history_record(_ url: UnsafePointer<CChar>?, _ title: UnsafePointer<CChar>?, _ kind: Int32) {
    guard let url else { return }
    let address = String(cString: url), name = title.map { String(cString: $0) } ?? ""
    switch kind {
    case 0: History.visit(url: address, title: name)
    case 1: History.title(url: address, title: name)
    case 2: History.typed(url: address)
    default: break
    }
}

@_cdecl("argo_core_history_json")
public func argo_core_history_json() -> UnsafeMutablePointer<CChar> {
    returned(History.json())
}
