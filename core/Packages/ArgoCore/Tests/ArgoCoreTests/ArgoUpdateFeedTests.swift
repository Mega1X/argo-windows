import Foundation
import Testing
@testable import ArgoCore

@Test func argoUsesOnlyTheProductionBundlesPinnedUpdateConfiguration() {
    let feed = "https://updates.example.org/argo/appcast.xml"
    let key = Data(repeating: 17, count: 32).base64EncodedString()
    let info: [String: Any] = ["CFBundleIdentifier": "com.argobrowser.Argo", "ArgoChromiumLocalBuild": true,
                               "SUFeedURL": feed, "SUPublicEDKey": key, "SUVerifyUpdateBeforeExtraction": true,
                               "SURequireSignedFeed": true, "SUSignedFeedFailureExpirationInterval": 0]
    #expect(ArgoUpdateFeed.configured(in: info, fixture: false) == feed)
    #expect(ArgoUpdateFeed.configured(in: info, fixture: true) == nil)
    for field in info.keys {
        var missing = info
        missing.removeValue(forKey: field)
        #expect(ArgoUpdateFeed.configured(in: missing, fixture: false) == nil)
    }
    for (field, value): (String, Any) in [("CFBundleIdentifier", "com.argobrowser.Argo.BaseDevelopment"),
                                          ("SURequireSignedFeed", false), ("SUVerifyUpdateBeforeExtraction", false),
                                          ("SUFeedURL", "http://example.org/appcast.xml"), ("SUPublicEDKey", "eA=="),
                                          ("SUSignedFeedFailureExpirationInterval", 60)] {
        var changed = info
        changed[field] = value
        #expect(ArgoUpdateFeed.configured(in: changed, fixture: false) == nil)
    }
}
