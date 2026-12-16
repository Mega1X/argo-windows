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

/// Tidy Tabs with Windows' on-device model: when Today offers it, the Mac's request, and the groups from the answer.
struct TidyTabsModelTests {
    func object(_ text: String) throws -> [String: Any] {
        try #require(JSONSerialization.jsonObject(with: Data(text.utf8)) as? [String: Any])
    }

    @Test func theBarRunsIt() {
        // The website check types "tidy tabs".
        for typed in ["tidy tabs", "group tabs", "organize tabs"] {
            #expect(CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google).rows.first?.url == "tidyTabs",
                    "\(typed)")
        }
    }

    var on: AppSettings {
        var s = AppSettings()
        s.tidyTabs = true
        return s
    }

    @Test func todayOffersTidyFromSixTabsAndNotAgainUntilANewOne() {
        let loose = ["1", "2", "3", "4", "5", "6"]
        #expect(TidyTabsModel.offers(settings: on, today: 6, loose: loose, tidied: nil))
        #expect(!TidyTabsModel.offers(settings: on, today: 5, loose: Array(loose.prefix(5)), tidied: nil))
        #expect(!TidyTabsModel.offers(settings: on, today: 6, loose: loose, tidied: loose))
        #expect(TidyTabsModel.offers(settings: on, today: 7, loose: loose + ["7"], tidied: loose))
        var off = on
        off.tidyTabs = false
        #expect(!TidyTabsModel.offers(settings: off, today: 6, loose: loose, tidied: nil))
    }

    @Test func theRequestListsUnseenTabsFirstWithTheMacsWords() throws {
        let tabs = "1\tToaster reviews\thttps://www.nytimes.com/wirecutter/toasters\n2\tBuying a toaster\thttps://a.example/\n3\tBarbie | Pavilion\thttps://b.example/"
        let r = try object(TidyTabsModel.request(settings: on, tabs: tabs, groups: "g1\tMovies", tidied: "1"))
        #expect(r["state"] as? String == "ok")
        #expect(r["keys"] as? [String] == ["2", "3", "1"])
        #expect(r["prompt"] as? String == "Here are my tabs, in the format 'id: title':\n0: Buying a toaster\n1: Barbie | Pavilion\n2: Toaster reviews")
        #expect((r["instructions"] as? String)?.hasPrefix("You sort a person's open browser tabs") == true)
        #expect((r["schema"] as? String)?.contains("assignments") == true)
        var off = on
        off.tidyTabs = false
        #expect(try object(TidyTabsModel.request(settings: off, tabs: tabs, groups: "", tidied: nil))["state"] as? String == "off")
        #expect(try object(TidyTabsModel.request(settings: on, tabs: "", groups: "", tidied: nil))["state"] as? String == "empty")
    }

    @Test func theAnswerMakesGroupsAndJoinsOnesTodayHas() throws {
        let tabs = (1...6).map { "\($0)\tTab \($0)\thttps://e\($0).example/" }.joined(separator: "\n")
        let request = TidyTabsModel.request(settings: on, tabs: tabs, groups: "g1\tMovies", tidied: nil)
        let output = #"{"assignments":[{"tab":0,"group":"Toasters"},{"tab":1,"group":"movies"},{"tab":2,"group":"Toasters"},{"tab":3,"group":"Calendar"},{"tab":4,"group":"Toasters"},{"tab":9,"group":"Nowhere"},{"tab":0,"group":"Again"}]}"#
        let plan = try object(TidyTabsModel.plan(request: request, output: output))
        let groups = try #require(plan["newGroups"] as? [[String: Any]])
        #expect(groups.map { $0["name"] as? String } == ["Toasters", "Calendar"])
        #expect(groups.first?["tabs"] as? [String] == ["1", "3", "5"])
        let joins = try #require(plan["joins"] as? [[String: Any]])
        #expect(joins.count == 1 && joins[0]["group"] as? String == "g1" && joins[0]["tabs"] as? [String] == ["2"])
        #expect(try object(TidyTabsModel.plan(request: request, output: "nope"))["state"] as? String == "invalid")
    }
}
