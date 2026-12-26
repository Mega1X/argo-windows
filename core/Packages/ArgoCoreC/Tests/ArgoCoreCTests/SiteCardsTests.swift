import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// The cards beside Gmail and Google Calendar.
struct SiteCardsTests {
    private let now = Date(timeIntervalSince1970: 1_800_000_000)
    private let mail = "https://mail.google.com/mail/u/1/#inbox"
    private let calendar = "https://calendar.google.com/calendar/u/0/r"

    private func asked(_ url: String, status: Int = 200, _ body: String) -> SiteCards.Asked {
        SiteCards.Asked(url: url, title: "Tab", dark: false, now: now.timeIntervalSince1970, icon: "data:x", status: status, body: body)
    }

    private func at(_ minutes: Double) -> String { ISO8601DateFormatter().string(from: now.addingTimeInterval(minutes * 60)) }

    @Test func theSourceIsTheAccountsOwn() {
        #expect(SiteCards.source(mail, settings: AppSettings()) == .feed("https://mail.google.com/mail/u/1/feed/atom"))
        guard case .page(let embed, let script) = SiteCards.source(calendar, settings: AppSettings()) else { Issue.record("no page"); return }
        #expect(embed == "https://calendar.google.com/calendar/u/0/embed" && script.contains("primary/events"))
        #expect(SiteCards.source("https://mail.google.com.example.com/", settings: AppSettings()) == nil)
        #expect(SiteCards.source("https://linear.app/argo", settings: AppSettings()) == nil)
    }

    @Test func notionCalendarShowsTheGoogleOne() throws {
        let notion = "https://calendar.notion.so/"
        guard case .page(let embed, _) = SiteCards.source(notion, settings: AppSettings()) else { Issue.record("no page"); return }
        #expect(embed == "https://calendar.google.com/calendar/u/0/embed")
        let card = try #require(SiteCards.state(asked(notion, #"{"items": []}"#), settings: AppSettings()))
        #expect(card.newURL == "https://calendar.notion.so/event/create" && card.empty == "Nothing more today")
        let off = SettingsPage.setting("notionCalendarPreviews", to: "0", in: nil)
        #expect(SiteCards.source(notion, settings: settingsLoaded(off).settings) == nil)
    }

    @Test func aSettingOffAsksNothing() {
        let noMail = SettingsPage.setting("favoritePreviews", to: "0", in: nil)
        let noCalendar = SettingsPage.setting("calendarHoverPreview", to: "0", in: nil)
        #expect(SettingsPage.rows(noMail).first { $0.key == "favoritePreviews" }?.value == "0")
        #expect(SettingsPage.rows(noCalendar).first { $0.key == "calendarHoverPreview" }?.value == "0")
        #expect(SiteCards.source(mail, settings: settingsLoaded(noMail).settings) == nil)
        #expect(SiteCards.source(calendar, settings: settingsLoaded(noCalendar).settings) == nil)
        // On again brings it back, Live Calendar turned off on a Mac or not.
        let on = SettingsPage.setting("calendarHoverPreview", to: "1", in: #"{"liveCalendar": false}"#)
        #expect(SiteCards.source(calendar, settings: settingsLoaded(on).settings) != nil)
    }

    @Test func unreadMailIsListed() throws {
        let feed = """
            <?xml version="1.0"?><feed><fullcount>3</fullcount>
            <entry><title>Tea &amp; oars</title><link rel="alternate" href="http://mail.google.com/mail/u/1?message_id=a&amp;view=conv"/>\
            <issued>\(at(-120))</issued><author><name>Ada</name></author></entry>
            <entry><title></title><link href="https://evil.example/"/><author><name>Bo</name></author></entry></feed>
            """
        let card = try #require(SiteCards.state(asked(mail, feed), settings: AppSettings()))
        #expect(card.tabs.map(\.title) == ["Tea & oars", "(No subject)"] && card.tabs.map(\.age) == ["Ada · 2 hours ago", "Bo"])
        #expect(card.tabs.map(\.url) == ["https://mail.google.com/mail/u/1?message_id=a&view=conv", mail])
        #expect(card.newURL == "https://mail.google.com/mail/u/1/#inbox?compose=new" && card.newLabel == "New Mail")
    }

    @Test(arguments: [(200, "<feed></feed>", "No unread mail"), (401, "", "Sign in to Gmail to see new mail here"),
                      (302, "", "Sign in to Gmail to see new mail here"), (0, "", "Couldn’t read Gmail"),
                      (200, "<html></html>", "Couldn’t read Gmail")])
    func anInboxWithNothingToListSaysWhy(_ status: Int, _ body: String, _ said: String) {
        let card = SiteCards.state(asked(mail, status: status, body), settings: AppSettings())
        #expect(card?.tabs.isEmpty == true && card?.empty == said)
    }

    @Test func theRestOfTodayIsListed() throws {
        func event(_ title: String, _ from: Double, _ to: Double, _ more: String = "") -> String {
            #"{"summary": "\#(title)", "start": {"dateTime": "\#(at(from))"}, "end": {"dateTime": "\#(at(to))"}, "htmlLink": "https://www.google.com/calendar/event?eid=\#(title)"\#(more)}"#
        }
        let call = #", "hangoutLink": "https://meet.google.com/abc""#
        let body = #"{"items": ["# + [event("Past", -90, -30), event("Later", 120, 150, call), event("Soon", 5, 30, call),
                                      event("Script", 200, 210).replacingOccurrences(of: "https://www", with: "javascript://www")]
            .joined(separator: ", ") + "]}"
        let card = try #require(SiteCards.state(asked(calendar, body), settings: AppSettings()))
        #expect(card.tabs.map(\.title) == ["Soon", "Later", "Script"])
        #expect(card.tabs.map(\.url) == ["https://meet.google.com/abc", "https://www.google.com/calendar/event?eid=Later", calendar])
        #expect(card.tabs[0].age.hasSuffix(" · Join call") && !card.tabs[1].age.contains("Join"))
        #expect(card.newURL == "https://calendar.google.com/calendar/u/0/r/eventedit")
    }

    @Test(arguments: [(#"{"items": []}"#, "Nothing more today"), (#"{"error": "status", "status": 401}"#, "Sign in to Google Calendar to see today here"),
                      ("", "Couldn’t read Google Calendar")])
    func aDayWithNothingToListSaysWhy(_ body: String, _ said: String) {
        let card = SiteCards.state(asked(calendar, body), settings: AppSettings())
        #expect(card?.tabs.isEmpty == true && card?.empty == said)
    }

    @Test func theCountdownIsItsOwnSetting() {
        guard case .page(let embed, _) = SiteCards.watched(calendar, settings: AppSettings()) else { Issue.record("no page"); return }
        #expect(embed == "https://calendar.google.com/calendar/u/0/embed" && SiteCards.watched(mail, settings: AppSettings()) == nil)
        let noCard = SettingsPage.setting("calendarHoverPreview", to: "0", in: nil)
        #expect(SiteCards.watched(calendar, settings: settingsLoaded(noCard).settings) != nil)
        let off = settingsLoaded(SettingsPage.setting("calendarTimeToNextMeeting", to: "0", in: nil)).settings
        #expect(SiteCards.watched(calendar, settings: off) == nil && SiteCards.source(calendar, settings: off) != nil)
        // From a Mac's Live Calendar off, only the one asked for comes on.
        let one = settingsLoaded(SettingsPage.setting("calendarTimeToNextMeeting", to: "1", in: #"{"liveCalendar": false}"#)).settings
        #expect(SiteCards.watched(calendar, settings: one) != nil && SiteCards.source(calendar, settings: one) == nil)
        let other = settingsLoaded(SettingsPage.setting("calendarHoverPreview", to: "1", in: #"{"liveCalendar": false}"#)).settings
        #expect(SiteCards.watched(calendar, settings: other) == nil)
    }

    @Test func theCountdownSaysHowLong() {
        func said(_ from: Double, _ to: Double, _ more: String = "") -> String {
            SiteCards.countdown(#"{"items": [{"summary": "S", "start": {"dateTime": "\#(at(from))"}, "end": {"dateTime": "\#(at(to))"}\#(more)}]}"#, now: now)
        }
        #expect(said(12, 30) == "12m" && said(-5, 30, #", "hangoutLink": "https://meet.google.com/a""#) == "Now")
        #expect(said(90, 120) == "" && said(-30, -5) == "" && SiteCards.countdown("", now: now) == "")
    }

    private let outlook = "https://outlook.live.com/mail/0/"

    @Test func outlookIsAskedAsItsPageAsks() throws {
        #expect(SiteCards.source(outlook, settings: AppSettings()) == .outlook(outlook))
        #expect(SiteCards.source("https://outlook.office.com/calendar/", settings: AppSettings()) == .outlook("https://outlook.office.com/mail/"))
        for key in ["outlookMailPreviews", "outlookCalendarPreviews"] {
            let off = settingsLoaded(SettingsPage.setting(key, to: "0", in: nil)).settings
            #expect(SiteCards.source(key == "outlookMailPreviews" ? outlook : "https://outlook.live.com/calendar/0/", settings: off) == nil)
        }
        func sent(_ url: String, _ headers: String) -> String { #"{"requestId": "1", "request": {"url": "\#(url)", "headers": \#(headers)}}"# }
        let service = "https://outlook.live.com/owa/0/service.svc?action=GetFolder"
        let script = try #require(SiteCards.outlookScript(sent(service, #"{"Authorization": "Bearer abc", "Accept": "*/*"}"#), now: now))
        #expect(script.contains("Bearer abc") && !script.contains("*/*") && script.contains("FindItem"))
        #expect(SiteCards.outlookScript(sent(service, "{}"), now: now) == nil && SiteCards.outlookScript("", now: now) == nil)
        #expect(SiteCards.outlookScript(sent("https://evil.example/owa/0/service.svc", #"{"Authorization": "a"}"#), now: now) == nil)
    }

    @Test func outlookListsMailAndToday() throws {
        let body = """
            {"mail": {"Body": {"ResponseMessages": {"Items": [{"RootFolder": {"Items": [{"ItemId": {"Id": "a="}, "Subject": "Oars",
              "From": {"Mailbox": {"Name": "Ada"}}, "DateTimeReceived": "\(at(-120))"}]}}]}}},
             "calendar": {"Body": {"Items": [{"Subject": "Standup", "Start": "\(at(5))", "End": "\(at(30))", "OnlineMeetingJoinUrl": "https://teams.microsoft.com/l/x"}]}}}
            """
        let mail = try #require(SiteCards.state(asked(outlook, body), settings: AppSettings()))
        #expect(mail.tabs.map(\.title) == ["Oars"] && mail.tabs[0].age == "Ada · 2 hours ago" && mail.newLabel == "New Mail")
        #expect(mail.tabs[0].url == "https://outlook.live.com/owa/?ItemID=a%3D&exvsurl=1&viewmodel=ReadMessageItem")
        let day = try #require(SiteCards.state(asked("https://outlook.live.com/calendar/0/", body), settings: AppSettings()))
        #expect(day.tabs.map(\.url) == ["https://teams.microsoft.com/l/x"] && day.newURL == "https://outlook.live.com/calendar/0/deeplink/compose")
        #expect(SiteCards.state(asked(outlook, #"{"status": 401}"#), settings: AppSettings())?.empty == "Sign in to Outlook to see new mail here")
        #expect(SiteCards.state(asked(outlook, status: 0, ""), settings: AppSettings())?.empty == "Couldn’t read Outlook")
    }

    @Test func tomorrowStaysOffTheCard() throws {
        let body = #"{"items": [{"summary": "Tomorrow", "start": {"dateTime": "\#(at(24 * 60))"}, "end": {"dateTime": "\#(at(25 * 60))"}}]}"#
        #expect(try #require(SiteCards.state(asked(calendar, body), settings: AppSettings())).tabs.isEmpty)
    }
}
