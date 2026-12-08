import ArgoCore
import Foundation

/// Copy URL as Markdown, the Mac's ⌥⇧⌘C (Ctrl+Alt+Shift+C on Windows) and its bar command: "[title](address)", the
/// title as the sidebar names the tab (SidebarItem.displayTitle: its own name, else the page's title, else the host)
/// and the address without trackers (CleanURL), as AppDelegate's copyURLMarkdown copies it.
public enum MarkdownLink {
    public static func text(name: String, title: String, url: String) -> String {
        var item = SidebarItem.tab(url, title: title, parent: nil)
        if !name.isEmpty { item.title = name }
        return "[\(item.displayTitle)](\(CleanURL.withoutTrackers(url)))"
    }
}

/// Copy URL as Markdown (ABI 33): the link for a tab named `name` (empty: none) showing `title` at `url`.
@_cdecl("argo_core_markdown_link")
public func argo_core_markdown_link(_ name: UnsafePointer<CChar>?, _ title: UnsafePointer<CChar>?,
                                    _ url: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(MarkdownLink.text(name: string(name), title: string(title), url: string(url)))
}
