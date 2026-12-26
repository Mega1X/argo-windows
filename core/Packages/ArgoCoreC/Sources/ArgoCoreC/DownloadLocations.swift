import ArgoCore
import Foundation

/// Where downloads go (the Mac's Settings ▸ Profiles ▸ Download location): each profile's folder, or ask for each file.
/// settings.json keeps a folder only when it begins with "/", so a Windows path is there as "/C:/Users/…", and a share as
/// "//server/share"; the Mac's own folders are never used here, nor these there (settings sync leaves the key out).
public enum DownloadLocations {
    /// The profile a Chromium folder name ("Profile <id>") stands for; nil for Default.
    static func profileID(_ folder: String) -> UUID? {
        folder.hasPrefix("Profile ") ? UUID(uuidString: String(folder.dropFirst("Profile ".count))) : nil
    }

    /// The folder as Windows writes it; nil for none, or one that isn't Windows'.
    static func shown(_ location: DownloadLocation) -> String? {
        guard let kept = location.folder else { return nil }
        if kept.hasPrefix("//") { return kept.replacingOccurrences(of: "/", with: "\\") }
        let rest = Array(kept.dropFirst())
        guard rest.count >= 3, rest[0].isASCII, rest[0].isLetter, rest[1] == ":", rest[2] == "/" else { return nil }
        return String(rest).replacingOccurrences(of: "/", with: "\\")
    }

    /// "downloadFolder" "<profile>|<path>" (an empty path: the Downloads folder) or "downloadAsk" "<profile>|1".
    static func set(_ key: String, _ value: String, in s: inout AppSettings) -> Bool {
        guard let bar = value.firstIndex(of: "|") else { return false }
        let id = profileID(String(value[..<bar])), rest = String(value[value.index(after: bar)...])
        var location = s.downloadLocation(profileID: id)
        if key == "downloadAsk" {
            guard rest == "0" || rest == "1" else { return false }
            location.askWhereToSave = rest == "1"
        } else if rest.isEmpty {
            location.folder = nil
        } else {
            let slashes = rest.replacingOccurrences(of: "\\", with: "/")
            location.folder = slashes.hasPrefix("//") ? slashes : "/" + slashes
            guard shown(location) != nil else { return false }
        }
        s.setDownloadLocation(location, profileID: id)
        return true
    }
}

/// Where the profile's downloads go: "1" to ask for each file or "0", a tab, then the folder or nothing for Downloads.
@_cdecl("argo_core_download_location")
public func argo_core_download_location(_ json: UnsafePointer<CChar>?, _ profile: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let s = settingsLoaded(json.map { String(cString: $0) }).settings
    let location = s.downloadLocation(profileID: DownloadLocations.profileID(string(profile)))
    return returned("\(location.askWhereToSave ? "1" : "0")\t\(DownloadLocations.shown(location) ?? "")")
}

/// The profile's "New documents" app (ABI 109), "<id>\t<command's name>\t<address>", or "" for none.
@_cdecl("argo_core_new_document")
public func argo_core_new_document(_ json: UnsafePointer<CChar>?, _ profile: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let s = settingsLoaded(json.map { String(cString: $0) }).settings
    guard let app = s.newDocumentApp(profileID: DownloadLocations.profileID(string(profile))) else { return returned("") }
    return returned("\(app.rawValue)\t\(app.commandName)\t\(app.url)")
}

/// The question before Argo quits (the Mac's QuitPrompt), "title<TAB>detail<TAB>yes<TAB>no", or "" to quit at once.
@_cdecl("argo_core_quit_question")
public func argo_core_quit_question(_ json: UnsafePointer<CChar>?, _ downloadsRunning: Int32) -> UnsafeMutablePointer<CChar> {
    let s = settingsLoaded(json.map { String(cString: $0) }).settings
    switch QuitPrompt.on(source: .appMenu, downloadsRunning: downloadsRunning != 0, warnBeforeQuitting: s.warnBeforeQuitting) {
    case .none: return returned("")
    case .confirmQuit: return returned("Quit Argo?\t\tQuit\tCancel")
    case .downloadsInProgress:
        return returned("Downloads in progress\tThere are downloads in progress. Closing the application will cancel them."
            + "\tClose Argo\tKeep browsing")
    }
}
