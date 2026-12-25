import ArgoCore
import Foundation

/// commandbar.json, what the command bar learned (the Mac's RankingData): the page picked for each text typed, and how often
/// each command ran. The shell loads it once, reports each pick, and writes `json()` back. And when each tab was
/// switched to, the last ten times.
public enum CommandRanking {
    private static let lock = NSLock()
    nonisolated(unsafe) private static var held = RankingData()

    static var data: RankingData {
        get { lock.withLock { held } }
        set { lock.withLock { held = newValue } }
    }

    /// Texts kept, as on the Mac.
    static let limit = 500
    /// What a page picked for this text before gains, enough to come first (SuggestionEngine).
    static let learned = 150.0

    public static func load(_ json: String?) {
        data = json.flatMap { try? Store.decoder.decode(RankingData.self, from: Data($0.utf8)) } ?? RankingData()
    }

    public static func json() -> String {
        (try? Store.encoder.encode(data)).map { String(decoding: $0, as: UTF8.self) } ?? "{}"
    }

    static func key(_ query: String) -> String { query.lowercased().trimmingCharacters(in: .whitespaces) }

    /// `url` was opened for `query` (SidebarStore.recordQuerySelection).
    static func picked(_ url: String, for query: String, in ranking: RankingData) -> RankingData {
        let q = key(query)
        guard !q.isEmpty, !url.isEmpty else { return ranking }
        var r = ranking
        r.queriesToSelected[q] = url
        if r.queriesToSelected.count > limit, let other = r.queriesToSelected.keys.first(where: { $0 != q }) {
            r.queriesToSelected[other] = nil
        }
        return r
    }

    /// A command ran from the bar (recordCommandUse).
    static func used(_ command: String, in ranking: RankingData) -> RankingData {
        var r = ranking
        r.commandUsage[command, default: 0] += 1
        return r
    }

    /// The tab `id` was switched to (selectTab).
    static func shown(_ id: String, in ranking: RankingData, now: Date = Date()) -> RankingData {
        guard let id = UUID(uuidString: id) else { return ranking }
        var r = ranking
        r.recentlySwitchedToTabs[id] = ((r.recentlySwitchedToTabs[id] ?? []) + [now]).suffix(10)
        return r
    }

    /// What a tab gains for how often it was switched to lately.
    static func switched(to id: String, ranking: RankingData, now: Date) -> Double {
        guard !ranking.recentlySwitchedToTabs.isEmpty, let id = UUID(uuidString: id) else { return 0 }
        return Double(CommandBarRanking.recentSwitches(ranking.recentlySwitchedToTabs[id], now: now)) * 3
    }

    /// The rows with the page picked before for this text lifted.
    static func lifted(_ rows: [CommandBar.Row], for query: String, ranking: RankingData) -> [CommandBar.Row] {
        guard let url = ranking.queriesToSelected[key(query)] else { return rows }
        return rows.map { row in
            guard row.url == url else { return row }
            var row = row
            row.score += learned
            return row
        }
    }

    /// Commands the text names equally well: the one run most first, else as they were.
    static func byUse(_ rows: [CommandBar.Row], ranking: RankingData) -> [CommandBar.Row] {
        rows.enumerated().sorted { a, b in
            if a.element.score != b.element.score { return a.element.score > b.element.score }
            let x = ranking.commandUsage[a.element.url] ?? 0, y = ranking.commandUsage[b.element.url] ?? 0
            return x != y ? x > y : a.offset < b.offset
        }.map(\.element)
    }
}

/// commandbar.json (ABI 105): nil for none.
@_cdecl("argo_core_ranking_load")
public func argo_core_ranking_load(_ json: UnsafePointer<CChar>?) {
    CommandRanking.load(json.map { String(cString: $0) })
}

@_cdecl("argo_core_ranking_json")
public func argo_core_ranking_json() -> UnsafeMutablePointer<CChar> { returned(CommandRanking.json()) }

/// `value` was picked for `query`; with a null query, the command `value` ran.
@_cdecl("argo_core_ranking_record")
public func argo_core_ranking_record(_ query: UnsafePointer<CChar>?, _ value: UnsafePointer<CChar>?) {
    if query == nil { CommandRanking.data = CommandRanking.used(string(value), in: CommandRanking.data) }
    else { CommandRanking.data = CommandRanking.picked(string(value), for: string(query), in: CommandRanking.data) }
}

/// The tab `id` (its item in sidebar.json) was switched to (ABI 106).
@_cdecl("argo_core_ranking_shown")
public func argo_core_ranking_shown(_ id: UnsafePointer<CChar>?) {
    CommandRanking.data = CommandRanking.shown(string(id), in: CommandRanking.data)
}

/// Delete Suggestion: the page leaves history and what was learned for it. 1 when it was there.
@_cdecl("argo_core_history_delete")
public func argo_core_history_delete(_ url: UnsafePointer<CChar>?) -> Int32 {
    let url = string(url)
    guard History.entries[url] != nil else { return 0 }
    // Windows keeps one history for every profile, whatever a Mac's file says.
    let left = SuggestionDeletion.deleting(url, profile: nil, history: [:], ranking: CommandRanking.data)
    History.entries[url] = nil
    CommandRanking.data = left.ranking
    return 1
}
