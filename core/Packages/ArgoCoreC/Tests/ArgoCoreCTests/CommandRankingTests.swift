import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// What the command bar learns, and links clicked with keys held.
struct CommandRankingTests {
    private let history = [HistoryEntry(url: "https://docs.example/", title: "Docs", lastVisit: Date(), visitCount: 30),
                           HistoryEntry(url: "https://doctor.example/", title: "Doctor", lastVisit: .distantPast, visitCount: 1)]

    private func first(_ q: String, _ ranking: RankingData) -> String? {
        CommandBar.rows(for: q, tabs: [], shown: nil, history: history, engine: .google, ranking: ranking).rows
            .first { $0.kind == .history }?.url
    }

    @Test func thePagePickedComesFirstNextTime() {
        #expect(first("doc", RankingData()) == "https://docs.example/")
        let learned = CommandRanking.picked("https://doctor.example/", for: " Doc ", in: RankingData())
        #expect(first("doc", learned) == "https://doctor.example/")
        #expect(first("docs", learned) == "https://docs.example/")
        // Picking the other one again takes its place.
        #expect(first("doc", CommandRanking.picked("https://docs.example/", for: "doc", in: learned)) == "https://docs.example/")
        #expect(CommandRanking.picked("https://a.example/", for: "  ", in: learned) == learned)
    }

    @Test func fiveHundredTextsAreKept() {
        var r = RankingData()
        for n in 0..<505 { r = CommandRanking.picked("https://a.example/", for: "q\(n)", in: r) }
        #expect(r.queriesToSelected.count == 500 && r.queriesToSelected["q504"] != nil)
    }

    @Test func aCommandRunOftenComesFirstAmongEquals() {
        func commands(_ r: RankingData) -> [String] { CommandBar.actionRows("new", spaces: [], shownSpace: nil, hasTab: true, ranking: r).map(\.url) }
        #expect(commands(RankingData()).first == "newTab")
        let used = CommandRanking.used("newSpace", in: RankingData())
        #expect(commands(used).first == "newSpace" && commands(used).count == commands(RankingData()).count)
    }

    @Test func theMacsFileComesBackWhole() throws {
        let tab = UUID()
        let mac = RankingData(recentlySwitchedToTabs: [tab: [Date(timeIntervalSince1970: 1_000_000)]], queriesToSelected: ["a": "https://a.example/"],
                              commandUsage: ["newTab": 3])
        let text = String(decoding: try Store.encoder.encode(mac), as: UTF8.self)
        let read = try Store.decoder.decode(RankingData.self, from: Data(text.utf8))
        #expect(read == mac)
    }

    @Test func linksWithCtrlAndAlt() {
        var s = AppSettings()
        func place(_ url: String, _ disposition: Int32, ctrlAlt: Bool = false, panes: Int = 1, middle: Double = -1) -> String {
            LinkKeys.place(url, disposition: disposition, ctrlAlt: ctrlAlt, panes: panes, middleAge: middle, settings: s)
        }
        let page = "https://a.example/"
        #expect(place(page, 12) == "split" && place(page, 4, ctrlAlt: true) == "split" && place(page, 4) == "" && place("mailto:a@b.example", 12) == "")
        #expect(place(page, 4, panes: 2, middle: 0.1) == "")
        s.splitMiddleClickAddsPane = true
        #expect(place(page, 4, panes: 2, middle: 0.1) == "split" && place(page, 4, panes: 1, middle: 0.1) == "")
        #expect(place(page, 4, panes: 4, middle: 0.1) == "" && place(page, 4, panes: 2, middle: 5) == "" && place(page, 4, panes: 2) == "")
        s.littleWindowOnOptionCommandClick = true
        #expect(place(page, 12) == "little" && place(page, 4, panes: 2, middle: 0.1) == "split")
    }

    @Test func littleWindowsCloseUnused() {
        #expect(argo_core_little_window_expired(nil, 5 * 3600) == 0 && argo_core_little_window_expired(nil, 7 * 3600) == 1)
        let hour = SettingsPage.setting("littleWindowArchiveAfter", to: "oneHour", in: nil)
        #expect(hour?.withCString { argo_core_little_window_expired($0, 2 * 3600) } == 1)
        #expect(SettingsPage.setting("littleWindowArchiveAfter", to: "never", in: nil) == nil)
        for key in ["splitMiddleClickAddsPane", "littleWindowOnOptionCommandClick"] {
            let on = SettingsPage.setting(key, to: "1", in: nil)
            #expect(SettingsPage.rows(on).first { $0.key == key }?.value == "1" && SettingsPage.rows(nil).first { $0.key == key }?.value == "0")
        }
    }
}
