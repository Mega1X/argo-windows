import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

@Suite("Sleeping tabs")
struct TabSleepTests {
    private let hour: TimeInterval = 3600

    private func page(_ hidden: TimeInterval?, _ flags: Set<String> = [], url: String = "https://a.example/") -> TabSleep.Page {
        TabSleep.Page(hidden: hidden, url: url, flags: flags)
    }

    private func asked(_ pages: [TabSleep.Page], _ settings: AppSettings = AppSettings(), memoryLoad: Int = 40,
                       sinceSweep: TimeInterval? = nil, testAfter: TimeInterval? = nil) -> [Int] {
        TabSleep.pass(pages, settings: settings, memoryLoad: memoryLoad, sinceSweep: sinceSweep, testAfter: testAfter).asked.map(\.index)
    }

    @Test func fourHoursOutOfSightAndNotAmongTheTenUsedLast() {
        // The shown tab and nine recent ones take the ten places.
        let recent = [page(nil)] + (1...9).map { page(Double($0) * 60) }
        #expect(asked(recent + [page(5 * hour), page(6 * hour), page(3 * hour)]) == [11, 10])
        #expect(asked([page(nil), page(5 * hour)]).isEmpty)
    }

    @Test func aShorterTimeClosesRecentOnesToo() {
        var s = AppSettings()
        s.tabSleepAfter = .fifteenMinutes
        #expect(asked([page(nil), page(20 * 60), page(60)], s) == [1])
        s.tabSleepTimerEnabled = false
        #expect(asked([page(nil), page(20 * 60)], s).isEmpty)
    }

    @Test func aPageInUseStaysAwake() {
        for flag in ["loading", "capturing", "devTools", "split", "peek", "waiting"] {
            #expect(asked([page(nil), page(100, [flag])], testAfter: 10).isEmpty, "\(flag)")
        }
        #expect(asked([page(nil), page(100, url: "data:text/html,x"), page(100)], testAfter: 10) == [2])
    }

    @Test func shortOfMemoryTheLongestHiddenGo() {
        var s = AppSettings()
        s.tabSleepOnMemoryPressure = true
        let pages = [page(nil)] + (1...12).map { page(Double($0) * 600) }
        #expect(asked(pages, s).isEmpty)
        #expect(asked(pages, s, memoryLoad: 92) == [12, 11, 10])
        #expect(asked(pages, s, memoryLoad: 98).count == 9)
        #expect(asked(pages, s, memoryLoad: 92, sinceSweep: 60).isEmpty)
        #expect(TabSleep.pass(pages, settings: s, memoryLoad: 92, sinceSweep: 120).swept)
        s.tabSleepOnMemoryPressure = false
        #expect(asked(pages, s, memoryLoad: 98).isEmpty)
    }

    @Test func aSiteKeptActiveIsNeverAskedByTheClock() throws {
        let kept = try #require(SettingsPage.setting("keepActiveSite", to: "https://mail.example/inbox", in: nil))
        let s = settingsLoaded(kept).settings
        #expect(s.keepsActive(url: "https://mail.example/"))
        #expect(asked([page(nil), page(100, url: "https://mail.example/"), page(90)], s, testAfter: 10) == [2])
        // The same again takes it off.
        let off = try #require(SettingsPage.setting("keepActiveSite", to: "https://mail.example/", in: kept))
        #expect(argo_core_keeps_active(kept, "https://mail.example/x") == 1 && argo_core_keeps_active(off, "https://mail.example/x") == 0)
        #expect(!settingsLoaded(off).settings.keepsActive(url: "https://mail.example/"))
        #expect(SettingsPage.setting("keepActiveSite", to: "data:text/html,x", in: nil) == nil)
    }

    @Test func callsAreReadFromChromiumsCount() {
        #expect(TabSleep.refusal(metrics: #"{"metrics":[{"name":"Nodes","value":4},{"name":"RTCPeerConnections","value":1}]}"#) == "call")
        #expect(TabSleep.refusal(metrics: #"{"metrics":[{"name":"RTCPeerConnections","value":0}]}"#) == "")
        #expect(TabSleep.refusal(metrics: #"{"metrics":[]}"#) == "no reply")
        #expect(TabSleep.refusal(metrics: "") == "no reply")
    }

    @Test func settingsPageHasTheMacsMemoryRows() throws {
        let rows = SettingsPage.rows(nil).filter { $0.section == "Memory" }
        #expect(rows.map(\.key) == ["tabSleepTimerEnabled", "tabSleepAfter", "tabSleepOnMemoryPressure"])
        #expect(rows.map(\.value) == ["1", "fourHours", "0"])
        for (key, value) in [("tabSleepTimerEnabled", "0"), ("tabSleepAfter", "oneHour"), ("tabSleepOnMemoryPressure", "1")] {
            let changed = try #require(SettingsPage.setting(key, to: value, in: nil))
            #expect(SettingsPage.rows(changed).first { $0.key == key }?.value == value)
        }
        #expect(SettingsPage.setting("tabSleepAfter", to: "never", in: nil) == nil)
    }

    @Test func theCInterfaceGivesThePassAndTheProbe() {
        func take(_ p: UnsafeMutablePointer<CChar>) -> String { defer { argo_core_free(p) }; return String(cString: p) }
        #expect(take(argo_core_tab_sleep(nil, "-1\t\thttps://a.example/\n30\t\thttps://b.example/\n30\tloading\thttps://c.example/", 40, -1, 5)) == "0\n1\ttimer")
        #expect(take(argo_core_tab_sleep_probe("mark:", 3)).contains("console.log('mark:3\\t'"))
        #expect(take(argo_core_tab_sleep_refusal("{}")) == "no reply")
    }
}
