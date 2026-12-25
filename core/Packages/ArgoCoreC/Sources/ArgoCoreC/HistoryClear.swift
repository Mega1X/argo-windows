import ArgoCore
import Foundation

/// Clear History…: the history Chrome's "Delete browsing data" takes away on the Mac, and what goes with it there
/// (BrowsingDataClear). Argo's history.json loses the pages last visited inside the chosen time (a page keeps only its
/// last visit, so all of it goes), and the archive the tabs closed inside it, which the command bar offers too. The
/// choices are Chrome's time periods, by its numbers (browsing_data::TimePeriod).
public enum HistoryClear {
    public struct Choice: Equatable, Sendable {
        public var period: Int
        public var name: String
    }

    /// What the panel offers, in Chrome's order; "Last hour" first, as Chrome's dialog opens on it.
    public static let choices: [Choice] = [
        Choice(period: 0, name: "Last hour"),
        Choice(period: 1, name: "Last 24 hours"),
        Choice(period: 2, name: "Last 7 days"),
        Choice(period: 3, name: "Last 4 weeks"),
        Choice(period: 4, name: "All time"),
    ]

    /// The time `period` covers at `now`, nil for a period Chrome doesn't have.
    public static func range(period: Int, now: Date) -> BrowsingDataClear.Range? {
        BrowsingDataClear.historyRange(dataTypes: [BrowsingDataClear.historyDataType], timePeriod: period, now: now)
    }

    /// History and archive without what `range` covers.
    public static func clearing(_ range: BrowsingDataClear.Range, history: [String: HistoryEntry],
                                archive: [ArchivedItem]) -> (history: [String: HistoryEntry], archive: [ArchivedItem]) {
        (BrowsingDataClear.clearing(range, history: history, ranking: RankingData()).history,
         BrowsingDataClear.keptArchive(archive, clearing: range))
    }
}

/// The choices, "period<TAB>name" lines.
@_cdecl("argo_core_clear_history_choices")
public func argo_core_clear_history_choices() -> UnsafeMutablePointer<CChar> {
    returned(HistoryClear.choices.map { "\($0.period)\t\($0.name)" }.joined(separator: "\n"))
}

/// Clears what `period` covers, now, from the history and archive held; the shell writes both files after. Returns
/// how many pages left the history, or -1 for an unknown period.
@_cdecl("argo_core_clear_history")
public func argo_core_clear_history(_ period: Int32) -> Int {
    guard let range = HistoryClear.range(period: Int(period), now: Date()) else { return -1 }
    let cleared = HistoryClear.clearing(range, history: History.entries, archive: Archive.entries)
    let removed = History.entries.count - cleared.history.count
    History.entries = cleared.history
    // What the bar learned goes with it, as on the Mac.
    CommandRanking.data = BrowsingDataClear.clearing(range, history: [:], ranking: CommandRanking.data).ranking
    Archive.entries = cleared.archive
    // The shield's visit log goes with history, as on the Mac (SiteShieldControl.historyCleared).
    SiteShieldLog.historyCleared(range)
    // All history cleared: the password hashes go too, as on the Mac (SignInGuard.clear); the shell deletes the file.
    if period == 4 { PasswordChecks.clear() }
    return removed
}
