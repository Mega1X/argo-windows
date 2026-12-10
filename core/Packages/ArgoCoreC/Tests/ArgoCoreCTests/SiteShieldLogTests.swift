import ArgoCore
import Foundation
import Testing

@testable import ArgoCoreC

/// The shield for new sites on Windows: what SiteShield decides with the log, pins and site switches Windows keeps.
@Suite(.serialized)
struct SiteShieldLogTests {
    let start = Date(timeIntervalSince1970: 1_796_000_000)

    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    func reset() {
        SiteShieldLog.visits = SiteShield.Visits()
        SiteShieldLog.pinned = []
        SiteShieldLog.siteOff = []
    }

    @Test func aNewSiteIsShieldedUntilThreeSeparateVisits() {
        reset()
        let page = "https://news.shield-test.example/story"
        #expect(SiteShieldLog.line(page) == "shielded\tshield-test.example")
        #expect(SiteShieldLog.visited(page, at: start))
        // A reload within the half hour doesn't count.
        #expect(!SiteShieldLog.visited(page, at: start.addingTimeInterval(60)))
        #expect(SiteShieldLog.visited(page, at: start.addingTimeInterval(SiteShield.visitGap)))
        #expect(SiteShieldLog.decide(page).isShielded)
        #expect(SiteShieldLog.visited("https://www.shield-test.example/", at: start.addingTimeInterval(2 * SiteShield.visitGap)))
        #expect(SiteShieldLog.line(page) == "open\tfamiliar\tshield-test.example")
    }

    @Test func aPinnedTabOrFavoriteInAnySpaceOpensItsSite() {
        reset()
        let doc = SidebarTabs.write([SidebarTabs.Tab(section: .favorite, id: nil, url: "https://fav-shield.example/", title: "F"),
                                     SidebarTabs.Tab(section: .pinned, id: nil, url: "https://pinned-shield.example/a", title: "A"),
                                     SidebarTabs.Tab(section: .today, id: nil, url: "https://today-shield.example/", title: "T")],
                                    into: SidebarDocument.fresh())
        SiteShieldLog.refresh(sidebar: doc, settings: AppSettings())
        #expect(SiteShieldLog.line("https://www.pinned-shield.example/other") == "open\tpinned\tpinned-shield.example")
        #expect(SiteShieldLog.line("https://fav-shield.example/") == "open\tpinned\tfav-shield.example")
        #expect(SiteShieldLog.decide("https://today-shield.example/").isShielded)
    }

    @Test func theBarTurnsItOffForOneSiteAndOnAgain() throws {
        reset()
        let page = "https://off-shield.example/page"
        let off = take(argo_core_settings_set(#"{"searchEngine": "bing"}"#, "siteShieldSite", page))
        #expect(off.contains("off-shield.example") && off.contains("bing"))
        argo_core_shield_refresh(nil, off)
        #expect(SiteShieldLog.line(page) == "open\tsiteOff\toff-shield.example")
        let on = take(argo_core_settings_set(off, "siteShieldSite", page))
        argo_core_shield_refresh(nil, on)
        #expect(SiteShieldLog.decide(page).isShielded)
        #expect(take(argo_core_settings_set(nil, "siteShieldSite", "data:text/html,hi")) == "")
    }

    @Test func localAndInternalPagesAreNeverShielded() {
        reset()
        #expect(SiteShieldLog.line("http://127.0.0.1:8080/") == "open\tlocal\t127.0.0.1")
        #expect(SiteShieldLog.line("http://localhost:3000/") == "open\tlocal\tlocalhost")
        #expect(SiteShieldLog.line("data:text/html,hi") == "open\tinternal\t")
        #expect(SiteShieldLog.line("file:///C:/a.html") == "open\tinternal\t")
    }

    @Test func theLogIsKeptAndGoesWithHistory() throws {
        reset()
        _ = SiteShieldLog.visited("https://kept-shield.example/", at: start)
        let json = take(argo_core_shield_json())
        reset()
        #expect(argo_core_shield_load(json) == 0)
        #expect(SiteShieldLog.visits.count(for: "https://kept-shield.example/") == 1)
        SiteShieldLog.historyCleared(.allTime)
        #expect(SiteShieldLog.visits.count(for: "https://kept-shield.example/") == 0)
    }

    @Test func throughTheCFunctions() {
        reset()
        #expect(argo_core_shield_visit("https://c-shield.example/", 1_796_000_000) == 1)
        #expect(argo_core_shield_visit("https://c-shield.example/", 1_796_000_010) == 0)
        #expect(take(argo_core_shield_decide("https://c-shield.example/")) == "shielded\tc-shield.example")
    }

    @Test func aFirstLaunchSeedsTheLogFromHistory() {
        reset()
        let seeded = SiteShield.seeded(from: [("https://seed-shield.example/", 4, start), ("https://once-shield.example/", 1, start)])
        #expect(seeded.isFamiliar(site: "seed-shield.example"))
        #expect(!seeded.isFamiliar(site: "once-shield.example"))
        #expect(argo_core_shield_load(nil) == 1)
        #expect(argo_core_shield_load("not json") == 1)
    }

    @Test func theBarHasIt() {
        for typed in ["extra protection", "shield"] {
            let r = CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google)
            #expect(r.rows.first?.kind == .command && r.rows.first?.url == "siteShieldSite", "\(typed)")
        }
    }
}
