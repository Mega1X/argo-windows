import ArgoCore
import Foundation

/// The cards beside a Gmail, Outlook, Google Calendar or Notion Calendar tab (the Mac's FavoritePreviewCard, there only for
/// favorites and pinned tabs):
/// the inbox's unread mail, and what is left of today. The shell reads the source with the space's own sign-in when the pointer
/// rests on the tab, and a Google Calendar's every five minutes for its countdown; nothing is kept on disk. The card is
/// RecentPages' page.
enum SiteCards {
    /// Where a tab's card comes from: Gmail's feed of unread mail, or a hidden page of the calendar's embed with the script
    /// that reads it, as Join Meeting does, or a hidden page of Outlook whose own requests give the script its sign-in.
    enum Source: Equatable {
        case feed(String)
        case page(String, script: String)
        case outlook(String)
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
            return CalendarPreview.embedURL(for: googleCalendar(url)).map { .page($0, script: JoinMeeting.script(now: now, calendar: calendar)) }
        case .outlookMail, .outlookCalendar: return OutlookPreview.pageURL(for: url).map(Source.outlook)
        default: return nil
        }
    }

    /// The script that reads Outlook, once `params` (DevTools' Network.requestWillBeSent) is one of the page's own requests to
    /// its service: it asks the same service with the same sign-in. Nil for any other request.
    static func outlookScript(_ params: String, now: Date = Date(), calendar: Calendar = .current) -> String? {
        let object = try? JSONSerialization.jsonObject(with: Data(params.utf8)) as? [String: Any]
        guard let request = object?["request"] as? [String: Any], let url = request["url"] as? String,
              let service = OutlookPreview.service(fromRequest: url, headers: request["headers"] as? [String: String] ?? [:]) else { return nil }
        let from = calendar.startOfDay(for: now)
        let to = calendar.date(byAdding: .day, value: 1, to: from) ?? now.addingTimeInterval(86_400)
        return OutlookPreview.fetchScript(service: service.url, headers: service.headers, from: from, to: to)
    }

    /// Where the countdown on a Google Calendar tab is read, the same as its card; nil for another site or with it off.
    static func watched(_ url: String, settings: AppSettings) -> Source? {
        guard settings.liveCalendar, settings.calendarTimeToNextMeeting, CalendarPreview.isCalendar(url) else { return nil }
        return source(url, settings: AppSettings())
    }

    /// "12m" to the next meeting within the hour, "Now" while a call runs, "" otherwise.
    static func countdown(_ answer: String, now: Date = Date()) -> String {
        guard case .events(let events) = CalendarPreview.parse(answer) else { return "" }
        return CalendarPreview.timeToNext(in: events, now: now) ?? ""
    }

    /// The calendar read for a tab: Notion Calendar shows the profile's Google one.
    private static func googleCalendar(_ url: String) -> String {
        NotionCalendarPreview.isNotionCalendar(url) ? NotionCalendarPreview.googleCalendar : url
    }

    static func state(_ asked: Asked, settings: AppSettings, locale: Locale = .current, calendar: Calendar = .current)
        -> RecentPages.State? {
        let now = Date(timeIntervalSince1970: asked.now)
        func card(_ rows: [(title: String, url: String, about: String)], empty: String, new: String, _ newURL: String?) -> RecentPages.State {
            RecentPages.State(title: asked.title, dark: asked.dark, tabs: rows.enumerated().map { n, row in
                RecentPages.Row(id: n + 1, title: row.title, url: row.url, age: row.about, icon: asked.icon ?? "")
            }, empty: empty, newLabel: new, newURL: newURL ?? asked.url)
        }
        func inbox(_ mails: [GmailPreview.Mail], link: (String?) -> String?, new: String?) -> RecentPages.State {
            card(mails.map { mail in
                let age = mail.received.map { FolderPreviews.age(now.timeIntervalSince($0)) }
                return (mail.subject.isEmpty ? "(No subject)" : mail.subject, link(mail.link) ?? asked.url,
                        [mail.from, age ?? ""].filter { !$0.isEmpty }.joined(separator: " · "))
            }, empty: "No unread mail", new: "New Mail", new)
        }
        func today(_ events: [CalendarPreview.Event], new: String?) -> RecentPages.State {
            let left = events.filter { $0.end > now && ($0.start <= now || calendar.isDate($0.start, inSameDayAs: now)) }
                .sorted { ($0.allDay ? 0 : 1, $0.start) < ($1.allDay ? 0 : 1, $1.start) }
            return card(left.map { event in
                let time = event.allDay ? "All day" : CalendarPreview.timeRange(event, locale: locale)
                // A call that is on, or about to start, is what a click opens.
                if let call = CalendarPreview.meetingToJoin(in: [event], now: now, timing: .tenMinutes)?.meetingURL.flatMap(webLink) {
                    return (event.title, call, time + " · Join call")
                }
                return (event.title, event.link.flatMap(webLink) ?? asked.url, time)
            }, empty: "Nothing more today", new: "New Event", new)
        }
        switch SidebarTabPreview.kind(for: asked.url, settings: settings) {
        case .gmail:
            let new = GmailPreview.composeURL(for: asked.url)
            guard asked.status == 200, let feed = GmailPreview.parse(asked.body) else {
                // Google sends an account it doesn't know to its sign-in page.
                let signedOut = asked.status == 401 || asked.status == 403 || (300..<400).contains(asked.status)
                return card([], empty: signedOut ? "Sign in to Gmail to see new mail here" : "Couldn’t read Gmail", new: "New Mail", new)
            }
            return inbox(feed.mails, link: mailLink, new: new)
        case .calendar, .notionCalendar:
            let new = NotionCalendarPreview.isNotionCalendar(asked.url) ? NotionCalendarPreview.newEventURL
                : CalendarPreview.newEventURL(for: asked.url)
            switch CalendarPreview.parse(asked.body) {
            case .failed: return card([], empty: "Couldn’t read Google Calendar", new: "New Event", new)
            case .signedOut: return card([], empty: "Sign in to Google Calendar to see today here", new: "New Event", new)
            case .events(let events): return today(events, new: new)
            }
        case .outlookMail, .outlookCalendar:
            let mail = OutlookPreview.kind(for: asked.url) == .mail
            let new = mail ? OutlookPreview.composeURL(for: asked.url) : OutlookPreview.newEventURL(for: asked.url)
            let label = mail ? "New Mail" : "New Event"
            switch OutlookPreview.parse(asked.body, host: URLComponents(string: asked.url)?.host?.lowercased() ?? "") {
            case .failed: return card([], empty: "Couldn’t read Outlook", new: label, new)
            case .signedOut: return card([], empty: "Sign in to Outlook to see \(mail ? "new mail" : "today") here", new: label, new)
            case .read(let unread, let events): return mail ? inbox(unread.mails, link: { $0 }, new: new) : today(events, new: new)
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

private func line(_ source: SiteCards.Source?) -> String {
    switch source {
    case .feed(let address): return "feed\t\(address)"
    case .page(let address, let script): return "page\t\(address)\t\(script)"
    case .outlook(let address): return "outlook\t\(address)"
    case nil: return ""
    }
}

/// Where the card of the tab at `url` is read (ABI 108): "feed\t<address>", "page\t<address>\t<script>", "outlook\t<address>"
/// (ABI 110), or "" for a site without one or with its setting off.
@_cdecl("argo_core_site_card_source")
public func argo_core_site_card_source(_ settings: UnsafePointer<CChar>?, _ url: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(line(SiteCards.source(string(url), settings: settingsLoaded(settings.map { String(cString: $0) }).settings)))
}

/// Where the countdown on the calendar tab at `url` is read (ABI 110), as argo_core_site_card_source, "" for none.
@_cdecl("argo_core_calendar_watched")
public func argo_core_calendar_watched(_ settings: UnsafePointer<CChar>?, _ url: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(line(SiteCards.watched(string(url), settings: settingsLoaded(settings.map { String(cString: $0) }).settings)))
}

/// The countdown from the calendar script's answer, "" for none near.
@_cdecl("argo_core_calendar_countdown")
public func argo_core_calendar_countdown(_ answer: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(SiteCards.countdown(string(answer)))
}

/// The script to run in Outlook's hidden page once it sent the request DevTools tells of (ABI 110), "" until then.
@_cdecl("argo_core_outlook_script")
public func argo_core_outlook_script(_ params: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(SiteCards.outlookScript(string(params)) ?? "")
}

/// 1 when Outlook sent its hidden page to sign in.
@_cdecl("argo_core_outlook_signed_out")
public func argo_core_outlook_signed_out(_ url: UnsafePointer<CChar>?) -> Int32 { OutlookPreview.isSignIn(string(url)) ? 1 : 0 }

/// The card's page state from what its source answered, "" for a site without one.
@_cdecl("argo_core_site_card")
public func argo_core_site_card(_ settings: UnsafePointer<CChar>?, _ json: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    guard let asked = try? JSONDecoder().decode(SiteCards.Asked.self, from: Data(string(json).utf8)),
          let state = SiteCards.state(asked, settings: settingsLoaded(settings.map { String(cString: $0) }).settings),
          let data = try? JSONEncoder().encode(state) else { return returned("") }
    return returned(String(decoding: data, as: UTF8.self))
}
