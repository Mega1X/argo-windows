@testable import ArgoCoreC
import Foundation
import Testing

/// Settings ▸ Privacy's switches reach the shell as settings.json says, with the Mac's defaults.
struct PrivacySwitchesTests {
    @Test func theMacsDefaults() {
        #expect(privacySwitches(nil) == "httpsOnly=1\nblockCookieBanners=0\nblockAdsAndTrackers=1\nsearchSuggestions=1\nsplitPanes=4\nlinksInFront=0\nwebsiteAppearance=0\nsidebarRight=0")
        #expect(privacySwitches("not json") == privacySwitches(nil))
    }

    @Test func whatSettingsSays() {
        let json = #"{"httpsOnly": false, "blockCookieBanners": true, "adAwayEnabled": false, "anudeepEnabled": false}"#
        #expect(privacySwitches(json) == "httpsOnly=0\nblockCookieBanners=1\nblockAdsAndTrackers=0\nsearchSuggestions=1\nsplitPanes=4\nlinksInFront=0\nwebsiteAppearance=0\nsidebarRight=0")
        let p = argo_core_settings_privacy(json)
        defer { argo_core_free(p) }
        #expect(String(cString: p) == privacySwitches(json))
    }
}

/// "Block cookie banners": the Mac's stylesheet, from Argo's own world, off by default and on paused sites.
struct CookieBannerScriptTests {
    @Test func offByDefault() {
        #expect(cookieBannerScript(nil) == "")
        #expect(cookieBannerScript(#"{"blockCookieBanners": false}"#) == "")
    }

    @Test func onItAdoptsTheMacsStylesheet() {
        let script = cookieBannerScript(#"{"blockCookieBanners": true, "pausedFilterHosts": ["news.example"]}"#)
        #expect(script.contains("#onetrust-banner-sdk"))
        #expect(script.contains("display: none !important"))
        #expect(script.contains(#"const paused=["news.example"]"#))
        #expect(script.contains("document.adoptedStyleSheets"))
        let p = argo_core_cookie_banner_script(#"{"blockCookieBanners": true}"#)
        defer { argo_core_free(p) }
        #expect(String(cString: p).contains("const paused=[]"))
    }
}
