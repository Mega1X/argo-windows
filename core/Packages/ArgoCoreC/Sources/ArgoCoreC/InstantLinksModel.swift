import ArgoCore
import Foundation

/// Instant Links (Arc Max's instantLinksEnabled, the Mac's InstantLinksService) with Windows' on-device model:
/// Shift+Enter on a search in the bar asks for a plan (a title, a format and up to four searches with their counts),
/// checked by the Mac's rules, and the results read from Google's page open as tabs, a split or a folder. The model
/// runs in argo-model.exe on this PC; nothing is sent anywhere but the searches themselves.
public enum InstantLinksModel {
    /// The Mac's guided answer as Windows' model takes it.
    public static let schema = #"{"type":"object","properties":{"title":{"type":"string"},"format":{"type":"string","enum":["tab","folder","split"]},"searches":{"type":"array","maxItems":4,"items":{"type":"object","properties":{"query":{"type":"string"},"count":{"type":"integer","minimum":1,"maximum":10}},"required":["query","count"]}}},"required":["title","format","searches"]}"#

    /// argo-model.exe's request for what was typed, as JSON {"state": "ok", "instructions", "prompt", "schema"};
    /// {"state": "off"} until Settings ▸ Max turns Instant Links on, {"state": "empty"} for nothing typed.
    public static func request(settings: AppSettings, phrase: String) -> String {
        guard settings.instantLinks else { return AskModel.json(["state": "off"]) }
        let typed = phrase.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !typed.isEmpty else { return AskModel.json(["state": "empty"]) }
        return AskModel.json(["state": "ok", "instructions": InstantLinks.instructions, "prompt": typed, "schema": schema])
    }

    /// What to open for the model's `output` ("" when the model gave none), as JSON {"state": "ok", "title",
    /// "format", "searches": [{"query", "count"}], "fellBack"}: the Mac's rules on the answer, then its openings
    /// (a folder of one result opens five, ten tabs at most). Without a usable answer the phrase is searched as typed,
    /// as the Mac falls back.
    public static func plan(output: String, phrase: String) -> String {
        var plan: InstantLinks.Plan?
        if let object = AskModel.object(output), let title = object["title"] as? String,
           let format = (object["format"] as? String).flatMap(InstantLinks.Format.init(rawValue:)),
           let list = object["searches"] as? [[String: Any]] {
            let searches = list.compactMap { s -> InstantLinks.Search? in
                guard let query = s["query"] as? String, let count = (s["count"] as? NSNumber)?.intValue else { return nil }
                return InstantLinks.Search(query: query, count: min(10, max(1, count)))
            }
            if !searches.isEmpty {
                let checked = InstantLinks.plan(title: title, format: format, searches: searches, phrase: phrase)
                if !checked.searches.isEmpty { plan = checked }
            }
        }
        let fellBack = plan == nil
        let chosen = plan ?? InstantLinks.plainPlan(for: phrase)
        let openings = InstantLinks.openings(for: chosen)
        guard !openings.isEmpty else { return AskModel.json(["state": "empty"]) }
        return AskModel.json([
            "state": "ok", "title": chosen.title, "format": chosen.format.rawValue, "fellBack": fellBack,
            "searches": openings.map { ["query": $0.query, "count": $0.count] as [String: Any] },
        ])
    }

    /// Google's results page for `query`, as Arc opens it.
    public static func searchPage(_ query: String) -> String { InstantLinks.googleURL(for: query).absoluteString }

    /// The hidden page's answer (InstantLinks.resultsScript) as {"links": [addresses], "blocked"}, `limit` at most.
    public static func results(json: String, limit: Int) -> String {
        let read = InstantLinks.results(fromJSON: json, limit: limit)
        return AskModel.json(["links": read.links.map(\.absoluteString), "blocked": read.blocked])
    }
}

/// Instant Links (ABI 74): argo-model.exe's request for what was typed (InstantLinksModel.request).
@_cdecl("argo_core_instant_links_request")
public func argo_core_instant_links_request(_ settings: UnsafePointer<CChar>?, _ phrase: UnsafePointer<CChar>?)
    -> UnsafeMutablePointer<CChar> {
    returned(InstantLinksModel.request(settings: settingsLoaded(settings.map { String(cString: $0) }).settings,
                                       phrase: string(phrase)))
}

/// Instant Links (ABI 74): what to open for the model's output (InstantLinksModel.plan).
@_cdecl("argo_core_instant_links_plan")
public func argo_core_instant_links_plan(_ output: UnsafePointer<CChar>?, _ phrase: UnsafePointer<CChar>?)
    -> UnsafeMutablePointer<CChar> {
    returned(InstantLinksModel.plan(output: string(output), phrase: string(phrase)))
}

/// Instant Links (ABI 74): Google's results page for a search.
@_cdecl("argo_core_instant_links_page")
public func argo_core_instant_links_page(_ query: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(InstantLinksModel.searchPage(string(query)))
}

/// Instant Links (ABI 74): the script the hidden page runs on the results page, for `limit` results.
@_cdecl("argo_core_instant_links_script")
public func argo_core_instant_links_script(_ limit: Int32) -> UnsafeMutablePointer<CChar> {
    returned(InstantLinks.resultsScript(limit: Int(limit)))
}

/// Instant Links (ABI 74): the script's answer as pages to open (InstantLinksModel.results).
@_cdecl("argo_core_instant_links_results")
public func argo_core_instant_links_results(_ json: UnsafePointer<CChar>?, _ limit: Int32) -> UnsafeMutablePointer<CChar> {
    returned(InstantLinksModel.results(json: string(json), limit: Int(limit)))
}
