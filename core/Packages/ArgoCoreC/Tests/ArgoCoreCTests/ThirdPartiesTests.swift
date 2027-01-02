import ArgoCore
import Foundation
import Testing

@testable import ArgoCoreC

/// Third parties wait: what waits, the per-site switch and the release key, as the Mac's ThirdPartyWait says.
struct ThirdPartiesTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    @Test func otherSitesEmbedsWaitAndTheSameSitesDont() {
        #expect(take(argo_core_third_parties_held("https://www.youtube.com/embed/abc", "https://news.example/a")) == "YouTube")
        #expect(take(argo_core_third_parties_held("https://www.google.com/maps/embed?pb=1", "http://127.0.0.1:8080/")) == "Google Maps")
        #expect(take(argo_core_third_parties_held("https://www.youtube.com/embed/abc", "https://m.youtube.com/watch")) == "")
        #expect(take(argo_core_third_parties_held("https://ads.example/frame", "https://news.example/")) == "")
        #expect(take(argo_core_third_parties_held("data:text/html,x", "https://news.example/")) == "")
    }

    @Test func onByDefaultAndOffForOneHost() throws {
        #expect(argo_core_third_parties_on(nil, "https://news.example/a") == 1)
        #expect(argo_core_third_parties_on(nil, "about:blank") == 0)
        let off = try #require(SettingsPage.setting("thirdPartiesSite", to: "https://news.example/a", in: nil))
        #expect(argo_core_third_parties_on(off, "https://news.example/b") == 0)
        #expect(argo_core_third_parties_on(off, "https://other.example/") == 1)
        let back = try #require(SettingsPage.setting("thirdPartiesSite", to: "https://news.example/", in: off))
        #expect(argo_core_third_parties_on(back, "https://news.example/b") == 1)
        let none = try #require(SettingsPage.setting("thirdPartiesWait", to: "0", in: nil))
        #expect(argo_core_third_parties_on(none, "https://news.example/") == 0)
        #expect(none.contains("\"thirdPartiesWait\" : false"))
        #expect(SettingsPage.setting("thirdPartiesSite", to: "about:blank", in: nil) == nil)
    }

    @Test func theSettingsPageHasTheSwitch() throws {
        let row = try #require(SettingsPage.rows(nil).first { $0.key == "thirdPartiesWait" })
        #expect(row.section == "Speed" && row.value == "1" && row.label == "Load the page first")
    }

    @Test func theReleaseKeyComesOffBeforeTheRequestLeaves() {
        let key = ThirdParties.releaseKey
        #expect(take(argo_core_third_parties_released("https://www.youtube.com/embed/abc?\(key)=1")) == "https://www.youtube.com/embed/abc")
        #expect(take(argo_core_third_parties_released("https://www.youtube.com/embed/abc?rel=0&\(key)=1")) == "https://www.youtube.com/embed/abc?rel=0")
        #expect(take(argo_core_third_parties_released("https://www.youtube.com/embed/abc?rel=0")) == "")
    }

    @Test func aPageCantNameTheReleaseKeyItself() {
        #expect(ThirdParties.releaseKey != ThirdPartyWait.releaseKey)
        #expect(ThirdParties.releaseKey.hasPrefix(ThirdPartyWait.releaseKey))
        #expect(take(argo_core_third_parties_released("https://www.youtube.com/embed/abc?\(ThirdPartyWait.releaseKey)=1")) == "")
    }

    @Test func theBoxIsTheMacsWithThisRunsKey() {
        let script = take(argo_core_third_parties_script())
        #expect(script == ThirdParties.script())
        #expect(script.contains("Click to load"))
        #expect(script.contains("has('\(ThirdParties.releaseKey)')") && script.contains("set('\(ThirdParties.releaseKey)'"))
        #expect(script.replacingOccurrences(of: ThirdParties.releaseKey, with: ThirdPartyWait.releaseKey)
            == ThirdPartyWait.placeholderScript())
    }
}
