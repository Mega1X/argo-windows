import Foundation
import Testing
@testable import ArgoCore

@Test func argoSecurityDefaultsPreserveExplicitUserChoices() throws {
    let fresh = AppSettings()
    #expect(fresh.httpsOnly && fresh.fingerprintingProtection)
    let legacy = try JSONDecoder().decode(AppSettings.self, from: Data("{}".utf8))
    #expect(legacy.httpsOnly && legacy.fingerprintingProtection)
    let choices = try JSONDecoder().decode(AppSettings.self, from: Data(#"{"httpsOnly":false,"fingerprintingProtection":false}"#.utf8))
    #expect(!choices.httpsOnly && !choices.fingerprintingProtection)
}
