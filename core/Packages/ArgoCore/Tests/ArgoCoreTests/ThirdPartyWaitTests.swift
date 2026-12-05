import ArgoCore
import Foundation
#if canImport(JavaScriptCore)
import JavaScriptCore
#endif
import Testing

struct ThirdPartyWaitTests {
    @Test(arguments: [
        ("https://www.youtube.com/embed/abc", "https://news.example/a", "YouTube"),
        ("https://www.youtube-nocookie.com/embed/abc?start=3", "https://news.example/a", "YouTube"),
        ("https://player.vimeo.com/video/1", "https://blog.example.co.uk/", "Vimeo"),
        ("https://www.google.com/maps/embed?pb=1", "https://cafe.example/", "Google Maps"),
        ("https://open.spotify.com/embed/track/1", "https://music.example/", "Spotify"),
        ("https://platform.twitter.com/embed/Tweet.html?id=1", "https://news.example/", "X"),
    ])
    func embedsFromOtherSitesWait(frame: String, page: String, name: String) {
        #expect(ThirdPartyWait.heldEmbed(frame, on: page) == name)
    }

    @Test(arguments: [
        ("https://www.youtube.com/embed/abc", "https://www.youtube.com/watch?v=abc"), // its own site
        ("https://www.youtube.com/watch?v=abc", "https://news.example/"), // not an embed
        ("https://js.stripe.com/v3/elements-inner", "https://shop.example/"), // payments never wait
        ("https://www.google.com/recaptcha/api2/anchor", "https://shop.example/"), // robot checks
        ("https://accounts.google.com/gsi/iframe", "https://shop.example/"), // sign-in
        ("cra://newtab", "https://news.example/"),
        ("javascript:alert(1)", "https://news.example/"),
    ])
    func everythingElseLoadsAtOnce(frame: String, page: String) {
        #expect(ThirdPartyWait.heldEmbed(frame, on: page) == nil)
    }

    @Test func paymentsRobotChecksAndSignInNeverWait() {
        #expect(ThirdPartyWait.neverWaits(scriptAddress: "https://js.stripe.com/v3/"))
        #expect(ThirdPartyWait.neverWaits(scriptAddress: "https://www.paypalobjects.com/api/checkout.js"))
        #expect(ThirdPartyWait.neverWaits(scriptAddress: "https://www.google.com/recaptcha/api.js"))
        #expect(ThirdPartyWait.neverWaits(scriptAddress: "https://challenges.cloudflare.com/turnstile/v0/api.js"))
        #expect(ThirdPartyWait.neverWaits(scriptAddress: "https://appleid.cdn-apple.com/appleauth/static/jsapi/appleid/1/en_US/appleid.auth.js"))
        #expect(!ThirdPartyWait.neverWaits(scriptAddress: "https://www.googletagmanager.com/gtag/js"))
        #expect(!ThirdPartyWait.neverWaits(scriptAddress: "https://notstripe.com/x.js"))
    }

    /// The list Blink holds (the engine patch) and this one are the same.
    @Test func theEnginesListIsThisOne() throws {
        let repo = URL(fileURLWithPath: #filePath).deletingLastPathComponent().deletingLastPathComponent()
            .deletingLastPathComponent().deletingLastPathComponent().deletingLastPathComponent()
        let patch = try String(contentsOf: repo.appendingPathComponent("engine/chromium/patches/cra-third-parties-wait.patch"), encoding: .utf8)
        let block = try #require(patch.components(separatedBy: "kNeverHeld[] = {").last?.components(separatedBy: "};").first)
        let names = block.components(separatedBy: "\"").enumerated().filter { $0.offset % 2 == 1 }.map(\.element)
        #expect(names == ThirdPartyWait.neverWaits)
    }

    #if canImport(JavaScriptCore) // runs page JavaScript; Windows checks it in the browser
    @Test func thePlaceholderScriptCompilesAndNamesEveryEmbed() throws {
        let script = ThirdPartyWait.placeholderScript()
        let context = try #require(JSContext())
        var failure: String?
        context.exceptionHandler = { _, e in failure = e?.toString() }
        let literal = String(decoding: try JSONSerialization.data(withJSONObject: [script]), as: UTF8.self).dropFirst().dropLast()
        context.evaluateScript("new Function(\(literal))")
        #expect(failure == nil, "\(failure ?? "")")
        for embed in ThirdPartyWait.embeds { #expect(script.contains(embed.prefix.lowercased())) }
        #expect(script.contains(ThirdPartyWait.releaseKey))
        #expect(script.contains("<span>Click to load</span>"))
    }
    #endif

    @Test func perSiteOffAndTheMainSwitch() throws {
        var settings = try JSONDecoder().decode(AppSettings.self, from: Data("{}".utf8))
        #expect(settings.thirdPartiesWait(on: "https://news.example/a"))
        settings.toggleThirdPartiesWait(on: "news.example")
        #expect(!settings.thirdPartiesWait(on: "https://news.example/a"))
        #expect(settings.thirdPartiesWait(on: "https://other.example/"))
        settings.toggleThirdPartiesWait(on: "news.example")
        #expect(settings.thirdPartiesWaitOffHosts == nil)
        settings.thirdPartiesWait = false
        #expect(!settings.thirdPartiesWait(on: "https://other.example/"))
    }
}
