import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// "New documents": a profile's app and its command in the bar.
struct NewDocumentTests {
    private let profile = "Profile 11111111-2222-3333-4444-555555555555"

    @Test func eachProfileHasItsOwn() {
        let chosen = SettingsPage.setting("newDocument", to: "\(profile)|notionPage", in: nil)
        func value(_ profile: String, _ json: String?) -> String? { SettingsPage.rows(json, profile: profile).first { $0.key == "newDocument" }?.value }
        #expect(value(profile, chosen) == "notionPage" && value("", chosen) == "none")
        #expect(value(profile, SettingsPage.setting("newDocument", to: "\(profile)|none", in: chosen)) == "none")
        #expect(SettingsPage.setting("newDocument", to: "|pages", in: nil) == nil && SettingsPage.setting("newDocument", to: "googleDoc", in: nil) == nil)
    }

    @Test func theBarListsItsCommand() {
        let spaces = [CommandBar.SpaceEntry(id: "S", title: "Personal"), CommandBar.SpaceEntry(id: "document:googleDoc", title: "New Google Doc")]
        func rows(_ q: String) -> [CommandBar.Row] { CommandBar.actionRows(q, spaces: spaces, shownSpace: "S", hasTab: true) }
        #expect(rows("new google").map(\.url) == ["newDocument"] && rows("gdoc").map(\.title) == ["New Google Doc"])
        #expect(!rows("google").contains { $0.kind == .space || $0.kind == .move })
        #expect(!CommandBar.actionRows("new google", spaces: [], shownSpace: nil, hasTab: true).contains { $0.url == "newDocument" })
    }
}
