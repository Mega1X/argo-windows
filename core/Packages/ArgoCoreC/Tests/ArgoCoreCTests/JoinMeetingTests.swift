import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// Join Meeting: Google Calendar pinned tabs and favorites to read, the script, and the call it joins.
struct JoinMeetingTests {
    typealias Tab = SidebarTabs.Tab

    @Test func calendarsInEverySpaceTheShownOneFirst() throws {
        var d = SidebarTabs.write([Tab(section: .pinned, id: nil, url: "https://calendar.google.com/calendar/u/1/r", title: "Cal"),
                                   Tab(section: .today, id: nil, url: "https://calendar.google.com/calendar/u/2/r", title: "Today")],
                                  into: SidebarDocument.fresh())
        let first = try #require(d.spaces.first?.id)
        let added = Spaces.adding(to: d)
        d = SidebarTabs.write([Tab(section: .favorite, id: nil, url: "https://calendar.google.com/calendar/r/week", title: "Cal"),
                               Tab(section: .pinned, id: nil, url: "https://example.com/", title: "E")],
                              into: added.document, space: added.id)
        #expect(JoinMeeting.calendars(d, shown: added.id.uuidString) == [
            .init(space: added.id.uuidString, embed: "https://calendar.google.com/calendar/u/0/embed"),
            .init(space: first.uuidString, embed: "https://calendar.google.com/calendar/u/1/embed"),
        ])
        #expect(JoinMeeting.calendars(SidebarDocument.fresh(), shown: "").isEmpty)
    }

    @Test func theCallOnNowElseTodaysNext() {
        let now = Date(timeIntervalSince1970: 1_800_000_000)
        func at(_ minutes: Double) -> String { ISO8601DateFormatter().string(from: now.addingTimeInterval(minutes * 60)) }
        let answer = """
            {"items":[{"summary":"Later","start":{"dateTime":"\(at(60))"},"end":{"dateTime":"\(at(90))"},"hangoutLink":"https://meet.google.com/later"},
            {"summary":"Lunch","start":{"dateTime":"\(at(-10))"},"end":{"dateTime":"\(at(20))"}},
            {"summary":"Standup","start":{"dateTime":"\(at(-5))"},"end":{"dateTime":"\(at(10))"},"hangoutLink":"https://meet.google.com/abc"}]}
            """
        var utc = Calendar(identifier: .gregorian)
        utc.timeZone = TimeZone(identifier: "UTC")!
        #expect(JoinMeeting.decide(answer, now: now, calendar: utc) == "join\thttps://meet.google.com/abc\tStandup")
        #expect(JoinMeeting.decide(answer, now: now.addingTimeInterval(30 * 60), calendar: utc)
            == "join\thttps://meet.google.com/later\tLater")
        #expect(JoinMeeting.decide(answer, now: now.addingTimeInterval(200 * 60), calendar: utc) == "none")
        #expect(JoinMeeting.decide(#"{"error":"status","status":401}"#, now: now) == "signedOut")
        #expect(JoinMeeting.decide("nonsense", now: now) == "failed")
    }

    @Test func theScriptReadsTodayAndTomorrow() {
        var utc = Calendar(identifier: .gregorian)
        utc.timeZone = TimeZone(identifier: "UTC")!
        let script = JoinMeeting.script(now: Date(timeIntervalSince1970: 1_800_000_000), calendar: utc)
        #expect(script.contains("timeMin: '2027-01-15T00:00:00Z'"))
        #expect(script.contains("timeMax: '2027-01-17T00:00:00Z'"))
        #expect(script.contains("gapi.client.request"))
    }

    @Test func theBarFindsIt() {
        for typed in ["join meeting", "join", "video call", "meeting"] {
            #expect(CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google).rows.first?.url
                == "joinNextMeeting", "\(typed)")
        }
    }

    @Test func throughTheCFunctions() {
        let p = argo_core_meeting_decide(#"{"items":[]}"#)
        defer { argo_core_free(p) }
        #expect(String(cString: p) == "none")
        let c = argo_core_meeting_calendars(nil, "")
        defer { argo_core_free(c) }
        #expect(String(cString: c) == "")
    }
}
