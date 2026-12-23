import ArgoCore
import Foundation

/// A page whose process stopped, or doesn't answer, and the pages behind Back and Forward. The engine shows nothing for
/// the first two in Argo's tabs (a blank page, a frozen one), so Argo asks in the small window it asks permissions in.
public enum PageTrouble {
    /// How a page's process ended: cef_termination_status_t, and -1 for one that is there but doesn't answer.
    public enum Kind: Int32 {
        case hung = -1, ended = 0, killed = 1, crashed = 2, outOfMemory = 3, notStarted = 4, notTrusted = 5, evicted = 6
    }

    public static func question(url: String, kind: Kind) -> PageAsks.Question {
        let page = URL(string: url)
        let web = ["http", "https"].contains(page?.scheme?.lowercased() ?? "")
        let host = web ? page?.host(percentEncoded: false) ?? "" : ""
        let name = host.isEmpty ? "This page" : PageAsks.name(host)
        switch kind {
        case .hung:
            return .init(title: "\(name) isn’t responding", detail: "Reloading it loses what you typed in the page.",
                         yes: "Reload", no: "Wait")
        case .outOfMemory, .evicted:
            return .init(title: "\(name) ran out of memory", detail: "Closing other tabs or apps can help.",
                         yes: "Reload", no: "Not Now")
        case .notStarted, .notTrusted:
            return .init(title: "\(name) couldn’t start", detail: "If this keeps happening, quit Argo and open it again.",
                         yes: "Reload", no: "Not Now")
        case .ended, .killed, .crashed:
            return .init(title: "\(name) stopped working", detail: "", yes: "Reload", no: "Not Now")
        }
    }

    /// The menu of Back or Forward, nearest first, at most the Mac's twelve: "<id>\t<address>\t<title>" each. `earlier`:
    /// what Back led to before the tab slept, oldest first; its pages follow the engine's, with ids from -1 down (-1 the
    /// newest).
    public static func historyRows(history: String, forward: Bool, earlier: [String]) -> [String] {
        var rows = BackForwardMenu.rows(history: history, direction: forward ? .forward : .back)
        if !forward {
            for (index, url) in earlier.reversed().enumerated() where rows.count < BackForwardMenu.maxRows {
                rows.append(.init(entryID: -1 - index, title: BackForwardMenu.displayURL(url), url: url))
            }
        }
        return rows.map { row in
            let title = row.title.split(whereSeparator: { $0.isNewline || $0 == "\t" }).joined(separator: " ")
            let shown = title.count > 60 ? title.prefix(59) + "…" : title
            return "\(row.entryID)\t\(row.url.filter { !$0.isNewline && $0 != "\t" })\t\(shown)"
        }
    }
}

/// The question about a page in trouble (ABI 90): "<title>\n<detail>\n<yes>\n<no>". An unknown `kind` is a page that
/// stopped working.
@_cdecl("argo_core_page_trouble")
public func argo_core_page_trouble(_ url: UnsafePointer<CChar>?, _ kind: Int32) -> UnsafeMutablePointer<CChar> {
    returned(PageTrouble.question(url: string(url), kind: .init(rawValue: kind) ?? .ended).text)
}

/// Back's menu (Forward's with `forward`) from a Page.getNavigationHistory reply, a row a line. `earlier`: a page a line.
@_cdecl("argo_core_history_rows")
public func argo_core_history_rows(_ history: UnsafePointer<CChar>?, _ forward: Int32,
                                   _ earlier: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let before = string(earlier).split(separator: "\n").map(String.init)
    return returned(PageTrouble.historyRows(history: string(history), forward: forward != 0, earlier: before).joined(separator: "\n"))
}
