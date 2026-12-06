import ArgoCore
import Foundation

/// The search engine's own suggestions for what is typed, as the Mac app takes them (Sources/Argo/Services/
/// SearchSuggestions.swift): the shell asks the engine's suggest endpoint (`SearchEngine.suggestURL`) without
/// cookies, hands the answer here, and the command bar's rows fill up to its five with them. Settings ▸
/// "Search suggestions" (searchSuggestions, on by default) turns them off. Kept here between calls, on the
/// shell's UI thread, until the bar closes.
public enum SearchSuggestions {
    public struct Item: Equatable, Sendable {
        public let text: String
        /// Set for a site suggestion (Google's NAVIGATION type), nil for a search.
        public let url: String?
    }

    nonisolated(unsafe) static var cache: [String: [Item]] = [:]
    /// The newest answer, kept on screen while the next query's answer loads, so rows don't empty and refill on
    /// every keystroke.
    nonisolated(unsafe) static var last: (query: String, items: [Item])?
    /// The query whose answer is loading.
    nonisolated(unsafe) static var pending: String?

    static func key(_ q: String, _ engine: SearchEngine) -> String { "\(engine.rawValue)|\(q)" }

    static func trimmed(_ query: String) -> String { query.trimmingCharacters(in: .whitespaces) }

    /// The address to ask for `query`, or nil: suggestions off, nothing typed, an address with a scheme, or an
    /// answer already in. Asking marks the query as loading.
    public static func ask(_ query: String, engine: SearchEngine, on: Bool) -> String? {
        let typed = trimmed(query)
        let q = typed.lowercased()
        guard on, !q.isEmpty, !q.contains("://"), cache[key(q, engine)] == nil,
              let url = engine.suggestURL(typed) else { return nil }
        pending = q
        return url.absoluteString
    }

    /// The engine's answer for `query` (nil for none, which stops holding the last answer on screen).
    public static func answered(_ query: String, engine: SearchEngine, body: String?) {
        let q = trimmed(query).lowercased()
        if pending == q { pending = nil }
        guard let body else { return }
        let items = parse(Data(body.utf8))
        cache[key(q, engine)] = items
        last = (q, items)
    }

    /// What to list for `query`: its own answer, or while that loads, the last answer.
    public static func items(for query: String, engine: SearchEngine) -> [Item] {
        let q = trimmed(query).lowercased()
        if let hit = cache[key(q, engine)] { return hit }
        guard let last, pending == q else { return [] }
        // What still starts the typed text first; the rest only holds the bar's height, since the engine often
        // corrects the spelling ("ramayyana mov" → "ramayana movie").
        let rest = last.items.filter { $0.text.lowercased() != q }
        let narrowed = rest.filter { $0.url == nil && $0.text.lowercased().hasPrefix(q) }
        return narrowed + rest.filter { !narrowed.contains($0) }
    }

    /// The command bar closed.
    public static func reset() {
        cache = [:]
        last = nil
        pending = nil
    }

    /// OpenSearch suggestions: `["query", ["one", "two", …], …]`. Google's chrome client adds a fifth element
    /// whose "google:suggesttype" marks each entry QUERY, NAVIGATION, …
    public static func parse(_ data: Data) -> [Item] {
        let json = (try? JSONSerialization.jsonObject(with: data))
            ?? String(data: data, encoding: .isoLatin1).flatMap { try? JSONSerialization.jsonObject(with: Data($0.utf8)) }
        guard let a = json as? [Any], a.count > 1, let texts = a[1] as? [String] else { return [] }
        let types = (a.count > 4 ? a[4] as? [String: Any] : nil)?["google:suggesttype"] as? [String] ?? []
        return texts.enumerated().compactMap { i, text in
            switch i < types.count ? types[i] : "QUERY" {
            case "NAVIGATION": return Item(text: CommandBar.humanURL(text), url: text)
            case "CALCULATOR": return nil
            default: return Item(text: text, url: nil)
            }
        }
    }

    /// The engine's suggestions not already listed, as search rows (or site rows), as the Mac lists them.
    static func rows(_ query: String, engine: SearchEngine, after listed: [CommandBar.Row]) -> [CommandBar.Row] {
        let q = trimmed(query).lowercased()
        let titles = Set(listed.map { $0.title.lowercased() })
        let urls = Set(listed.map(\.url))
        return items(for: query, engine: engine).compactMap { r in
            let t = r.text.lowercased()
            guard t != q, !titles.contains(t) else { return nil }
            guard let url = r.url else {
                return CommandBar.Row(id: "sugg:\(t)", kind: .search, title: r.text, subtitle: "",
                                      url: engine.searchURL(r.text), score: 0)
            }
            guard !urls.contains(url) else { return nil }
            return CommandBar.Row(id: "sugg:\(url)", kind: .history, title: r.text, subtitle: "",
                                  url: url, score: 0)
        }
    }
}

@_cdecl("argo_core_search_suggest_url")
public func argo_core_search_suggest_url(_ query: UnsafePointer<CChar>?, _ e: UnsafePointer<CChar>?,
                                         _ on: Int32) -> UnsafeMutablePointer<CChar> {
    returned(SearchSuggestions.ask(string(query), engine: engine(e), on: on != 0) ?? "")
}

@_cdecl("argo_core_search_suggestions_answered")
public func argo_core_search_suggestions_answered(_ query: UnsafePointer<CChar>?, _ e: UnsafePointer<CChar>?,
                                                  _ body: UnsafePointer<CChar>?) -> Int32 {
    SearchSuggestions.answered(string(query), engine: engine(e), body: body.map { String(cString: $0) })
    return Int32(SearchSuggestions.items(for: string(query), engine: engine(e)).count)
}

@_cdecl("argo_core_search_suggestions_reset")
public func argo_core_search_suggestions_reset() {
    SearchSuggestions.reset()
}
