import ArgoCore
import Foundation

/// The card beside a favorite or pinned tab on Linear, Notion, Figma or Confluence (the Mac's RecentPagesPreview): the pages
/// visited there, the latest first, from this PC's history alone. It has the folder preview's page, without its field.
enum RecentPages {
    struct Asked: Decodable {
        var url: String
        var title: String
        var dark: Bool
        var now: Double
        /// The tab's own icon, which every page of its site shares.
        var icon: String?
    }

    struct Row: Encodable, Equatable {
        /// Its place, from 1; 0 is the new page.
        var id: Int
        var title: String
        var url: String
        var age: String
        var icon: String
    }

    struct State: Encodable, Equatable {
        var title: String
        var dark: Bool
        var tabs: [Row]
        /// Said with no pages to list.
        var empty: String
        var newLabel: String
        var newURL: String
    }

    static func state(_ asked: Asked, settings: AppSettings, history: [HistoryEntry]) -> State? {
        guard settings.recentPagesPreviews, let site = RecentPagesPreview.site(for: asked.url) else { return nil }
        let pages = RecentPagesPreview.pages(for: asked.url, history: history)
        return State(title: asked.title, dark: asked.dark, tabs: pages.enumerated().map { n, page in
            Row(id: n + 1, title: page.title, url: page.url,
                age: FolderPreviews.age(asked.now - page.lastVisit.timeIntervalSince1970), icon: asked.icon ?? "")
        }, empty: site.emptyText, newLabel: site.newLabel, newURL: site.newURL)
    }
}

/// The card's page state for the tab in `json`, "" for a site without one or with the setting off (ABI 106).
@_cdecl("argo_core_recent_pages")
public func argo_core_recent_pages(_ settings: UnsafePointer<CChar>?, _ json: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    guard let asked = try? JSONDecoder().decode(RecentPages.Asked.self, from: Data(string(json).utf8)),
          let state = RecentPages.state(asked, settings: settingsLoaded(settings.map { String(cString: $0) }).settings,
                                        history: History.newestFirst()),
          let data = try? JSONEncoder().encode(state) else { return returned("") }
    return returned(String(decoding: data, as: UTF8.self))
}
