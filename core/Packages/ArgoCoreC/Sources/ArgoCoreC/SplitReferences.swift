import ArgoCore
import Foundation

/// Copy Split as Markdown (the Mac's Edit ▸ Copy Split as Markdown, `copySplitReferences`): the shown split's panes as a
/// Markdown list, one "- [title](<address>)" line per pane, in the order they're shown. A pane whose address is internal,
/// on this PC's network, signed, carries credentials or a fragment, or opens a sign-in or reset route is left out, so a
/// line never opens something else than the page or leaks a secret. The Mac's SplitReferences.line, on a pane's name,
/// title and address.
public enum SplitReferences {
    public static func line(name: String, title: String, url raw: String) -> String? {
        var item = SidebarItem.tab(raw, title: title, parent: nil)
        if !name.isEmpty { item.title = name }
        guard raw.utf8.prefix(8193).count <= 8192, !raw.contains("\\"),
              raw.rangeOfCharacter(from: .controlCharacters) == nil, !raw.contains("#"),
              let url = LinkSummaryFetchPolicy.target(raw, httpsOnly: false),
              let parts = URLComponents(string: CleanURL.withoutTrackers(url.absoluteString)),
              let host = parts.host, let address = parts.string else { return nil }
        let privateRoutes: Set<String> = ["invite", "invitation", "reset", "reset-password", "password-reset",
                                          "recover", "recovery", "oauth", "callback", "magic-link", "magiclink"]
        let segments = parts.path.lowercased().split(separator: "/")
        guard !segments.contains(where: { privateRoutes.contains(String($0)) }) else { return nil }
        for query in parts.queryItems ?? [] {
            guard ["id", "p", "page"].contains(query.name.lowercased()), let value = query.value,
                  (1...16).contains(value.utf8.count), value.utf8.allSatisfy({ (48...57).contains($0) }) else { return nil }
        }
        // A tab can show its full address as its title: never put a removed tracker back through the label.
        var label = String(item.displayTitle.prefix(240))
        if label.range(of: "://") != nil { label = host }
        let whitespace = CharacterSet.whitespacesAndNewlines.union(.controlCharacters)
        label = label.components(separatedBy: whitespace).filter { !$0.isEmpty }.joined(separator: " ")
        if label.isEmpty { label = host }
        let special = "\\[]*_`~!<>&"
        let escaped = label.unicodeScalars.reduce(into: "") { out, scalar in
            if special.unicodeScalars.contains(scalar) { out += "\\" }
            out.unicodeScalars.append(scalar)
        }
        // CommonMark's angle-bracket destination keeps unbalanced parentheses in real page paths.
        return "- [\(escaped)](<\(address.replacingOccurrences(of: "&", with: "&amp;"))>)"
    }

    /// The text to copy for the panes, in order, and the Mac's notice; nil when no pane gives a line (the clipboard
    /// stays as it was).
    public static func copy(_ panes: [(name: String, title: String, url: String)]) -> (text: String, notice: String)? {
        guard panes.count > 1 else { return nil }
        let lines = panes.compactMap { line(name: $0.name, title: $0.title, url: $0.url) }
        guard !lines.isEmpty else { return nil }
        let notice = lines.count < panes.count ? "Copied \(lines.count) of \(panes.count) split links"
                                               : "Copied \(lines.count) split links"
        return (lines.joined(separator: "\n"), notice)
    }
}

/// Copy Split as Markdown (ABI 50): `panes` one "name\ttitle\turl" line per pane in the order shown. "notice\ntext", or ""
/// when there's nothing to copy.
@_cdecl("argo_core_split_references")
public func argo_core_split_references(_ panes: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let rows = string(panes).split(separator: "\n", omittingEmptySubsequences: true).map { line -> (String, String, String) in
        let f = line.split(separator: "\t", omittingEmptySubsequences: false).map(String.init)
        return (f.count > 0 ? f[0] : "", f.count > 1 ? f[1] : "", f.count > 2 ? f[2] : "")
    }
    guard let copied = SplitReferences.copy(rows.map { (name: $0.0, title: $0.1, url: $0.2) }) else { return returned("") }
    return returned("\(copied.notice)\n\(copied.text)")
}
