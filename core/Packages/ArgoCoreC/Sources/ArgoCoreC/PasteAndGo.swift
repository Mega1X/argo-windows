import ArgoCore
import Foundation

/// Paste and Go, the Mac's ⌥⌘V (Ctrl+Alt+V on Windows) and its bar command (#610 on the Mac): the copied link opens
/// as a new tab and other text is searched (PasteAndGo.outcome); in a text field, Argo's own or a page's, it pastes
/// there. Whether the text is an address is TypedURL's, as the address bar decides it.
public enum PasteAndGoOutcome {
    /// "paste", "address\t<line>", "search\t<line>" or "nothing".
    public static func line(typing: Bool, clipboard: String?) -> String {
        switch PasteAndGo.outcome(typing: typing, clipboard: clipboard) {
        case .paste: return "paste"
        case .open(let text): return (TypedURL.looksLikeURL(text) ? "address\t" : "search\t") + text
        case .nothing: return "nothing"
        }
    }
}

/// Paste and Go (ABI 32): what Ctrl+Alt+V does with `clipboard` (NULL: no text on it), `typing` 1 when a text field
/// has the keys.
@_cdecl("argo_core_paste_and_go")
public func argo_core_paste_and_go(_ typing: Int32, _ clipboard: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(PasteAndGoOutcome.line(typing: typing != 0, clipboard: clipboard.map { String(cString: $0) }))
}
