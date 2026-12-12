@testable import ArgoCoreC
import Foundation
import Testing

/// The lookalike sign-in guard's verdicts and words, as the Mac's LookalikeGuard gives them.
struct SignInGuardTests {
    let known: Set<String> = ["paypal.com", "github.com", "example.com"]

    @Test func aLookalikeNamesTheRealSite() {
        let parts = SignInGuard.lookalike(host: "paypal-login.com", knownSites: known).split(separator: "\t").map(String.init)
        #expect(parts == ["paypal.com", "This may not be paypal.com",
                          "paypal-login.com looks like paypal.com, a site you use, but it isn\u{2019}t the same site. Argo won\u{2019}t fill passwords here.",
                          "Go to paypal.com", "Stay here"])
        #expect(SignInGuard.lookalike(host: "paypal.lvh.me", knownSites: known).hasPrefix("paypal.com\t"))
        #expect(SignInGuard.lookalike(host: "PAYPA1.com", knownSites: known).hasPrefix("paypal.com\t"))
    }

    @Test func theSitesYouUseAndUnknownOnesAreLeftAlone() {
        #expect(SignInGuard.lookalike(host: "www.paypal.com", knownSites: known) == "")
        #expect(SignInGuard.lookalike(host: "gitlab.com", knownSites: known) == "")
        #expect(SignInGuard.lookalike(host: "wikipedia.org", knownSites: known) == "")
        #expect(SignInGuard.lookalike(host: "127.0.0.1", knownSites: known) == "")
        #expect(SignInGuard.lookalike(host: "paypal.lvh.me", knownSites: []) == "")
    }

    @Test func theWatchAsksOnlyForTheFocus() {
        #expect(SignInGuard.focusWatchExpression.contains("focusin"))
        #expect(!SignInGuard.focusWatchExpression.contains("value"))
        let p = argo_core_signin_watch()
        defer { argo_core_free(p) }
        #expect(String(cString: p) == SignInGuard.focusWatchExpression)
    }
}
