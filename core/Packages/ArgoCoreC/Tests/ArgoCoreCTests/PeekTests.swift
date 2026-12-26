import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

@Suite("Peek")
struct PeekTests {
    private let page = "https://mail.example/inbox"

    private func opens(_ url: String, _ click: Peek.Click, _ settings: AppSettings = AppSettings()) -> Bool {
        Peek.opens(url, from: page, click, settings: settings)
    }

    @Test func aPinnedTabPeeksAtOtherSites() {
        #expect(opens("https://news.example/a", .pinned))
        #expect(!opens("https://mail.example/b", .pinned))
        #expect(opens("https://mail.example/b", [.pinned, .newTab]))
        #expect(!opens("https://news.example/a", []))
        #expect(!opens("https://news.example/a", .newTab))
        #expect(!opens("mailto:a@b.example", .pinned))
        var s = AppSettings()
        s.peekInEveryTab = true
        #expect(opens("https://news.example/a", [], s))
        s.peekLinksToOtherSites = false
        #expect(!opens("https://news.example/a", .pinned, s))
    }

    @Test func aShiftClickPeeksFromAnyTab() {
        #expect(opens("https://mail.example/b", .shift))
        var s = AppSettings()
        s.peekOnShiftClick = false
        #expect(!opens("https://mail.example/b", [.shift, .pinned], s))
    }

    @Test func insideAPeekOnlyANewTabLeavesIt() {
        #expect(opens("https://news.example/a", [.inPeek, .newTab]))
        #expect(!opens("https://news.example/a", .inPeek))
        #expect(!opens("https://news.example/a", [.inPeek, .shift, .newTab]))
    }

    @Test func theCardLeavesTheTabInSight() {
        let c = Peek.card(width: 1000, height: 800)
        #expect(c.x == 100 && c.y == 12 && c.width == 800 && c.height == 776)
        #expect(Peek.card(width: 0, height: 0).height == 0)
    }

    @Test func settingsPageHasTheMacsLinksRows() throws {
        let rows = SettingsPage.rows(nil).filter { $0.section == "Links" && $0.kind == .toggle }
        #expect(rows.map(\.key) == ["peekOnShiftClick", "peekLinksToOtherSites", "peekInEveryTab", "peekExpandInSourceTab", "autoHidePeekToolbar", "backgroundTabsBelowCurrent"])
        #expect(rows.map(\.value) == ["1", "1", "0", "0", "0", "0"])
        for row in rows {
            let changed = try #require(SettingsPage.setting(row.key, to: row.value == "1" ? "0" : "1", in: nil))
            #expect(SettingsPage.rows(changed).first { $0.key == row.key }?.value != row.value)
        }
    }

    @Test func theCInterfaceAnswers() {
        #expect(argo_core_peek_opens(nil, "https://news.example/", page, 4) == 1)
        #expect(argo_core_peek_opens(#"{"peekLinksToOtherSites": false}"#, "https://news.example/", page, 4) == 0)
        let p = argo_core_peek_card(1000, 800)
        defer { argo_core_free(p) }
        #expect(String(cString: p) == "100\t12\t800\t776")
    }
}
