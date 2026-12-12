@testable import ArgoCoreC
import Foundation
import Testing

/// Privacy Snapshot's rows, as the Mac's ArgoPrivacySnapshot makes them, without what Windows doesn't have.
struct PrivacySnapshotTests {
    @Test func aWebPageWithItsPreferences() {
        let lines = PrivacySnapshot.lines(address: "https://www.example.com/a?b", isPrivate: false, settings: nil)
            .split(separator: "\n").map(String.init)
        #expect(lines == [
            "www.example.com",
            "d\tAddress scheme\tHTTPS",
            "d\tPage engine\tChromium",
            "d\tBrowsing mode\tStandard",
            "p\tFilter lists\tEnabled",
            "p\tPrefer HTTPS\tOn",
        ])
    }

    @Test func settingsAndPrivateWindowsShow() {
        let settings = #"{"httpsOnly": false, "pausedFilterHosts": ["example.com"]}"#
        let lines = PrivacySnapshot.lines(address: "http://example.com/", isPrivate: true, settings: settings)
        #expect(lines.contains("d\tAddress scheme\tHTTP"))
        #expect(lines.contains("d\tBrowsing mode\tPrivate"))
        #expect(lines.contains("p\tFilter lists\tPaused on this host"))
        #expect(lines.contains("p\tPrefer HTTPS\tOff"))
        #expect(!lines.contains("Fingerprinting") && !lines.contains("Global Privacy Control"))
    }

    @Test func aBrowserPageHasNoPreferences() {
        let lines = PrivacySnapshot.lines(address: "data:text/html,x", isPrivate: false, settings: nil)
        #expect(lines.hasPrefix("Browser page\n"))
        #expect(lines.contains("d\tAddress scheme\tNo web transport"))
        #expect(!lines.contains("p\t"))
    }

    @Test func throughTheCFunction() {
        let p = argo_core_privacy_snapshot(nil, "https://example.org/", 0)
        defer { argo_core_free(p) }
        #expect(String(cString: p).hasPrefix("example.org\n"))
    }
}
