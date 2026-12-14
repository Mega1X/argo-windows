import ArgoCore
import Foundation

/// Open Library… and View Media… (the Mac's Library, `LibraryPage` and `MediaLibrary` in ArgoCore). Windows has no
/// sidebar Library, so the window opens Argo's own page with the Mac's destinations that Windows has: Downloads,
/// Media, Archived tabs, Spaces and Boosts. Media lists the pictures and videos in the folders settings.json picks
/// (mediaFolders: Documents, Desktop, Screenshots and Downloads, Windows' own known folders), newest first, without
/// those taken off with Hide from Library (mediaHidden).
public enum WindowsLibrary {
    public static let pages: [LibraryPage] = [.downloads, .media, .archive, .spaces, .boosts]

    /// "id\ttitle\tone\tmany\tsearch prompt" a line, for each page in order: the nouns are itemSummary's.
    public static func pageLines() -> String {
        pages.map { page in
            let one = page.itemSummary(shown: 1, total: 1).split(separator: " ", maxSplits: 1).last.map(String.init) ?? ""
            let many = page.itemSummary(shown: 2, total: 2).split(separator: " ", maxSplits: 1).last.map(String.init) ?? ""
            return [page.rawValue, page.title, one, many, page.searchPrompt].joined(separator: "\t")
        }.joined(separator: "\n")
    }

    /// The folders settings.json picks, by id, a line each.
    public static func folders(_ settings: String?) -> String {
        settingsLoaded(settings).settings.mediaFolders.map(\.rawValue).joined(separator: "\n")
    }

    /// The media the page shows from `files` ("path\tseconds since 1970" lines), as "path\tseconds\tvideo (1/0)" lines:
    /// MediaLibrary.shown without the hidden ones, at most `limit`.
    public static func media(_ files: String, settings: String?, limit: Int) -> String {
        let hidden = Set(settingsLoaded(settings).settings.mediaHidden)
        let read = files.split(separator: "\n").compactMap { line -> MediaLibrary.File? in
            let parts = line.split(separator: "\t", omittingEmptySubsequences: false)
            guard parts.count == 2, let seconds = Double(parts[1]) else { return nil }
            // A dotted name is hidden on any system: Windows' paths end at a backslash, which Foundation reads as a
            // folder only on Windows.
            if parts[0].split(whereSeparator: { $0 == "\\" || $0 == "/" }).last?.hasPrefix(".") ?? true { return nil }
            return MediaLibrary.File(path: String(parts[0]), date: Date(timeIntervalSince1970: seconds))
        }
        return MediaLibrary.shown(read, query: "", hidden: hidden, limit: max(0, limit)).map { file in
            "\(file.path)\t\(Int64(file.date.timeIntervalSince1970))\t\(MediaLibrary.isVideo(file.path) ? 1 : 0)"
        }.joined(separator: "\n")
    }
}

/// Library (ABI 64): its pages, as WindowsLibrary.pageLines.
@_cdecl("argo_core_library_pages")
public func argo_core_library_pages() -> UnsafeMutablePointer<CChar> {
    returned(WindowsLibrary.pageLines())
}

/// The media folders settings.json picks (ABI 64).
@_cdecl("argo_core_library_folders")
public func argo_core_library_folders(_ settings: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(WindowsLibrary.folders(settings.map { String(cString: $0) }))
}

/// The media the Library shows (ABI 64), as WindowsLibrary.media.
@_cdecl("argo_core_library_media")
public func argo_core_library_media(_ files: UnsafePointer<CChar>?, _ settings: UnsafePointer<CChar>?,
                                    _ limit: Int32) -> UnsafeMutablePointer<CChar> {
    returned(WindowsLibrary.media(string(files), settings: settings.map { String(cString: $0) }, limit: Int(limit)))
}
