@testable import ArgoCoreC
import Foundation
import Testing

/// A link from another app, routed as the Mac's Settings ▸ Links routes it.
struct ExternalLinksTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    @Test func aLittleWindowUnlessSettingsSayOtherwise() {
        #expect(ExternalLinks.destination("https://example.com/", settings: nil) == "little\t")
        #expect(ExternalLinks.destination("https://example.com/", settings: "{}") == "little\t")
    }

    @Test func aCallOpensInTheSpaceInUse() {
        // The Mac seeds a route for Google Meet: calls open in a full window.
        #expect(ExternalLinks.destination("https://meet.google.com/abc-defg-hij", settings: nil) == "recent")
    }

    @Test func theMacsOtherDestinationsAndRoutes() {
        let space = "5B000000-0000-0000-0000-000000000009"
        #expect(ExternalLinks.destination("https://example.com/", settings: #"{"defaultLinkDestination": {"mostRecentSpace": {}}}"#) == "recent")
        #expect(ExternalLinks.destination("https://example.com/", settings: #"{"defaultLinkDestination": {"space": {"_0": "\#(space)"}}}"#)
            == "space\t\(space)")
        let routed = #"{"linkRoutes": [{"id": "5B000000-0000-0000-0000-00000000000A", "match": "contains", "text": "github.com", "destination": {"space": {"_0": "\#(space)"}}}]}"#
        #expect(ExternalLinks.destination("https://github.com/x", settings: routed) == "space\t\(space)")
        #expect(ExternalLinks.destination("https://example.com/", settings: routed) == "little\t")
    }

    @Test func throughTheCFunction() {
        #expect(take(argo_core_link_destination(nil, "https://example.com/")) == "little\t")
    }
}
