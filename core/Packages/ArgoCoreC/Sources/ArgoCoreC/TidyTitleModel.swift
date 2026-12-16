import ArgoCore
import Foundation

/// Tidy Tab Titles (Arc Max's renamePinnedTabs, the Mac's TidyTitlesService) with Windows' on-device model: the Mac's
/// prompt for a tab just pinned, and the name its answer gives. The model runs in argo-model.exe on this PC.
public enum TidyTitleModel {
    /// The Mac asks for this JSON in words; Windows' model takes it as a schema.
    public static let schema = #"{"type":"object","properties":{"filtered":{"type":"string"},"rewritten":{"type":"string"}},"required":["filtered","rewritten"]}"#

    /// argo-model.exe's request for a tab pinned with `title` on `url`, as JSON: {"state": "ok", "instructions",
    /// "prompt", "schema", "shown"} ("shown": the title the row shows now), or {"state": "off"} until Settings ▸ Max
    /// turns Tidy Tab Titles on. `compact`: the Mac's second, shorter try after the prompt didn't fit.
    public static func request(settings: AppSettings, title: String, url: String, language: String, compact: Bool) -> String {
        guard settings.tidyTabTitles else { return AskModel.json(["state": "off"]) }
        return AskModel.json([
            "state": "ok", "instructions": TidyTitles.instructions(language: language),
            "prompt": TidyTitles.prompt(title: title, url: url, compact: compact), "schema": schema,
            "shown": TidyTitleRules.arc.tidy(title, url: url),
        ])
    }

    /// The name for the model's `output`, or "" for none: the Mac's candidates (the filtered title, and the short
    /// rewrite unless it's longer), the longest that fits in `room` characters of the row, else the shortest; never
    /// the title it already shows.
    public static func name(output: String, shown: String, room: Int) -> String {
        guard let object = AskModel.object(output),
              let filtered = object["filtered"] as? String, let rewritten = object["rewritten"] as? String else { return "" }
        let candidates = TidyTitles.candidates(.init(filtered: filtered, rewritten: rewritten))
        return TidyTitles.select(candidates.map { ($0, Double($0.count)) }, availableWidth: Double(room), shown: shown) ?? ""
    }
}

/// Tidy Tab Titles (ABI 71): argo-model.exe's request for a pinned tab (TidyTitleModel.request) for settings.json's
/// text.
@_cdecl("argo_core_tidy_title_request")
public func argo_core_tidy_title_request(_ settings: UnsafePointer<CChar>?, _ title: UnsafePointer<CChar>?,
                                         _ url: UnsafePointer<CChar>?, _ language: UnsafePointer<CChar>?,
                                         _ compact: Int32) -> UnsafeMutablePointer<CChar> {
    returned(TidyTitleModel.request(settings: settingsLoaded(settings.map { String(cString: $0) }).settings,
                                    title: string(title), url: string(url), language: string(language),
                                    compact: compact != 0))
}

/// Tidy Tab Titles (ABI 71): the name for the model's output (TidyTitleModel.name), "" for none.
@_cdecl("argo_core_tidy_title_name")
public func argo_core_tidy_title_name(_ output: UnsafePointer<CChar>?, _ shown: UnsafePointer<CChar>?, _ room: Int32)
    -> UnsafeMutablePointer<CChar> {
    returned(TidyTitleModel.name(output: string(output), shown: string(shown), room: Int(room)))
}
