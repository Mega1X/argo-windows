import ArgoCore
import Foundation

/// The cards beside a Gmail, Google Calendar or Notion Calendar favorite or pinned tab (the Mac's FavoritePreviewCard): the inbox's unread
/// mail, and what is left of today. The shell reads the source with the space's own sign-in, and only when the pointer rests
/// on the tab; nothing else is asked and nothing is kept on disk. The card is RecentPages' page.
enum SiteCards {
    /// Where a tab's card comes from: Gmail's feed of unread mail, or a hidden page of the calendar's embed with the script
    /// that reads it, as Join Meeting does.
    enum Source: Equatable {
        case feed(String)
        case page(String, script: String)
    }

    struct Asked: Decodable {
        var url: String
        var title: String
        var dark: Bool
        var now: Double
        var icon: String?
        /// The feed's HTTP status; 200 for a calendar.
        var status: Int
        /// The feed, or the calendar script's answer.
        var body: String
    }

    static func source(_ url: String, settings: AppSettings, now: Date = Date(), calendar: Calendar = .current) -> Source? {
        switch SidebarTabPreview.kind(for: url, settings: settings) {
        case .gmail: return GmailPreview.feedURL(for: url).map(Source.feed)
        case .calendar, .notionCalendar:
            let from = calendar.startOfDay(for: now)
            let to = calendar.date(byAdding: .day, value: 1, to: from) ?? now.addingTimeInterval(86_400)
            return CalendarPreview.embedURL(for: googleCalendar(url)).map { .page($0, script: CalendarPreview.fetchScript(from: from, to: to)) }
        default: return nil
        }
    }

    /// The calendar read for a tab: Notion Calendar shows the profile's Google one.
    private static func googleCalendar(_ url: String) -> String {
        NotionCalendarPreview.isNotionCalendar(url) ? NotionCalendarPreview.googleCalendar : url
    }

    static func state(_ asked: Asked, settings: AppSettings, locale: Locale = .current) -> RecentPages.State? {
        let now = Date(timeIntervalSince1970: asked.now)
        func card(_ rows: [(title: String, url: String, about: String)], empty: String, new: String, _ newURL: String?) -> RecentPages.State {
            RecentPages.State(title: asked.title, dark: asked.dark, tabs: rows.enumerated().map { n, row in
                RecentPages.Row(id: n + 1, title: row.title, url: row.url, age: row.about, icon: asked.icon ?? "")
            }, empty: empty, newLabel: new, newURL: newURL ?? asked.url)
        }
        switch SidebarTabPreview.kind(for: asked.url, settings: settings) {
        case .gmail:
            let new = GmailPreview.composeURL(for: asked.url)
            guard asked.status == 200, let inbox = GmailPreview.parse(asked.body) else {
                // Google sends an account it doesn't know to its sign-in page.
                let signedOut = asked.status == 401 || asked.status == 403 || (300..<400).contains(asked.status)
                return card([], empty: signedOut ? "Sign in to Gmail to see new mail here" : "Couldn’t read Gmail", new: "New Mail", new)
            }
            return card(inbox.mails.map { mail in
                let age = mail.received.map { FolderPreviews.age(now.timeIntervalSince($0)) }
                return (mail.subject.isEmpty ? "(No subject)" : mail.subject, mailLink(mail.link) ?? asked.url,
                        [mail.from, age ?? ""].filter { !$0.isEmpty }.joined(separator: " · "))
            }, empty: "No unread mail", new: "New Mail", new)
        case .calendar, .notionCalendar:
            let new = NotionCalendarPreview.isNotionCalendar(asked.url) ? NotionCalendarPreview.newEventURL
                : CalendarPreview.newEventURL(for: asked.url)
            switch CalendarPreview.parse(asked.body) {
            case .failed: return card([], empty: "Couldn’t read Google Calendar", new: "New Event", new)
            case .signedOut: return card([], empty: "Sign in to Google Calendar to see today here", new: "New Event", new)
            case .events(let events):
                let left = events.filter { $0.end > now }.sorted { ($0.allDay ? 0 : 1, $0.start) < ($1.allDay ? 0 : 1, $1.start) }
                return card(left.map { event in
                    let time = event.allDay ? "All day" : CalendarPreview.timeRange(event, locale: locale)
                    // A call that is on, or about to start, is what a click opens.
                    if let call = CalendarPreview.meetingToJoin(in: [event], now: now, timing: .tenMinutes)?.meetingURL.flatMap(webLink) {
                        return (event.title, call, time + " · Join call")
                    }
                    return (event.title, event.link.flatMap(webLink) ?? asked.url, time)
                }, empty: "Nothing more today", new: "New Event", new)
            }
        default: return nil
        }
    }

    /// The feed's link to a mail, which goes nowhere but Gmail.
    private static func mailLink(_ link: String?) -> String? {
        guard let link, var parts = URLComponents(string: link), parts.host == "mail.google.com",
              parts.scheme == "https" || parts.scheme == "http" else { return nil }
        parts.scheme = "https"
        return parts.string
    }

    private static func webLink(_ link: String) -> String? {
        guard let scheme = URL(string: link)?.scheme?.lowercased(), scheme == "https" || scheme == "http" else { return nil }
        return link
    }
}

/// Where the card of the tab at `url` is read (ABI 108): "feed\t<address>", "page\t<address>\t<script>", or "" for a site
/// without one or with its setting off.
@_cdecl("argo_core_site_card_source")
public func argo_core_site_card_source(_ settings: UnsafePointer<CChar>?, _ url: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    switch SiteCards.source(string(url), settings: settingsLoaded(settings.map { String(cString: $0) }).settings) {
    case .feed(let address): return returned("feed\t\(address)")
    case .page(let address, let script): return returned("page\t\(address)\t\(script)")
    case nil: return returned("")
    }
}

/// The card's page state from what its source answered, "" for a site without one.
@_cdecl("argo_core_site_card")
public func argo_core_site_card(_ settings: UnsafePointer<CChar>?, _ json: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    guard let asked = try? JSONDecoder().decode(SiteCards.Asked.self, from: Data(string(json).utf8)),
          let state = SiteCards.state(asked, settings: settingsLoaded(settings.map { String(cString: $0) }).settings),
          let data = try? JSONEncoder().encode(state) else { return returned("") }
    return returned(String(decoding: data, as: UTF8.self))
}
