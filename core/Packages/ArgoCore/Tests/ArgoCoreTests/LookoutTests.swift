import ArgoCore
import Foundation
import Testing

/// Lookout (CLAUDE.md protections): what Argo may load before a click, and when.
struct LookoutTests {
    @Test func plainPagesAreSafe() {
        #expect(Lookout.isSafe("https://en.wikipedia.org/wiki/Ship"))
        #expect(Lookout.isSafe("https://news.example.com/2026/11/harbour?page=2"))
        #expect(Lookout.isSafe("http://example.com/"))
        // Words that only contain a risky word are fine.
        #expect(Lookout.isSafe("https://example.com/paypal-history/cartography"))
    }

    @Test func stateChangingAddressesAreNeverLoaded() {
        for address in [
            "https://example.com/logout", "https://example.com/account/log-out", "https://example.com/users/sign_out",
            "https://example.com/signOut", "https://example.com/item/4/delete", "https://example.com/remove?id=3",
            "https://example.com/newsletter/unsubscribe", "https://example.com/order/cancel", "https://example.com/checkout",
            "https://example.com/cart", "https://example.com/confirm?x=1", "https://example.com/pay/now",
            "https://example.com/post?action=vote", "https://example.com/reset?token=abc",
            "https://example.com/verify?access_token=x", "https://example.com/l?sig=deadbeef",
            "https://example.com/s?q=1&csrfToken=a1", "https://example.com/r?u=Ab3dEf6hIj9kLm2nOp5qRs8tUv1wXy4zA7",
            "javascript:alert(1)", "mailto:a@example.com", "ftp://example.com/x", "https://user:pw@example.com/",
        ] {
            #expect(!Lookout.isSafe(address), "\(address)")
        }
    }

    @Test func restPrerendersSameSiteOnly() {
        let page = "https://www.bbc.com/news"
        #expect(Lookout.kind(for: "https://www.bbc.com/sport", on: page, trigger: .rest) == .prerender)
        #expect(Lookout.kind(for: "https://news.bbc.com/x", on: page, trigger: .rest) == .prerender)
        #expect(Lookout.kind(for: "https://example.org/", on: page, trigger: .rest) == nil)
        #expect(Lookout.kind(for: "https://www.bbc.com/news#top", on: page, trigger: .rest) == nil)
        #expect(Lookout.kind(for: "http://www.bbc.com/sport", on: page, trigger: .rest) == nil)
    }

    @Test func pressPrefetchesOtherSites() {
        let page = "https://news.ycombinator.com/"
        #expect(Lookout.kind(for: "https://news.ycombinator.com/item?id=1", on: page, trigger: .press) == .prerender)
        #expect(Lookout.kind(for: "https://example.org/story", on: page, trigger: .press) == .prefetch)
        #expect(Lookout.kind(for: "https://example.org/logout", on: page, trigger: .press) == nil)
    }

    @Test func conditionsAllowOnlyWhenEveryOneDoes() {
        #expect(Lookout.Conditions().allows)
        #expect(!Lookout.Conditions(enabled: false).allows)
        #expect(!Lookout.Conditions(siteAllowed: false).allows)
        #expect(!Lookout.Conditions(privateSpace: true).allows)
        #expect(!Lookout.Conditions(lowPower: true).allows)
        #expect(!Lookout.Conditions(lowData: true).allows)
        #expect(!Lookout.Conditions(memory: .critical).allows)
    }

    /// A 16 GB Mac spends hours at the warning level with several apps open: Lookout keeps going there with
    /// one speculation a page, and pauses only at critical pressure.
    @Test func memoryWarningKeepsOneSpeculationAndCriticalPauses() {
        #expect(Lookout.Conditions(memory: .normal).limit == Lookout.maxActive)
        #expect(Lookout.Conditions(memory: .warning).allows)
        #expect(Lookout.Conditions(memory: .warning).limit == 1)
        #expect(Lookout.Conditions(memory: .critical).limit == 0)
        #expect(Lookout.Conditions(lowPower: true, memory: .warning).limit == 0)
        #expect(Lookout.Memory(level: 1) == .normal && Lookout.Memory(level: 2) == .warning && Lookout.Memory(level: 4) == .critical)
        #expect(Lookout.Memory(level: 0) == .normal)
        var plan = Lookout.Plan()
        plan.add(.init(url: "https://a.com/1", kind: .prerender))
        plan.add(.init(url: "https://a.com/2", kind: .prerender), limit: Lookout.Conditions(memory: .warning).limit)
        #expect(plan.active.map(\.url) == ["https://a.com/2"])
        plan.add(.init(url: "https://a.com/3", kind: .prerender), limit: 9)
        #expect(plan.active.map(\.url) == ["https://a.com/2", "https://a.com/3"])
    }

    @Test func planKeepsAtMostTwoAndPrefersPrerender() {
        var plan = Lookout.Plan()
        let first = plan.add(.init(url: "https://a.com/1", kind: .prefetch))
        let upgraded = plan.add(.init(url: "https://a.com/1", kind: .prerender))
        let downgraded = plan.add(.init(url: "https://a.com/1", kind: .prefetch))
        #expect(first && upgraded && !downgraded)
        #expect(plan.active == [.init(url: "https://a.com/1", kind: .prerender)])
        plan.add(.init(url: "https://a.com/2", kind: .prerender))
        plan.add(.init(url: "https://a.com/3", kind: .prerender))
        #expect(plan.active.map(\.url) == ["https://a.com/2", "https://a.com/3"])
        let removed = plan.remove(url: "https://a.com/2"), again = plan.remove(url: "https://a.com/2")
        #expect(removed && !again)
        let cleared = plan.clear(), clearedAgain = plan.clear()
        #expect(cleared && !clearedAgain)
    }

    @Test func scriptCarriesOnlyThePlannedAddresses() {
        var plan = Lookout.Plan()
        plan.add(.init(url: "https://a.com/x?\"y", kind: .prerender))
        let js = Lookout.script(for: plan, attribute: "l1\"x")
        #expect(js.contains("'data-l1x'"))
        #expect(js.contains("speculationrules"))
        #expect(js.contains(#""source":"list""#))
        #expect(js.contains(#"https:\/\/a.com\/x?\"y"#) || js.contains(#"https://a.com/x?\"y"#))
        #expect(Lookout.script(for: Lookout.Plan(), attribute: "l1").contains("want = []"))
    }

    @Test func typedAddresses() {
        #expect(Lookout.typedAddress("example.com") == "https://example.com/")
        #expect(Lookout.typedAddress("News.Example.co.uk/today") == "https://news.example.co.uk/today")
        #expect(Lookout.typedAddress("http://example.com") == "http://example.com/")
        #expect(Lookout.typedAddress("example") == nil)
        #expect(Lookout.typedAddress("example.c") == nil)
        #expect(Lookout.typedAddress("how to sail") == nil)
        #expect(Lookout.typedAddress("3.14") == nil)
        #expect(Lookout.typedAddress("example.com/logout") == nil)
        #expect(Lookout.typedAddress("ex ample.com") == nil)
    }

    @Test func historyNeedsThreeVisits() {
        #expect(!Lookout.historyQualifies(address: "https://a.com/", visits: 2))
        #expect(Lookout.historyQualifies(address: "https://a.com/", visits: 3))
        #expect(!Lookout.historyQualifies(address: "https://a.com/signout", visits: 30))
    }

    @Test func samePageIgnoresSlashCaseAndFragment() {
        #expect(Lookout.samePage("https://Example.com", "https://example.com/"))
        #expect(Lookout.samePage("https://example.com/a#b", "https://example.com/a"))
        #expect(!Lookout.samePage("https://example.com/a", "https://example.com/b"))
    }

    @Test func warmHostsAreTheMostVisitedSafeOnes() {
        let hosts = Lookout.warmHosts([
            (address: "https://a.com/1", visits: 5), (address: "https://b.com/", visits: 9),
            (address: "https://a.com/2", visits: 4), (address: "https://c.com/logout", visits: 50),
            (address: "https://d.com/", visits: 1), (address: "https://e.com/", visits: 2),
        ])
        #expect(hosts == ["b.com", "a.com", "e.com"])
    }
}

struct LookoutUntilScriptTests {
    private let page = "https://www.bbc.com/news"

    @Test func aRestLoadsUntilTheFirstScriptAndAPressGoesAllTheWay() {
        #expect(Lookout.kind(for: "https://www.bbc.com/sport", on: page, trigger: .rest, untilScript: true) == .prerenderUntilScript)
        #expect(Lookout.kind(for: "https://www.bbc.com/sport", on: page, trigger: .press, untilScript: true) == .prerender)
        // Another site: nothing on a rest, a cookie-less prefetch on a press.
        #expect(Lookout.kind(for: "https://example.org/", on: page, trigger: .rest, untilScript: true) == nil)
        #expect(Lookout.kind(for: "https://example.org/", on: page, trigger: .press, untilScript: true) == .prefetch)
        #expect(Lookout.kind(for: "https://www.bbc.com/logout", on: page, trigger: .rest, untilScript: true) == nil)
        #expect(Lookout.untilScriptRestDelay < Lookout.restDelay)
    }

    @Test func aPressUpgradesTheRestsSpeculation() {
        var plan = Lookout.Plan()
        let first = plan.add(.init(url: "https://a.com/1", kind: .prerenderUntilScript))
        let down = plan.add(.init(url: "https://a.com/1", kind: .prefetch))
        let up = plan.add(.init(url: "https://a.com/1", kind: .prerender))
        let back = plan.add(.init(url: "https://a.com/1", kind: .prerenderUntilScript))
        #expect(first && !down && up && !back)
        #expect(plan.active == [.init(url: "https://a.com/1", kind: .prerender)])
    }

    @Test func theRuleUsesChromiumsKey() {
        var plan = Lookout.Plan()
        plan.add(.init(url: "https://a.com/1", kind: .prerenderUntilScript))
        #expect(Lookout.script(for: plan, attribute: "x").contains("\\\"prerender_until_script\\\"") ||
                Lookout.script(for: plan, attribute: "x").contains("prerender_until_script"))
    }
}
