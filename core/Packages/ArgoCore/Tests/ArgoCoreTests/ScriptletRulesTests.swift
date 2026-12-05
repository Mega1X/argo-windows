import ArgoCore
import Foundation
#if canImport(JavaScriptCore)
import JavaScriptCore
#endif
import Testing

struct ScriptletRulesTests {
    private let rules = ScriptletRules(lines: [
        "news.example##+js(remove-class, has-paywall|no-scroll, body)",
        "news.example,blog.example##+js(ra, onclick|oncopy)",
        "shop.example##+js(set-cookie, cookie_consent, accepted)",
        "shop.example##+js(set-local-storage-item, adblockWarningSeen, true)",
        "video.example##+js(rmnt, script, adblock)",
        "news.example##+js(aopr, adsbygoogle)",              // needs the page's world: skipped
        "news.example##+js(set-cookie, session, abc123secret)", // not a consent value: refused
        "##+js(remove-class, ad)",                            // every site: too broad
        "sub.news.example#@#+js(ra, onclick|oncopy)",
    ])

    @Test func scopedScriptletsRunOnTheirSites() {
        #expect(rules.calls(host: "news.example").map(\.name) == ["removeClass", "removeAttr"])
        #expect(rules.calls(host: "www.news.example").count == 2)
        #expect(rules.calls(host: "blog.example").map(\.name) == ["removeAttr"])
        #expect(rules.calls(host: "shop.example").map(\.name) == ["setCookie", "setLocalItem"])
        #expect(rules.calls(host: "other.example").isEmpty)
        #expect(rules.script(host: "other.example") == "")
    }

    @Test func exceptionsTurnOneOff() {
        #expect(rules.calls(host: "sub.news.example").map(\.name) == ["removeClass"])
    }

    @Test func pageWorldScriptletsAndUnsafeValuesAreLeftOut() {
        #expect(rules.skipped == 3)
        #expect(!rules.calls(host: "news.example").contains { $0.args.contains("abc123secret") })
    }

    @Test func argumentsSplitLikeTheLists() {
        #expect(ScriptletRules.splitArgs("a, b\\, c, 'd, e'") == ["a", "b, c", "d, e"])
    }

    #if canImport(JavaScriptCore) // runs page JavaScript; Windows checks it in the browser
    @Test func theScriptCompilesAndRunsOnlyItsOwnCalls() throws {
        let script = rules.script(host: "shop.example")
        #expect(script.contains("\"setCookie\",\"cookie_consent\",\"accepted\""))
        let context = try #require(JSContext())
        var failure: String?
        context.exceptionHandler = { _, e in failure = e?.toString() }
        let literal = String(decoding: try JSONSerialization.data(withJSONObject: [script]), as: UTF8.self).dropFirst().dropLast()
        context.evaluateScript("new Function(\(literal))")
        #expect(failure == nil, "\(failure ?? "")")
        #expect(!script.contains("fetch(") && !script.contains("XMLHttpRequest"))
    }
    #endif

    @Test func aDownloadedListKeepsItsScriptlets() {
        let list = DesktopHidingRules.read("""
        [Adblock Plus 2.0]
        news.example##.ad-box
        news.example##+js(set-local-storage-item, argoSeen, true)
        news.example##+js(aopr, adsbygoogle)
        """, address: "fixture", fetched: .distantPast)
        let rules = ScriptletRules(lines: list.hidingRules)
        #expect(rules.calls(host: "news.example").map(\.name) == ["setLocalItem"])
        #expect(DesktopHidingRules(lines: list.hidingRules).css(host: "news.example").contains(".ad-box"))
    }
}
