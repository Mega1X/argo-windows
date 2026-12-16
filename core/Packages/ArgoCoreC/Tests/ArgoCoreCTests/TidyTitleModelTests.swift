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

/// Tidy Downloads with Windows' on-device model: Arc's prompt for a finished download, and the file's new name.
struct TidyDownloadModelTests {
    func object(_ text: String) throws -> [String: Any] {
        try #require(JSONSerialization.jsonObject(with: Data(text.utf8)) as? [String: Any])
    }

    @Test func offUntilSettingsTurnsItOn() throws {
        let r = try object(TidyDownloadModel.request(settings: AppSettings(), file: "image.png", title: "", url: "",
                                                     downloadURL: "https://example.com/image.png", language: "English"))
        #expect(r["state"] as? String == "off")
    }

    @Test func aDownloadGetsArcsPrompt() throws {
        var s = AppSettings()
        s.tidyDownloads = true
        let r = try object(TidyDownloadModel.request(settings: s, file: "folio_option3_6691488.PDF",
                                                     title: "Your Guest Stay Folio\nfrom the LINE LA",
                                                     url: "https://mail.google.com/mail/u/0/#inbox/123",
                                                     downloadURL: "https://cdn.example.com/x.pdf", language: "German"))
        #expect(r["state"] as? String == "ok")
        #expect(r["prompt"] as? String == "Original filename: 'folio_option3_6691488.PDF'\nSource tab title: 'Your Guest Stay Folio from the LINE LA'\nSource domain: 'mail.google.com'")
        #expect((r["instructions"] as? String)?.hasSuffix("Write responses (but not JSON keys) in German") == true)
        #expect((r["schema"] as? String)?.contains("newName") == true)
        // Without its tab: the download's own site.
        let bare = try object(TidyDownloadModel.request(settings: s, file: "a.zip", title: "", url: "",
                                                        downloadURL: "https://files.example.org/a.zip", language: "English"))
        #expect((bare["prompt"] as? String)?.hasSuffix("Source domain: 'files.example.org'") == true)
    }

    @Test func theNewNameKeepsTheExtensionAndNeverAPath() {
        #expect(TidyDownloadModel.name(output: #"{"newName":"Line LA Folio, Aug 14.pdf"}"#, original: "folio_6691488.PDF") == "Line LA Folio, Aug 14.PDF")
        #expect(TidyDownloadModel.name(output: #"{"newName":"Card feedback"}"#, original: "image.png") == "Card feedback.png")
        #expect(TidyDownloadModel.name(output: #"{"newName":"../../evil"}"#, original: "a.txt") != "../../evil.txt")
        #expect(TidyDownloadModel.name(output: #"{"newName":".hidden"}"#, original: "a.txt") == "")
        #expect(TidyDownloadModel.name(output: #"{"newName":"a.txt"}"#, original: "a.txt") == "")
        #expect(TidyDownloadModel.name(output: "nope", original: "a.txt") == "")
        #expect(TidyDownloadModel.unique("Report.pdf") { $0 == "Report.pdf" } == "Report (1).pdf")
    }

    @Test func aMovedDownloadKeepsItsEntry() {
        let json = Downloads.adding(path: "C:\\Downloads\\image.png", profile: "Default", to: nil)
        let moved = Downloads.moving(from: "C:\\Downloads\\image.png", to: "C:\\Downloads\\Card feedback.png", in: json)
        #expect(Downloads.entries(moved).map(\.path) == ["C:\\Downloads\\Card feedback.png"])
        #expect(Downloads.entries(moved).first?.id == Downloads.entries(json).first?.id)
        #expect(Downloads.moving(from: "C:\\elsewhere", to: "x", in: json) == Downloads.text(Downloads.entries(json)))
    }
}
