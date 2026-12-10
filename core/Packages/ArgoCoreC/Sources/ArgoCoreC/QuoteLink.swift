import ArgoCore
import Foundation

/// Copy URL as Quote, the Mac's ⌃⇧⌘C (Arc's Edit ▸ Copy URL as Quote), from the bar on Windows: the page's selection
/// in curly quotes on one line, then the page's address without trackers and with a text fragment that scrolls to the
/// selection and marks it (CleanURL.quote, as PageCommands.copyURLAsQuote copies it). Nothing selected: nothing.
public enum QuoteLink {
    public static func text(selection: String, url: String) -> String? {
        CleanURL.quote(selection, url: url)
    }
}

/// Copy URL as Quote (ABI 45): the quote for `selection` on the page at `url`, or "" when nothing is selected.
@_cdecl("argo_core_quote_link")
public func argo_core_quote_link(_ selection: UnsafePointer<CChar>?, _ url: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(QuoteLink.text(selection: string(selection), url: string(url)) ?? "")
}
