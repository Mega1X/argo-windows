@testable import ArgoCoreC
import ArgoCore
import Foundation
import Testing

/// The password reuse check: hashes kept for familiar sites, a warning for the same password elsewhere, as the Mac's
/// SignInGuard does with PasswordReuse. One suite at a time: the records are the library's own.
@Suite(.serialized) struct PasswordChecksTests {
    init() { PasswordChecks.clear() }

    @Test func aPasswordTypedOnAFamiliarSiteIsKeptAsAHashOnly() throws {
        #expect(PasswordChecks.typed(url: "https://www.paypal.com/signin", password: "correct horse", familiar: true) == "saved")
        let json = PasswordChecks.json()
        #expect(!json.contains("correct horse"))
        let records = try JSONDecoder().decode([PasswordReuse.Record].self, from: Data(json.utf8))
        #expect(records.map(\.site) == ["paypal.com"])
        #expect(records[0].iterations == PasswordReuse.iterations)
        // The same site again replaces its record.
        #expect(PasswordChecks.typed(url: "https://paypal.com/", password: "another one", familiar: true) == "saved")
        #expect(try JSONDecoder().decode([PasswordReuse.Record].self, from: Data(PasswordChecks.json().utf8)).count == 1)
    }

    @Test func theSamePasswordOnAnotherSiteWarns() {
        _ = PasswordChecks.typed(url: "https://www.paypal.com/signin", password: "correct horse", familiar: true)
        let parts = PasswordChecks.typed(url: "http://paypal.lvh.me:8080/signin", password: "correct horse", familiar: false)
            .split(separator: "\t").map(String.init)
        #expect(parts == ["reuse", "paypal.com", "You use this password on paypal.com",
                          "If paypal.lvh.me isn\u{2019}t a site you trust, change your password on paypal.com.", "OK"])
        #expect(PasswordChecks.typed(url: "http://paypal.lvh.me/", password: "something else", familiar: false) == "")
        // Typed on the site it's kept for, it's no reuse.
        #expect(PasswordChecks.typed(url: "https://paypal.com/", password: "correct horse", familiar: false) == "")
    }

    @Test func shortPasswordsAndOtherPagesAreLeftAlone() {
        #expect(PasswordChecks.typed(url: "https://paypal.com/", password: "short", familiar: true) == "")
        #expect(PasswordChecks.typed(url: "data:text/html,x", password: "correct horse", familiar: true) == "")
        #expect(PasswordChecks.json() == "[]")
    }

    @Test func theFileLoadsAndClearingForgetsEverything() {
        _ = PasswordChecks.typed(url: "https://github.com/login", password: "correct horse", familiar: true)
        let saved = PasswordChecks.json()
        PasswordChecks.clear()
        #expect(PasswordChecks.typed(url: "https://evil.example/", password: "correct horse", familiar: false) == "")
        argo_core_password_load(saved)
        #expect(PasswordChecks.typed(url: "https://evil.example/", password: "correct horse", familiar: false).hasPrefix("reuse\tgithub.com\t"))
        argo_core_password_load("not json")
        #expect(PasswordChecks.json() == "[]")
        argo_core_password_load(saved)
        argo_core_password_clear()
        #expect(PasswordChecks.json() == "[]")
    }

    @Test func atMostTwoHundredAreKept() {
        // Few iterations' worth of time: records made directly, as the file would hold them.
        let many = (0..<205).map { PasswordReuse.Record(site: "site\($0).com", salt: Data([1]), hash: Data([2]), iterations: 1) }
        argo_core_password_load(String(decoding: try! JSONEncoder().encode(many), as: UTF8.self))
        _ = PasswordChecks.typed(url: "https://github.com/", password: "correct horse", familiar: true)
        let kept = try! JSONDecoder().decode([PasswordReuse.Record].self, from: Data(PasswordChecks.json().utf8))
        #expect(kept.count == PasswordChecks.maxRecords)
        #expect(kept.last?.site == "github.com")
    }

    @Test func theWatchAsksForTypedPasswordsAndTheFocusOnlyOnALookalike() {
        let plain = argo_core_password_watch(0)
        defer { argo_core_free(plain) }
        let lookalike = argo_core_password_watch(1)
        defer { argo_core_free(lookalike) }
        #expect(String(cString: plain) == LookalikeGuard.passwordWatchExpression(watchFocus: false))
        #expect(String(cString: lookalike) == LookalikeGuard.passwordWatchExpression(watchFocus: true))
        #expect(String(cString: plain).contains("typed:"))
    }
}
