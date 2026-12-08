import ArgoCore
import Foundation

/// Save Page As, the Mac's ⇧⌘S (PageCommands.savePageAs): the dialog suggests the page's title as an MHTML file, the
/// whole page in one file (Page.captureSnapshot); a name ending in .html or .htm saves the page's HTML only, as the
/// Mac's format menu does for "Page Source". The Mac's name takes out "/" and ":"; Windows' file names can't hold
/// \ * ? " < > | or control characters either, nor end in a dot or a space, so those go too.
public enum SavePage {
    public static func fileName(title: String) -> String {
        let forbidden = Set("/:\\*?\"<>|")
        var base = String(title.map { forbidden.contains($0) || $0.isASCII && ($0.asciiValue ?? 32) < 32 ? "-" : $0 })
        while let last = base.last, last == "." || last == " " { base.removeLast() }
        base = base.trimmingCharacters(in: .whitespaces)
        if base.count > 120 { base = String(base.prefix(120)).trimmingCharacters(in: .whitespaces) }
        return (base.isEmpty ? "Page" : base) + ".mhtml"
    }

    /// Whether `path` takes the whole page in one file (MHTML) rather than its HTML only.
    public static func singleFile(path: String) -> Bool {
        let p = path.lowercased()
        return !(p.hasSuffix(".html") || p.hasSuffix(".htm"))
    }
}

/// Save Page As (ABI 40): the file name the dialog suggests for a page titled `title`.
@_cdecl("argo_core_save_page_name")
public func argo_core_save_page_name(_ title: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(SavePage.fileName(title: string(title)))
}

/// Save Page As (ABI 40): 1 when `path` saves the whole page as MHTML, 0 for its HTML only.
@_cdecl("argo_core_save_page_single_file")
public func argo_core_save_page_single_file(_ path: UnsafePointer<CChar>?) -> Int32 {
    SavePage.singleFile(path: string(path)) ? 1 : 0
}
