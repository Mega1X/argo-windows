import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// Tidy Tab Titles with Windows' on-device model: the Mac's prompt for a pinned tab, and the name from the answer.
struct TidyTitleModelTests {
    func object(_ text: String) throws -> [String: Any] {
        try #require(JSONSerialization.jsonObject(with: Data(text.utf8)) as? [String: Any])
    }

    @Test func offUntilSettingsTurnsItOn() throws {
        let r = try object(TidyTitleModel.request(settings: AppSettings(), title: "Climate - BBC News",
                                                  url: "https://www.bbc.com/news/climate", language: "English", compact: false))
        #expect(r["state"] as? String == "off" && r["prompt"] == nil)
    }

    @Test func aPinnedTabGetsTheMacsPrompt() throws {
        var s = AppSettings()
        s.tidyTabTitles = true
        let r = try object(TidyTitleModel.request(settings: s, title: "Climate `crisis`\nlatest - BBC News",
                                                  url: "https://www.bbc.com/news/climate?id=secret", language: "French", compact: false))
        #expect(r["state"] as? String == "ok")
        #expect((r["instructions"] as? String)?.contains("perfect editor") == true)
        #expect((r["instructions"] as? String)?.hasSuffix("Write responses (but not JSON keys) in French.") == true)
        // One line, no backticks of its own, and the site's host without its path or query.
        #expect(r["prompt"] as? String == "The title is `Climate 'crisis' latest - BBC News` (site: bbc.com)")
        #expect((r["schema"] as? String)?.contains("\"rewritten\"") == true)
        #expect(r["shown"] as? String != nil)
    }

    @Test func theNameIsTheLongestThatFitsAndNeverTheSameTitle() {
        let output = #"{"filtered":"Climate crisis latest","rewritten":"Climate crisis"}"#
        #expect(TidyTitleModel.name(output: output, shown: "Climate crisis latest - BBC News", room: 30) == "Climate crisis latest")
        #expect(TidyTitleModel.name(output: output, shown: "Climate crisis latest - BBC News", room: 16) == "Climate crisis")
        // None fits: the shortest.
        #expect(TidyTitleModel.name(output: output, shown: "x", room: 4) == "Climate crisis")
        // A rewrite longer than the filtered title is dropped, as on the Mac.
        #expect(TidyTitleModel.name(output: #"{"filtered":"Climate","rewritten":"The climate crisis"}"#, shown: "x", room: 40) == "Climate")
        #expect(TidyTitleModel.name(output: #"{"filtered":"Docs","rewritten":"Docs"}"#, shown: "docs", room: 40) == "")
        #expect(TidyTitleModel.name(output: "not json", shown: "x", room: 40) == "")
        #expect(TidyTitleModel.name(output: #"{"filtered":"\u0007","rewritten":""}"#, shown: "x", room: 40) == "")
    }

    @Test func theSwitchIsInSettingsMax() {
        #expect(SettingsPage.rows(nil).first { $0.key == "tidyTabTitles" }?.section == "Max")
        let saved = SettingsPage.setting("tidyTabTitles", to: "1", in: nil)
        #expect(saved.map { settingsLoaded($0).settings.tidyTabTitles } == true)
    }
}
