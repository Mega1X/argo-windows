import ArgoCore
import Foundation

/// View History (the Mac's ⌘Y, `HistoryPage.action`): the pages history.json keeps, for Windows' own history page.
/// The Mac opens Chromium's History page, which lists Chromium's history; Windows' engine keeps none that Argo can
/// show, so the page lists Argo's own, the pages the command bar suggests from.
public enum HistoryList {
    /// The most pages the page lists, so it stays quick to build and open.
    public static let limit = 1000

    /// The pages visited (not only typed in the bar), the latest visit first.
    public static func visited(_ entries: [HistoryEntry], limit: Int = HistoryList.limit) -> [HistoryEntry] {
        Array(entries.filter { $0.visitCount > 0 && $0.url.hasPrefix("http") }
            .sorted { $0.lastVisit != $1.lastVisit ? $0.lastVisit > $1.lastVisit : $0.url < $1.url }
            .prefix(max(0, limit)))
    }

    /// "url<TAB>title<TAB>seconds since 1970" lines, the C interface's form.
    public static func lines(_ entries: [HistoryEntry]) -> String {
        func flat(_ s: String) -> String {
            String(s.map { $0 == "\t" || $0.isNewline ? " " : $0 })
        }
        return entries.map { "\(flat($0.url))\t\(flat($0.title))\t\(Int64($0.lastVisit.timeIntervalSince1970))" }
            .joined(separator: "\n")
    }
}

@_cdecl("argo_core_history_list")
public func argo_core_history_list(_ limit: Int32) -> UnsafeMutablePointer<CChar> {
    returned(HistoryList.lines(HistoryList.visited(Array(History.entries.values), limit: Int(limit))))
}
