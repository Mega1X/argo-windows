import ArgoCore
import Foundation
import Testing

@testable import ArgoCoreC

/// Lookout's other two triggers on Windows: a press on a link, and an address in the bar for a new tab.
struct LookoutPressAheadTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    let page = "https://news.example.com/"

    func press(_ link: String, settings: String? = nil, flags: Int32 = 0, memory: Int32 = 40) -> String {
        take(argo_core_lookout_press(settings, page, link, flags, memory))
    }

    func ahead(_ typed: String, _ kind: String, _ url: String, visits: Int = 0, settings: AppSettings = AppSettings(),
               pc: LookoutLinks.PC = .init()) -> String? {
        LookoutLinks.ahead(typed: typed, rowKind: kind, rowURL: url, settings: settings, pc: pc, visits: { _ in visits })
            .map { "\($0.url) \(Int(($0.delay * 1000).rounded()))" }
    }

    @Test func aPressPrerendersTheSameSiteFullyAndPrefetchesAnother() {
        #expect(press("https://news.example.com/story/1") == "prerender\t2")
        #expect(press("https://other.org/") == "prefetch\t2")
        #expect(press("https://news.example.com/#top") == "")
    }

    @Test func aPressKeepsLookoutsRules() {
        #expect(press("https://news.example.com/logout") == "")
        #expect(press("https://news.example.com/a", flags: 1) == "", "incognito")
        #expect(press("https://news.example.com/a", flags: 2) == "", "battery saver")
        #expect(press("https://news.example.com/a", flags: 4) == "", "metered")
        #expect(press("https://news.example.com/a", memory: 98) == "", "memory nearly full")
        #expect(press("https://news.example.com/a", memory: 92) == "prerender\t1", "one while memory is short")
        #expect(press("https://news.example.com/a", settings: #"{"lookout": false}"#) == "")
        #expect(press("https://news.example.com/a", settings: #"{"lookoutOffHosts": ["news.example.com"]}"#) == "")
    }

    @Test func aWholeAddressTypedLoadsAfterAPause() {
        #expect(ahead("example.org", "navigate", "https://example.org/") == "https://example.org/ 150")
        #expect(ahead("news.example.co.uk/path", "navigate", "https://news.example.co.uk/path") == "https://news.example.co.uk/path 150")
    }

    @Test func notAnAddressNotYetWholeOrNotSafe() {
        #expect(ahead("example", "navigate", "https://example/") == nil)
        #expect(ahead("example.c", "navigate", "https://example.c/") == nil)
        #expect(ahead("calm browsers", "search", "https://www.google.com/search?q=calm+browsers") == nil)
        #expect(ahead("example.org/logout", "navigate", "https://example.org/logout") == nil)
    }

    @Test func aPageFromHistoryOpenedOftenLoadsSooner() {
        #expect(ahead("exa", "history", "https://example.com/", visits: 3) == "https://example.com/ 50")
        #expect(ahead("exa", "history", "https://example.com/", visits: 2) == nil)
        #expect(ahead("example.com", "navigate", "https://example.com/", visits: 5) == "https://example.com/ 50")
    }

    @Test func lookoutsSwitchesAndThePCStillDecide() {
        var off = AppSettings()
        off.lookout = false
        #expect(ahead("example.org", "navigate", "https://example.org/", settings: off) == nil)
        #expect(ahead("example.org", "navigate", "https://example.org/", pc: .init(incognito: true)) == nil)
        #expect(ahead("example.org", "navigate", "https://example.org/", pc: .init(metered: true)) == nil)
    }

    @Test func throughTheCFunction() {
        #expect(take(argo_core_lookout_ahead(nil, "example.org", "navigate", "https://example.org/", 0, 40)) == "https://example.org/\t150")
        #expect(take(argo_core_lookout_ahead(nil, "hello", "search", "https://www.google.com/search?q=hello", 0, 40)) == "")
    }
}
