import ArgoCore
import Foundation

/// Tidy Downloads (Arc Max's renameDownloads, the Mac's TidyDownloadsService) with Windows' on-device model: Arc's
/// prompt for a finished download, and the file name its answer gives. The model runs in argo-model.exe on this PC.
public enum TidyDownloadModel {
    /// The Mac's guided answer (TidyDownloadAnswer.newName) as Windows' model takes it.
    public static let schema = #"{"type":"object","properties":{"newName":{"type":"string","description":"The new filename"}},"required":["newName"]}"#

    /// argo-model.exe's request for a download finished as `file`, from a tab with `title` on `url` (empty when
    /// unknown) and downloaded from `downloadURL`, as JSON: {"state": "ok", "instructions", "prompt", "schema"}, or
    /// {"state": "off"} until Settings ▸ Max turns Tidy Downloads on.
    public static func request(settings: AppSettings, file: String, title: String, url: String, downloadURL: String,
                               language: String) -> String {
        guard settings.tidyDownloads else { return AskModel.json(["state": "off"]) }
        let source = url.isEmpty && title.isEmpty ? nil : TidyDownloads.Source(tab: TabData(url: url, title: title))
        let input = TidyDownloads.Request(file: file, source: source, downloadURL: downloadURL, language: language)
        return AskModel.json([
            "state": "ok", "instructions": TidyDownloads.instructions(for: input),
            "prompt": TidyDownloads.prompt(input), "schema": schema,
        ])
    }

    /// The file's new name for the model's `output`, keeping `original`'s extension, or "" when it isn't usable.
    public static func name(output: String, original: String) -> String {
        guard let object = AskModel.object(output), let newName = object["newName"] as? String else { return "" }
        return TidyDownloads.clean(newName, original: original) ?? ""
    }

    /// The first free name in the folder for `name` ("Report (1).pdf" …), "" when none of them is.
    public static func unique(_ name: String, taken: (String) -> Bool) -> String {
        TidyDownloads.unique(name, existing: taken) ?? ""
    }
}

/// Tidy Downloads (ABI 72): argo-model.exe's request for a finished download (TidyDownloadModel.request).
@_cdecl("argo_core_tidy_download_request")
public func argo_core_tidy_download_request(_ settings: UnsafePointer<CChar>?, _ file: UnsafePointer<CChar>?,
                                            _ title: UnsafePointer<CChar>?, _ url: UnsafePointer<CChar>?,
                                            _ downloadURL: UnsafePointer<CChar>?, _ language: UnsafePointer<CChar>?)
    -> UnsafeMutablePointer<CChar> {
    returned(TidyDownloadModel.request(settings: settingsLoaded(settings.map { String(cString: $0) }).settings,
                                       file: string(file), title: string(title), url: string(url),
                                       downloadURL: string(downloadURL), language: string(language)))
}

/// Tidy Downloads (ABI 72): the new file name for the model's output (TidyDownloadModel.name), "" for none.
@_cdecl("argo_core_tidy_download_name")
public func argo_core_tidy_download_name(_ output: UnsafePointer<CChar>?, _ original: UnsafePointer<CChar>?)
    -> UnsafeMutablePointer<CChar> {
    returned(TidyDownloadModel.name(output: string(output), original: string(original)))
}
