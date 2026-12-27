import ArgoCore
import Foundation
import Testing

@testable import ArgoCoreC

struct SettingsPageTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    func object(_ json: String?) -> [String: Any] {
        (json.flatMap { try? JSONSerialization.jsonObject(with: Data($0.utf8)) as? [String: Any] }) ?? [:]
    }

    @Test func theMacsDefaultsWithoutAFile() {
        let rows = Dictionary(uniqueKeysWithValues: SettingsPage.rows(nil).map { ($0.key, $0) })
        #expect(rows["searchEngine"]?.value == "google")
        #expect(rows["searchEngine"]?.options.map(\.1) == ["Google", "DuckDuckGo", "Bing", "Kagi"])
        #expect(rows["searchSuggestions"]?.value == "1")
        #expect(rows["blockAdsAndTrackers"]?.value == "1")
        #expect(rows["blockCookieBanners"]?.value == "0")
        #expect(rows["httpsOnly"]?.value == "1")
        #expect(rows["sharedFavorites"]?.value == "0")
        #expect(rows["clearHistory"]?.kind == .button)
    }

    @Test func theFileSaysOtherwise() {
        let json = #"{"searchEngine": "kagi", "httpsOnly": false, "blockCookieBanners": true}"#
        let rows = Dictionary(uniqueKeysWithValues: SettingsPage.rows(json).map { ($0.key, $0.value) })
        #expect(rows["searchEngine"] == "kagi" && rows["httpsOnly"] == "0" && rows["blockCookieBanners"] == "1")
    }

    @Test func aChangeKeepsTheRestOfTheFile() throws {
        let json = #"{"searchEngine": "bing", "aKeyFromANewerArgo": [1, 2], "httpsOnly": true}"#
        let changed = try #require(SettingsPage.setting("httpsOnly", to: "0", in: json))
        let o = object(changed)
        #expect(o["httpsOnly"] as? Bool == false)
        #expect(o["searchEngine"] as? String == "bing")
        #expect(o["aKeyFromANewerArgo"] as? [Int] == [1, 2])
        #expect(settingsLoaded(changed).settings.httpsOnly == false)
        // Only what changed is written: nothing else of AppSettings joins the file.
        #expect(Set(o.keys) == ["searchEngine", "aKeyFromANewerArgo", "httpsOnly"])
    }

    @Test func eachSettingReadsBackAsSet() throws {
        for (key, value) in [("searchEngine", "duckduckgo"), ("searchSuggestions", "0"), ("blockAdsAndTrackers", "0"),
                             ("blockCookieBanners", "1"), ("httpsOnly", "0"), ("sharedFavorites", "1"),
                             ("websiteAppearance", "dark")] {
            let changed = try #require(SettingsPage.setting(key, to: value, in: nil), "\(key)")
            #expect(SettingsPage.rows(changed).first { $0.key == key }?.value == value, "\(key)")
        }
    }

    @Test func blockingOffTurnsTheListsOffAsTheMacsSwitchDoes() throws {
        let off = try #require(SettingsPage.setting("blockAdsAndTrackers", to: "0", in: nil))
        let s = settingsLoaded(off).settings
        #expect(!s.blockAdsAndTrackers && !s.blocksAdsAndTrackers)
        #expect(privacySwitches(off).contains("blockAdsAndTrackers=0"))
        let on = try #require(SettingsPage.setting("blockAdsAndTrackers", to: "1", in: off))
        #expect(settingsLoaded(on).settings.blocksAdsAndTrackers)
    }

    /// The Mac's View ▸ Appearance for websites: settings.json's websiteAppearance, and Chromium's mode for it.
    @Test func websiteAppearanceIsTheMacs() throws {
        #expect(SettingsPage.rows(nil).first { $0.key == "websiteAppearance" }?.options.map(\.1) == ["Automatic", "Light", "Dark"])
        let dark = try #require(SettingsPage.setting("websiteAppearance", to: "dark", in: nil))
        #expect(settingsLoaded(dark).settings.websiteAppearance == .dark)
        #expect(privacySwitches(dark).contains("websiteAppearance=2"))
        let light = try #require(SettingsPage.setting("websiteAppearance", to: "light", in: dark))
        #expect(privacySwitches(light).contains("websiteAppearance=1"))
        #expect(SettingsPage.setting("websiteAppearance", to: "sepia", in: nil) == nil)
        for (typed, id) in [("dark mode", "appearanceDark"), ("light mode", "appearanceLight"), ("automatic mode", "appearanceAutomatic")] {
            #expect(CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google).rows.first?.url == id, "\(typed)")
        }
    }

    /// The Mac's Settings ▸ Tabs ▸ Sidebar on the right, in the Mac's key (sidebarSide).
    @Test func theSidebarGoesToTheRight() throws {
        #expect(SettingsPage.rows(nil).first { $0.key == "sidebarOnRight" }?.value == "0")
        let right = try #require(SettingsPage.setting("sidebarOnRight", to: "1", in: nil))
        #expect(settingsLoaded(right).settings.sidebarSide == .right)
        #expect(privacySwitches(right).contains("sidebarRight=1"))
        let left = try #require(SettingsPage.setting("sidebarOnRight", to: "0", in: right))
        #expect(settingsLoaded(left).settings.sidebarSide == .left)
        #expect(SettingsPage.setting("sidebarOnRight", to: "right", in: nil) == nil)
    }

    /// The Mac's Settings ▸ Tabs ▸ Address bar: off in a new file and in one from before the toolbar had a say.
    @Test func theToolbarGoesAboveThePage() throws {
        func value(_ json: String?, _ key: String) -> String { take(argo_core_setting_value(json, key)) }
        #expect(value(nil, "showToolbar") == "0" && value(nil, "autoHideToolbar") == "0")
        #expect(value(#"{"showToolbar": true}"#, "showToolbar") == "0")
        // Shown in a file without the Mac's mark, it still shows the next time.
        let shown = try #require(SettingsPage.setting("showToolbar", to: "1", in: #"{"searchSuggestions": false}"#))
        #expect(value(shown, "showToolbar") == "1")
        #expect(Set(object(shown).keys) == ["searchSuggestions", "showToolbar", "toolbarDefaultMigrated"])
        let hides = try #require(SettingsPage.setting("autoHideToolbar", to: "1", in: shown))
        #expect(settingsLoaded(hides).settings.hidesToolbar(above: "https://example.com/"))
        let hidden = try #require(SettingsPage.setting("showToolbar", to: "0", in: hides))
        #expect(value(hidden, "showToolbar") == "0" && value(hidden, "autoHideToolbar") == "1")
        #expect(SettingsPage.setting("showToolbar", to: "above", in: nil) == nil)
        #expect(CommandBar.rows(for: "show toolbar", tabs: [], shown: nil, history: [], engine: .google).rows.first?.url == "toggleToolbar")
    }

    @Test func downloadsGoWhereTheProfileSays() throws {
        func place(_ json: String?, _ profile: String) -> String { take(argo_core_download_location(json, profile)) }
        let work = "Profile D0000000-0000-0000-0000-0000000000B1"
        #expect(place(nil, "") == "0\t")
        var json = try #require(SettingsPage.setting("downloadFolder", to: "|C:\\Users\\Me\\Files", in: nil))
        json = try #require(SettingsPage.setting("downloadAsk", to: "\(work)|1", in: json))
        #expect(place(json, "") == "0\tC:\\Users\\Me\\Files")
        #expect(place(json, work) == "1\t")
        json = try #require(SettingsPage.setting("downloadFolder", to: "\(work)|\\\\nas\\share", in: json))
        #expect(place(json, work) == "1\t\\\\nas\\share")
        #expect(SettingsPage.rows(json).first { $0.key == "downloadFolderOpen" }?.detail == "Files are saved in C:\\Users\\Me\\Files.")
        #expect(SettingsPage.rows(json, profile: work).first { $0.key == "downloadAsk" }?.value == "1")
        json = try #require(SettingsPage.setting("downloadFolder", to: "|", in: json))
        #expect(place(json, "") == "0\t")
        // A Mac's folder means nothing here, and neither does a path without a drive.
        #expect(place(#"{"downloadLocations":{"Default":{"folder":"/Users/me/Files"}}}"#, "") == "0\t")
        #expect(SettingsPage.setting("downloadFolder", to: "|Files", in: nil) == nil)
        #expect(SettingsPage.setting("downloadAsk", to: "1", in: nil) == nil)
    }

    @Test func quittingAsksWhenItShould() throws {
        #expect(take(argo_core_quit_question(nil, 0)) == "")
        #expect(take(argo_core_quit_question(nil, 1)).hasPrefix("Downloads in progress\t"))
        let warn = try #require(SettingsPage.setting("warnBeforeQuitting", to: "1", in: nil))
        #expect(take(argo_core_quit_question(warn, 0)) == "Quit Argo?\t\tQuit\tCancel")
        #expect(take(argo_core_quit_question(warn, 1)).hasPrefix("Downloads in progress\t"))
    }

    @Test func aSwitchIsRead() throws {
        #expect(take(argo_core_setting_value(nil, "startOnNewTab")) == "0")
        for key in ["startOnNewTab", "backgroundTabsBelowCurrent", "reopenClosedTabCurrentSpaceOnly"] {
            let on = try #require(SettingsPage.setting(key, to: "1", in: nil))
            #expect(take(argo_core_setting_value(on, key)) == "1", "\(key)")
        }
        #expect(take(argo_core_setting_value(nil, "nothing")) == "")
    }

    @Test func strictAddsItsLists() throws {
        func level(_ json: String?) -> String? { SettingsPage.rows(json).first { $0.key == "adBlockingLevel" }?.value }
        #expect(level(nil) == "standard")
        let strict = try #require(SettingsPage.setting("adBlockingLevel", to: "strict", in: nil))
        #expect(level(strict) == "strict")
        #expect(Set(DesktopFilterList.strictAddresses).isSubset(of: settingsLoaded(strict).settings.customBlocklists))
        #expect(level(SettingsPage.setting("adBlockingLevel", to: "standard", in: strict)) == "standard")
        #expect(SettingsPage.setting("adBlockingLevel", to: "loose", in: nil) == nil)
    }

    @Test func unknownKeysAndValuesAreRefused() {
        #expect(SettingsPage.setting("httpsOnly", to: "maybe", in: nil) == nil)
        #expect(SettingsPage.setting("searchEngine", to: "altavista", in: nil) == nil)
        #expect(SettingsPage.setting("aiEnabled", to: "1", in: nil) == nil)
        #expect(SettingsPage.setting("clearHistory", to: "", in: nil) == nil)
    }

    @Test func throughTheLibrary() {
        let lines = take(argo_core_settings_page(nil, nil)).split(separator: "\n").map { $0.split(separator: "\t", omittingEmptySubsequences: false) }
        #expect(lines.first?.count == 7)
        #expect(lines.first?[1] == "searchEngine" && lines.first?[6] == "google=Google|duckduckgo=DuckDuckGo|bing=Bing|kagi=Kagi")
        #expect(take(argo_core_settings_set(nil, "nothing", "1")) == "")
        #expect(object(take(argo_core_settings_set("{}", "searchEngine", "kagi")))["searchEngine"] as? String == "kagi")
    }

    @Test func theBarOpensIt() {
        for typed in ["settings", "preferences", "options"] {
            let r = CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google)
            #expect(r.rows.first?.kind == .command && r.rows.first?.url == "settings", "\(typed)")
        }
    }
}
