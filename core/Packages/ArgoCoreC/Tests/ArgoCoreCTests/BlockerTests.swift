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
}
