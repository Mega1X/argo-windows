import ArgoCore
import Foundation

/// The Mac's Join Meeting (Arc's "Join next video conference", ⌃⌘J; the bar here): the call on now, else the next one
/// today, from a Google Calendar pinned tab or favorite, read as the Mac's LiveCalendarClient reads it (CalendarPreview):
/// a hidden page of the calendar's embed, in its space's profile, asks the Calendar API through the page's own
/// signed-in client. Nothing leaves this PC but that request to Google, made with the space's own sign-in.
public enum JoinMeeting {
    public struct Calendar: Equatable, Sendable {
        public var space: String
        public var embed: String
    }

    /// The calendars to read: each pinned tab or favorite on calendar.google.com, one per space and account, the
    /// shown space's first, then the spaces in sidebar order.
    public static func calendars(_ document: SidebarDocument, shown: String) -> [Calendar] {
        var found: [Calendar] = []
        let spaces = document.spaces.sorted { a, b in
            (a.id.uuidString == shown ? 0 : 1) < (b.id.uuidString == shown ? 0 : 1)
        }
        for space in spaces {
            for tab in SidebarTabs.read(document, space: space.id) where tab.section != .today {
                guard let embed = CalendarPreview.embedURL(for: tab.url) else { continue }
                let calendar = Calendar(space: space.id.uuidString, embed: embed)
                if !found.contains(calendar) { found.append(calendar) }
            }
        }
        return found
    }

    /// The hidden page's script: today and tomorrow, from the start of today.
    public static func script(now: Date = Date(), calendar: Foundation.Calendar = .current) -> String {
        let from = calendar.startOfDay(for: now)
        let to = calendar.date(byAdding: .day, value: 2, to: from) ?? now.addingTimeInterval(2 * 86400)
        return CalendarPreview.fetchScript(from: from, to: to)
    }

    /// What the script's answer gives: "join\t<call>\t<title>", "none", "signedOut" or "failed".
    public static func decide(_ answer: String, now: Date = Date(), calendar: Foundation.Calendar = .current) -> String {
        switch CalendarPreview.parse(answer) {
        case .failed: return "failed"
        case .signedOut: return "signedOut"
        case .events(let events):
            guard let call = CalendarPreview.nextCall(in: events, now: now, calendar: calendar), let url = call.meetingURL
            else { return "none" }
            return "join\t\(url)\t\(call.title.replacingOccurrences(of: "\t", with: " "))"
        }
    }
}

/// Join Meeting (ABI 81): sidebar.json's text (NULL: none) and the shown space's id; the calendars as lines
/// "<space>\t<embed>".
@_cdecl("argo_core_meeting_calendars")
public func argo_core_meeting_calendars(_ sidebar: UnsafePointer<CChar>?, _ shown: UnsafePointer<CChar>?)
    -> UnsafeMutablePointer<CChar> {
    returned(JoinMeeting.calendars(document(sidebar), shown: string(shown)).map { "\($0.space)\t\($0.embed)" }
        .joined(separator: "\n"))
}

/// The hidden page's script for now.
@_cdecl("argo_core_meeting_script")
public func argo_core_meeting_script() -> UnsafeMutablePointer<CChar> {
    returned(JoinMeeting.script())
}

/// The script's answer, decided now: as JoinMeeting.decide.
@_cdecl("argo_core_meeting_decide")
public func argo_core_meeting_decide(_ answer: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(JoinMeeting.decide(string(answer)))
}
