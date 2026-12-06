import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// Downloaded lists: which to fetch, how a fetched one is kept (the Mac's Blocklists format), and that the
/// blocker then stops what they list.
@Suite(.serialized)
struct BlockListsTests {
    static let easyList = "https://easylist.to/easylist/easylist.txt"
    static let list = """
    [Adblock Plus 2.0]
    ! Title: Argo test list
    ||ads.listed-only.example^
    /banner-ads/*$image
    @@||ads.listed-only.example/allowed.js
    example.org##.ad-box
    """

    func folder() -> URL {
        let url = FileManager.default.temporaryDirectory.appendingPathComponent("argo-lists-\(UUID().uuidString)")
        try? FileManager.default.createDirectory(at: url, withIntermediateDirectories: true)
        return url
    }

    @Test func theStandardListsAreDueWithoutCopies() {
        let due = BlockLists.due(settings: AppSettings(), folder: folder(), now: Date(), atLaunch: true)
        #expect(due == DesktopFilterList.standardAddresses)
        #expect(due.first == Self.easyList)
    }

    @Test func aKeptListIsDueAgainOnceOld() throws {
        let dir = folder()
        let then = Date(timeIntervalSince1970: 1_800_000_000)
        #expect(BlockLists.store(Self.list, for: Self.easyList, in: dir, now: then).hasPrefix("kept"))
        let stamp = try #require(BlockLists.fetched(in: dir, for: Self.easyList))
        #expect(abs(stamp.timeIntervalSince(then)) < 1)
        let settings = AppSettings()
        #expect(!BlockLists.due(settings: settings, folder: dir, now: then + 3600, atLaunch: true).contains(Self.easyList))
        #expect(BlockLists.due(settings: settings, folder: dir, now: then + 2 * 86400, atLaunch: true).contains(Self.easyList))
        #expect(!BlockLists.due(settings: settings, folder: dir, now: then + 2 * 86400, atLaunch: false).contains(Self.easyList))
        #expect(BlockLists.due(settings: settings, folder: dir, now: then - 60, atLaunch: false).contains(Self.easyList))
    }

    @Test func aListIsKeptAsTheMacKeepsIt() throws {
        let dir = folder()
        _ = BlockLists.store(Self.list, for: Self.easyList, in: dir, now: Date())
        let file = dir.appendingPathComponent(CustomBlocklist.cacheFileName(for: Self.easyList))
        let kept = try #require(CachedBlocklist(text: String(contentsOf: file, encoding: .utf8)))
        #expect(kept.url == Self.easyList)
        #expect(kept.title == "Argo test list")
        #expect(kept.hasNetworkSource)
        #expect(kept.networkRules.contains("/banner-ads/*$image"))
        #expect(kept.hidingRules.contains("example.org##.ad-box"))
    }

    @Test func aBigListsDateIsReadFromItsFirstLines() throws {
        let dir = folder()
        let rules = (0..<5000).map { "||tracker-\($0).example^" }.joined(separator: "\n")
        _ = BlockLists.store(rules, for: Self.easyList, in: dir, now: Date())
        let size = try FileManager.default.attributesOfItem(atPath: BlockLists.file(in: dir, for: Self.easyList).path)[.size] as? Int
        #expect((size ?? 0) > 16 << 10)
        #expect(BlockLists.fetched(in: dir, for: Self.easyList) != nil)
    }

    @Test func aPageThatIsntAListIsNotKept() {
        let dir = folder()
        _ = BlockLists.store(Self.list, for: Self.easyList, in: dir, now: Date())
        let before = try? String(contentsOf: BlockLists.file(in: dir, for: Self.easyList), encoding: .utf8)
        #expect(BlockLists.store("", for: Self.easyList, in: dir, now: Date()) == "no rules")
        #expect((try? String(contentsOf: BlockLists.file(in: dir, for: Self.easyList), encoding: .utf8)) == before)
    }

    @Test func theBlockerStopsWhatAKeptListLists() {
        let dir = folder()
        _ = BlockLists.store(Self.list, for: Self.easyList, in: dir, now: Date())
        let settings = AppSettings()
        let kept = BlockLists.kept(settings: settings, folder: dir)
        #expect(kept.count == 1)
        let with = Blocker(domains: "", filters: "", settings: settings, lists: kept)
        let without = Blocker(domains: "", filters: "", settings: settings)
        let page = "https://news.example/"
        #expect(with.verdict(url: "https://ads.listed-only.example/a.js", page: page, type: "script") != .allow)
        #expect(with.verdict(url: "https://cdn.example/banner-ads/1.png", page: page, type: "image") == .filter)
        #expect(with.verdict(url: "https://ads.listed-only.example/allowed.js", page: page, type: "script") == .allow)
        #expect(without.verdict(url: "https://cdn.example/banner-ads/1.png", page: page, type: "image") == .allow)
        #expect(with.summary.hasSuffix("1 downloaded list"))
    }

    @Test func aListSwitchedOffIsNotUsed() {
        let dir = folder()
        _ = BlockLists.store(Self.list, for: Self.easyList, in: dir, now: Date())
        var settings = AppSettings()
        settings.setFilterList(Self.easyList, enabled: false)
        #expect(BlockLists.kept(settings: settings, folder: dir).isEmpty)
        #expect(!BlockLists.due(settings: settings, folder: dir, now: Date(), atLaunch: true).contains(Self.easyList))
    }

    @Test func aListKeepsWorkingWithArgosOwnListsOff() {
        let dir = folder()
        _ = BlockLists.store(Self.list, for: Self.easyList, in: dir, now: Date())
        var settings = AppSettings()
        settings.blockAdsAndTrackers = false
        let b = Blocker(domains: "doubleclick.net\n", filters: "", settings: settings, lists: BlockLists.kept(settings: settings, folder: dir))
        #expect(b.enabled)
        #expect(b.verdict(url: "https://cdn.example/banner-ads/1.png", page: "https://news.example/", type: "image") == .filter)
        #expect(b.verdict(url: "https://doubleclick.net/x.js", page: "https://news.example/", type: "script") == .allow)
    }

    /// Run by BlockerTests' own C test, so the two never load the shared blocker at once.
    func throughTheCFunctions() {
        let dir = folder()
        let due = argo_core_block_lists_due(nil, dir.path, 1)
        defer { argo_core_free(due) }
        #expect(String(cString: due).split(separator: "\n").count == DesktopFilterList.standardAddresses.count)
        let kept = argo_core_block_list_store(dir.path, Self.easyList, Self.list)
        defer { argo_core_free(kept) }
        #expect(String(cString: kept).hasPrefix("kept"))
        let summary = argo_core_blocker_load("", "", nil, dir.path)
        defer { argo_core_free(summary) }
        #expect(String(cString: summary).hasSuffix("1 downloaded list"))
        #expect(argo_core_blocker_verdict("https://cdn.example/banner-ads/1.png", "https://news.example/", "image") == 2)
        let page = argo_core_page_filter("https://example.org/")
        defer { argo_core_free(page) }
        #expect(String(cString: page).contains(".ad-box{display:none!important}"))
        let elsewhere = argo_core_page_filter("https://news.example/")
        defer { argo_core_free(elsewhere) }
        #expect(String(cString: elsewhere) == "")
    }
}
