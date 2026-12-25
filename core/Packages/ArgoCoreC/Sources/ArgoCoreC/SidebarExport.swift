import ArgoCore
import Foundation

/// Every space's favorites, pinned tabs and folders as a Netscape bookmark file (the Mac's SidebarExport): the format Chrome,
/// Edge, Firefox and Argo itself read, and a plain nested list when opened in a browser. A space is a folder, its favorites a
/// "Favorites" folder inside it; split views give their panes to the folder they are in. Today tabs are left out.
public enum SidebarExport {
    public static func bookmarksHTML(_ document: SidebarDocument, date: String) -> String {
        let byID = Dictionary(document.items.map { ($0.id, $0) }, uniquingKeysWith: { first, _ in first })
        var out = """
        <!DOCTYPE NETSCAPE-Bookmark-file-1>
        <!-- Spaces and pinned tabs exported from Argo on \(escape(date)). -->
        <META HTTP-EQUIV="Content-Type" CONTENT="text/html; charset=UTF-8">
        <TITLE>Argo Spaces</TITLE>
        <H1>Argo Spaces</H1>
        <DL><p>

        """
        func line(_ depth: Int, _ s: String) { out += String(repeating: "    ", count: depth) + s + "\n" }
        func folder(_ name: String, created: Date, depth: Int, _ body: () -> Void) {
            line(depth, "<DT><H3 ADD_DATE=\"\(stamp(created))\">\(escape(name))</H3>")
            line(depth, "<DL><p>")
            body()
            line(depth, "</DL><p>")
        }
        // A damaged file could hold an item inside itself: each is written once on the way down.
        func items(under id: UUID, depth: Int, inside: Set<UUID> = []) {
            guard !inside.contains(id) else { return }
            for item in (byID[id]?.children ?? []).compactMap({ byID[$0] }) {
                if let tab = item.tab {
                    guard !item.isEmptyTab else { continue }
                    let url = tab.savedURL.isEmpty ? tab.url : tab.savedURL
                    line(depth, "<DT><A HREF=\"\(escape(url))\" ADD_DATE=\"\(stamp(item.createdAt))\">\(escape(item.displayTitle))</A>")
                } else if item.isSplit {
                    items(under: item.id, depth: depth, inside: inside.union([id]))
                } else if item.isFolder {
                    folder(item.displayTitle, created: item.createdAt, depth: depth) {
                        items(under: item.id, depth: depth + 1, inside: inside.union([id]))
                    }
                }
            }
        }
        let spaces = Dictionary(document.spaces.map { ($0.id, $0) }, uniquingKeysWith: { first, _ in first })
        for space in BlankWindow.spaceOrder(saved: document.spaceOrder, spaces: document.spaces).compactMap({ spaces[$0] }) {
            folder(space.title.isEmpty ? "Space" : space.title, created: space.createdAt, depth: 1) {
                if !(byID[space.favoritesContainerID]?.children ?? []).isEmpty {
                    folder("Favorites", created: space.createdAt, depth: 2) { items(under: space.favoritesContainerID, depth: 3) }
                }
                items(under: space.pinnedContainerID, depth: 2)
            }
        }
        return out + "</DL><p>\n"
    }

    private static func stamp(_ date: Date) -> Int { Int(date.timeIntervalSince1970) }

    private static func escape(_ s: String) -> String {
        s.replacingOccurrences(of: "&", with: "&amp;").replacingOccurrences(of: "<", with: "&lt;")
            .replacingOccurrences(of: ">", with: "&gt;").replacingOccurrences(of: "\"", with: "&quot;")
    }
}

/// sidebar.json's spaces as a bookmarks file, `date` in its heading (ABI 104).
@_cdecl("argo_core_sidebar_export")
public func argo_core_sidebar_export(_ json: UnsafePointer<CChar>?, _ date: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(SidebarExport.bookmarksHTML(document(json), date: string(date)))
}
