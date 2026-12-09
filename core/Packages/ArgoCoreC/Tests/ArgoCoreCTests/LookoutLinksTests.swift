import ArgoCore
import Foundation
import Testing

@testable import ArgoCoreC

struct LookoutLinksTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    let page = "https://news.example.com/"

    func rest(_ link: String, on page: String? = nil, settings: String? = nil, flags: Int32 = 0, memory: Int32 = 40) -> String {
        take(argo_core_lookout_rest(settings, page ?? self.page, link, flags, memory))
    }

    @Test func aRestOnASameSiteLinkLoadsItUntilItsFirstScript() {
        #expect(rest("https://news.example.com/story/1") == "prerender_until_script\t2")
        #expect(rest("https://www.example.com/about") == "prerender_until_script\t2")
    }

    @Test func aRestOnAnotherSiteOrTheSamePageStartsNothing() {
        #expect(rest("https://other.org/") == "")
        #expect(rest("https://news.example.com/#top") == "")
        #expect(rest("") == "")
        // Argo's own pages and files aren't pages to look out from.
        #expect(rest("file:///C:/a.html", on: "file:///C:/b.html") == "")
        #expect(rest("https://news.example.com/x", on: "data:text/html,hi") == "")
    }

    @Test func neverAnAddressThatChangesSomething() {
        for link in ["https://news.example.com/logout", "https://news.example.com/account/sign-out",
                     "https://news.example.com/cart", "https://news.example.com/item/4/delete",
                     "https://news.example.com/unsubscribe?list=1", "https://news.example.com/go?action=vote",
                     "https://news.example.com/verify?token=abc", "javascript:alert(1)", "mailto:a@example.com"] {
            #expect(rest(link) == "", "\(link)")
        }
    }

    @Test func neverIncognitoOnBatterySaverOrAMeteredConnection() {
        let link = "https://news.example.com/story/1"
        #expect(rest(link, flags: 1) == "")
        #expect(rest(link, flags: 2) == "")
        #expect(rest(link, flags: 4) == "")
    }

    @Test func oneWhileMemoryIsShortNoneWhenCritical() {
        let link = "https://news.example.com/story/1"
        #expect(rest(link, memory: 89) == "prerender_until_script\t2")
        #expect(rest(link, memory: 92) == "prerender_until_script\t1")
        #expect(rest(link, memory: 97) == "")
    }

    @Test func theSwitchAndTheSitesOff() {
        let link = "https://news.example.com/story/1"
        #expect(rest(link, settings: #"{"lookout": false}"#) == "")
        #expect(argo_core_lookout_site_on(#"{"lookout": false}"#, page) == 0)
        // The bar's Load Pages Early on This Site turns the site off, then on again; other keys stay.
        let off = take(argo_core_settings_set(#"{"searchEngine": "bing", "unknownKey": 3}"#, "lookoutSite", page))
        #expect(off.contains("news.example.com") && off.contains("unknownKey") && off.contains("bing"))
        #expect(rest(link, settings: off) == "")
        #expect(argo_core_lookout_site_on(off, page) == 0)
        #expect(argo_core_lookout_site_on(off, "https://other.org/") == 1)
        let on = take(argo_core_settings_set(off, "lookoutSite", page))
        #expect(rest(link, settings: on) == "prerender_until_script\t2")
        #expect(argo_core_lookout_site_on(nil, page) == 1)
        // The settings page's switch, on by default.
        let row = SettingsPage.rows(nil).first { $0.key == "lookout" }
        #expect(row?.value == "1" && row?.label == "Load pages before you click")
        let switchedOff = take(argo_core_settings_set(nil, "lookout", "0"))
        #expect(SettingsPage.rows(switchedOff).first { $0.key == "lookout" }?.value == "0")
    }

    @Test func aPlanHoldsTwoAndAPrerenderReplacesAPrefetch() {
        var plan = take(argo_core_lookout_plan("", "prerender_until_script", "https://a.example/1", 2))
        plan = take(argo_core_lookout_plan(plan, "prerender_until_script", "https://a.example/2", 2))
        plan = take(argo_core_lookout_plan(plan, "prerender_until_script", "https://a.example/3", 2))
        #expect(plan == "prerender_until_script\thttps://a.example/2\nprerender_until_script\thttps://a.example/3")
        // Under memory pressure a page keeps one.
        #expect(take(argo_core_lookout_plan(plan, "prerender_until_script", "https://a.example/4", 1))
            == "prerender_until_script\thttps://a.example/4")
        // A link the pointer left goes.
        #expect(take(argo_core_lookout_plan(plan, "", "https://a.example/2", 2)) == "prerender_until_script\thttps://a.example/3")
        #expect(take(argo_core_lookout_plan("prefetch\thttps://a.example/1", "prerender_until_script", "https://a.example/1", 2))
            == "prerender_until_script\thttps://a.example/1")
    }

    @Test func theScriptAddsRulesWithAPrefetchBesideEach() {
        let script = take(argo_core_lookout_script("prerender_until_script\thttps://a.example/1", "lab12"))
        #expect(script.contains("speculationrules"))
        #expect(script.contains("data-lab12'") && script.contains("data-lab12p'"))
        #expect(script.contains(#""prerender_until_script":[{"#) && script.contains(#""prefetch":[{"#))
        #expect(script.contains("https:\\/\\/a.example\\/1") || script.contains("https://a.example/1"))
        // An empty plan's script takes Argo's rules out of the page.
        let empty = take(argo_core_lookout_script("", "lab12"))
        #expect(empty.contains("e.remove()") && !empty.contains("prefetch"))
    }

    @Test func theBarHasTheSitesSwitch() {
        let r = CommandBar.rows(for: "load early", tabs: [], shown: nil, history: [], engine: .google)
        #expect(r.rows.first?.kind == .command && r.rows.first?.url == "lookoutSite")
    }
}
