@testable import ArgoCoreC
import ArgoCore
import Foundation
import Testing

/// Site Controls: the Mac's site control center rows, actions and More menu, without what Windows doesn't have.
struct SiteControlsTests {
    func lines(_ address: String, settings: String? = nil, boosts: String? = nil,
               shield: SiteControls.Shield = .none) -> [String] {
        SiteControls.lines(address: address, settings: settings, boosts: boosts, shield: shield)
            .split(separator: "\n").map(String.init)
    }

    @Test func aWebsiteByDefault() {
        #expect(lines("https://www.example.com/a") == [
            "title\twww.example.com",
            "secure\t1",
            "action\tshare\tShare",
            "action\tnewBoost\tNew Boost",
            "action\tcaptureFullPage\tCapture Full Page",
            "action\tcapturePortrait\tCapture in Portrait Mode",
            "row\tdeveloperSite\tDeveloper Mode\tOff\t0",
            "row\tfiltersSite\tAd Blocking\tOn\t1",
            "row\tautoPictureInPictureSite\tAutomatic Picture in Picture\tOn\t1",
            "row\tlookoutSite\tLoad pages early\tOn\t1",
            "row\tthirdPartiesSite\tPage first\tOn\t1",
            "more\tclearCache\tClear Cache",
            "more\tclearCookies\tClear Cookies",
            "more\tviewBoosts\tManage Boosts…",
            "more\tnewBoost\tNew Boost…",
            "more\tprivacySnapshot\tPrivacy Snapshot",
        ])
    }

    @Test func theSitesOwnSettingsShow() {
        let settings = #"{"pausedFilterHosts": ["example.com"], "lookoutOffHosts": ["example.com"], "#
            + #""thirdPartiesWaitOffHosts": ["example.com"], "developerHosts": ["example.com"]}"#
        let shown = lines("http://example.com/", settings: settings)
        #expect(shown.contains("secure\t0"))
        #expect(shown.contains("row\tdeveloperSite\tDeveloper Mode\tOn\t1"))
        #expect(shown.contains("row\tfiltersSite\tAd Blocking\tOff · Reload page\t0"))
        #expect(shown.contains("row\tlookoutSite\tLoad pages early\tOff\t0"))
        #expect(shown.contains("row\tthirdPartiesSite\tPage first\tOff · Reload page\t0"))
    }

    @Test func switchesOffInSettingsHaveNoRow() {
        let shown = lines("https://example.com/", settings: #"{"lookout": false, "thirdPartiesWait": false}"#)
        #expect(!shown.contains { $0.hasPrefix("row\tlookoutSite") })
        #expect(!shown.contains { $0.hasPrefix("row\tthirdPartiesSite") })
    }

    @Test func extraProtectionOnlyWhileItMatters() {
        #expect(lines("https://new.example/", shield: .shielded)
            .contains("row\tsiteShieldSite\tExtra protection\tOn for this new site\t1"))
        #expect(lines("https://new.example/", shield: .siteOff)
            .contains("row\tsiteShieldSite\tExtra protection\tOff · Reload page\t0"))
        #expect(!lines("https://new.example/").contains { $0.hasPrefix("row\tsiteShieldSite") })
    }

    @Test func theSitesBoostsAreListed() {
        let on = Boost(host: "example.com"), other = Boost(host: "other.org")
        var off = Boost(host: "example.com")
        off.name = "Quiet"
        off.enabled = false
        let json = WindowsBoosts.write([on, other, off])
        let shown = lines("https://www.example.com/", boosts: json)
        #expect(shown.contains("boost\t\(on.id.uuidString)\t\(on.name)\texample.com\t1"))
        #expect(shown.contains("boost\t\(off.id.uuidString)\tQuiet\texample.com\t0"))
        #expect(!shown.contains { $0.contains(other.id.uuidString) })
        #expect(!lines("https://www.example.com/", settings: #"{"boostsEnabled": false}"#, boosts: json)
            .contains { $0.hasPrefix("boost\t") })
    }

    @Test func boostsOffGiveCopyURL() {
        let shown = lines("https://example.com/", settings: #"{"boostsEnabled": false}"#)
        #expect(shown.contains("action\tcopyURL\tCopy URL"))
        #expect(!shown.contains { $0.contains("Boost") })
    }

    @Test func aBrowserPageHasOnlyWhatFits() {
        let shown = lines("data:text/html,x")
        #expect(shown.first == "title\tBrowser page")
        #expect(shown.contains("action\tcopyURL\tCopy URL"))
        #expect(!shown.contains { $0.hasPrefix("row\t") })
        #expect(!shown.contains("more\tclearCache\tClear Cache"))
        #expect(shown.contains("more\tviewBoosts\tManage Boosts…"))
        #expect(!shown.contains("more\tnewBoost\tNew Boost…"))
        #expect(shown.last == "more\tprivacySnapshot\tPrivacy Snapshot")
    }

    @Test func adBlockingTogglesTheHost() throws {
        let paused = try #require(SettingsPage.setting("filtersSite", to: "https://Example.com/a", in: nil))
        #expect(settingsLoaded(paused).settings.pausedFilterHosts == ["example.com"])
        let back = try #require(SettingsPage.setting("filtersSite", to: "https://example.com/b", in: paused))
        #expect(settingsLoaded(back).settings.pausedFilterHosts == nil)
        #expect(SettingsPage.setting("filtersSite", to: "data:text/html,x", in: nil) == nil)
    }

    @Test func throughTheCFunction() {
        let p = argo_core_site_controls(nil, nil, "https://example.org/", "shielded")
        defer { argo_core_free(p) }
        let text = String(cString: p)
        #expect(text.hasPrefix("title\texample.org\nsecure\t1\n"))
        #expect(text.contains("row\tsiteShieldSite\tExtra protection\tOn for this new site\t1"))
    }
}

/// Site Controls in the bar, with the Mac's trigger.
struct SiteControlsBarTests {
    @Test func eachPhrasePicksIt() {
        for typed in ["site controls", "site settings", "site menu", "site c"] {
            #expect(CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google).rows.first?.url
                == "siteControls", "\(typed)")
        }
    }
}
