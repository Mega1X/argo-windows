import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// "Block third-party ads and trackers": listed domains stop unless first-party, Argo's filters stop the
/// loaders that move domains, and the switch and a paused site turn it off.
struct BlockerTests {
    static let lists: (domains: String, filters: String) = {
        let here = URL(fileURLWithPath: #filePath)
        let folder = here.deletingLastPathComponent().appendingPathComponent("../../../../resources/blocklist").standardized
        let domains = (try? String(contentsOf: folder.appendingPathComponent("domains.txt"), encoding: .utf8)) ?? ""
        let filters = (try? String(contentsOf: folder.appendingPathComponent("filters.txt"), encoding: .utf8)) ?? ""
        return (domains, filters)
    }()

    func blocker(_ settings: AppSettings = AppSettings()) -> Blocker {
        Blocker(domains: Self.lists.domains, filters: Self.lists.filters, settings: settings)
    }

    @Test func argosListsShip() {
        #expect(Self.lists.domains.contains("\ndoubleclick.net\n"))
        #expect(Self.lists.filters.contains("||aqle3.com^"))
    }

    @Test func aListedDomainStopsOnOtherSites() {
        let b = blocker()
        #expect(b.verdict(url: "https://doubleclick.net/ad.js", page: "https://news.example/", type: "script") == .domain)
        #expect(b.verdict(url: "https://ad.doubleclick.net/x.gif", page: "https://news.example/a", type: "image") == .domain)
        #expect(b.verdict(url: "https://www.google-analytics.com/analytics.js", page: nil, type: "script") == .domain)
        #expect(b.verdict(url: "https://example.com/app.js", page: "https://news.example/", type: "script") == .allow)
    }

    @Test func firstPartyAndThePageItselfAreNeverStopped() {
        let b = blocker()
        #expect(b.verdict(url: "https://ad.doubleclick.net/x.js", page: "https://www.doubleclick.net/", type: "script") == .allow)
        #expect(b.verdict(url: "https://doubleclick.net/", page: "https://news.example/", type: "main_frame") == .allow)
        #expect(b.verdict(url: "data:text/plain,hi", page: "https://news.example/", type: "script") == .allow)
    }

    @Test func argosFiltersStopLoadersThatMoveDomains() {
        let b = blocker()
        #expect(b.verdict(url: "https://abcdefghij.com/tag.min.js", page: "https://readopm.com/", type: "script") == .filter)
        #expect(b.verdict(url: "https://aqle3.com/anything", page: "https://readopm.com/", type: "script") == .filter
            || b.verdict(url: "https://aqle3.com/anything", page: "https://readopm.com/", type: "script") == .domain)
    }

    @Test func theSwitchAndAPausedSiteTurnItOff() {
        var off = AppSettings()
        off.blockAdsAndTrackers = false
        #expect(blocker(off).verdict(url: "https://doubleclick.net/ad.js", page: "https://news.example/", type: "script") == .allow)
        #expect(blocker(off).summary == "off in settings")
        var paused = AppSettings()
        paused.pausedFilterHosts = ["news.example"]
        #expect(blocker(paused).verdict(url: "https://doubleclick.net/ad.js", page: "https://news.example/", type: "script") == .allow)
        #expect(blocker(paused).verdict(url: "https://doubleclick.net/ad.js", page: "https://other.example/", type: "script") == .domain)
    }

    @Test func theLibraryAnswersFromWhatItLoaded() {
        let summary = argo_core_blocker_load(Self.lists.domains, Self.lists.filters, nil, nil)
        defer { argo_core_free(summary) }
        #expect(String(cString: summary).hasSuffix("filter rules"))
        #expect(argo_core_blocker_verdict("https://doubleclick.net/ad.js", "https://news.example/", "script") == 1)
        #expect(argo_core_blocker_verdict("https://example.com/", "", "image") == 0)
        // Loaded again with a downloaded list kept (BlockListsTests): its rules replace the blocker whole.
        BlockListsTests().throughTheCFunctions()
    }

    static let hidingList = """
    [Adblock Plus 2.0]
    ##.ad_banner
    news.example##.sponsored
    news.example#@#.ad_banner
    shop.example##+js(remove-class, ad-wall, body)
    ||ads.listed-only.example^
    """

    func listed(_ settings: AppSettings = AppSettings()) -> Blocker {
        let list = DesktopHidingRules.read(Self.hidingList, address: "https://lists.example/hiding.txt", fetched: Date())
        return Blocker(domains: "", filters: "", settings: settings, lists: [list])
    }

    /// The lists' hiding rules reach the page itself, as the Mac's page filter does: a generic rule everywhere, a
    /// site's own rules on that site, its exceptions taking a generic rule back, and its scriptlets.
    @Test func aDownloadedListHidesAdsOnThePage() {
        let b = listed()
        let other = b.pageScript(url: "https://other.example/a")
        #expect(other.contains(".ad_banner{display:none!important}"))
        #expect(!other.contains(".sponsored"))
        #expect(other.contains("location.hostname!==\"other.example\""))
        #expect(other.contains("window!==window.top"))
        let news = b.pageScript(url: "https://www.news.example/story")
        #expect(news.contains(".sponsored{display:none!important}"))
        #expect(!news.contains(".ad_banner"))
        let shop = b.pageScript(url: "https://shop.example/")
        #expect(shop.contains("\"ad-wall\""))
        #expect(b.summary.contains("hiding rules and scriptlets"))
    }

    /// YouTube's video ads go with or without a downloaded list, while ads are blocked there.
    @Test func youTubeSkipsVideoAds() {
        let youTube = "https://www.youtube.com/watch?v=1"
        let script = blocker().pageScript(url: youTube)
        #expect(script.contains("ad-showing") && script.contains("location.hostname!==\"www.youtube.com\""))
        #expect(blocker().pageScript(url: "https://youtube.example/") == "")
        var off = AppSettings()
        off.blocksAdsAndTrackers = false
        #expect(Blocker(domains: "", filters: "", settings: off).pageScript(url: youTube) == "")
        #expect(blocker().pausing(["www.youtube.com"]).pageScript(url: youTube) == "")
    }

    @Test func nothingIsHiddenWithoutAListOnAPausedSiteOrOffTheWeb() {
        #expect(blocker().pageScript(url: "https://other.example/") == "")
        var paused = AppSettings()
        paused.pausedFilterHosts = ["other.example"]
        #expect(listed(paused).pageScript(url: "https://other.example/") == "")
        #expect(listed().pageScript(url: "file:///C:/page.html") == "")
        #expect(listed().pageScript(url: "about:blank") == "")
        #expect(listed().pageScript(url: "argo://start") == "")
    }
}

/// The site controls' Ad Blocking row: the blocker in use takes the paused hosts again, its rules kept.
struct BlockerPauseTests {
    @Test func pausingKeepsTheRulesAndLeavesTheHostAlone() {
        let b = Blocker(domains: "doubleclick.net\n", filters: "", settings: AppSettings())
        #expect(b.verdict(url: "https://doubleclick.net/a.js", page: "https://news.example/", type: "script") == .domain)
        let paused = b.pausing(["news.example"])
        #expect(paused.verdict(url: "https://doubleclick.net/a.js", page: "https://news.example/", type: "script") == .allow)
        #expect(paused.verdict(url: "https://doubleclick.net/a.js", page: "https://other.example/", type: "script") == .domain)
        #expect(paused.summary == b.summary)
        #expect(paused.pausing([]).verdict(url: "https://doubleclick.net/a.js", page: "https://news.example/",
                                           type: "script") == .domain)
    }
}
