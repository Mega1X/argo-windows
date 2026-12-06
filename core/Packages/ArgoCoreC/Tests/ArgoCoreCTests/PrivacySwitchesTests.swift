@testable import ArgoCoreC
import Foundation
import Testing

/// Settings ▸ Privacy's switches reach the shell as settings.json says, with the Mac's defaults.
struct PrivacySwitchesTests {
    @Test func theMacsDefaults() {
        #expect(privacySwitches(nil) == "httpsOnly=1\nblockCookieBanners=0\nblockAdsAndTrackers=1")
        #expect(privacySwitches("not json") == privacySwitches(nil))
    }

    @Test func whatSettingsSays() {
        let json = #"{"httpsOnly": false, "blockCookieBanners": true, "adAwayEnabled": false, "anudeepEnabled": false}"#
        #expect(privacySwitches(json) == "httpsOnly=0\nblockCookieBanners=1\nblockAdsAndTrackers=0")
        let p = argo_core_settings_privacy(json)
        defer { argo_core_free(p) }
        #expect(String(cString: p) == privacySwitches(json))
    }
}
