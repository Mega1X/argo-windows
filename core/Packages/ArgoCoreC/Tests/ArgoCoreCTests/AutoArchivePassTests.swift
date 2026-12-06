import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// The archive clock on Windows: Today tabs left unused go, as on the Mac.
struct AutoArchivePassTests {
    typealias Tab = SidebarTabs.Tab

    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    let now = Date(timeIntervalSince1970: 1_800_000_000)

    func document() -> SidebarDocument {
        let hour: TimeInterval = 3600
        return SidebarTabs.write([Tab(section: .pinned, id: nil, url: "https://p.example/", title: "P", lastActive: now - 100 * hour),
                                  Tab(section: .today, id: nil, url: "https://old.example/", title: "Old", lastActive: now - 13 * hour),
                                  Tab(section: .today, id: nil, url: "https://new.example/", title: "New", lastActive: now - 1 * hour)],
                                 into: SidebarDocument.fresh())
    }

    @Test func todayTabsUnusedForTwelveHoursGo() {
        let due = AutoArchivePass.due(document(), settings: AppSettings(), selected: [], now: now)
        #expect(due.map(\.url) == ["https://old.example/"])
        #expect(due.first?.title == "Old")
    }

    @Test func theShownTabAndAnyTabUnderNeverStay() throws {
        let d = document()
        let old = try #require(SidebarTabs.read(d).first { $0.url == "https://old.example/" }?.id)
        #expect(AutoArchivePass.due(d, settings: AppSettings(), selected: [old], now: now).isEmpty)
        var never = AppSettings()
        never.autoArchiveEnabled = false
        #expect(AutoArchivePass.due(d, settings: never, selected: [], now: now).isEmpty)
        var week = AppSettings()
        week.autoArchive = .sevenDays
        #expect(AutoArchivePass.due(d, settings: week, selected: [], now: now).isEmpty)
    }

    @Test func aTabNeverShownCountsFromWhenItWasMade() throws {
        var d = SidebarTabs.write([Tab(section: .today, id: nil, url: "https://made.example/", title: "M")], into: SidebarDocument.fresh())
        let i = try #require(d.items.firstIndex { $0.tab?.url == "https://made.example/" })
        d.items[i].createdAt = now - 20 * 3600
        #expect(AutoArchivePass.due(d, settings: AppSettings(), selected: [], now: now).count == 1)
        d.items[i].createdAt = now - 2 * 3600
        #expect(AutoArchivePass.due(d, settings: AppSettings(), selected: [], now: now).isEmpty)
    }

    @Test func lastShownIsKeptThroughTheLines() throws {
        let read = SidebarTabs.read(document())
        let back = SidebarTabs.parse(SidebarTabs.lines(read))
        #expect(back.map(\.lastActive) == read.map(\.lastActive))
        #expect(read.first { $0.url == "https://new.example/" }?.lastActive == now - 3600)
    }

    @Test func theNoticeSaysHowMany() {
        #expect(take(argo_core_auto_archive_notice(1)) == "Auto archived 1 tab")
        #expect(take(argo_core_auto_archive_notice(3)) == "Auto archived 3 tabs")
        #expect(take(argo_core_auto_archive_notice(0)) == "")
    }

    @Test func throughTheCFunctions() throws {
        let json = String(decoding: try Store.encoder.encode(document()), as: UTF8.self)
        let lines = take(argo_core_auto_archive_due(json, nil, nil, now.timeIntervalSince1970))
        let parts = lines.split(separator: "\t").map(String.init)
        #expect(parts.count == 4 && parts[2] == "https://old.example/" && parts[3] == "Old")
        let none = take(argo_core_auto_archive_due(json, "{\"autoArchiveEnabled\": false}", nil, now.timeIntervalSince1970))
        #expect(none.isEmpty)
        let removed = take(argo_core_sidebar_remove(json, parts[1]))
        #expect(!removed.contains("old.example"))
        #expect(removed.contains("new.example"))
    }
}
