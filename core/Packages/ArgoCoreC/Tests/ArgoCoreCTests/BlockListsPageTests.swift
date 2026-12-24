import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// Settings ▸ Block lists: its state, its changes, and what the blocker then does with the person's own filters.
struct BlockListsPageTests {
    let folder: URL = {
        let url = FileManager.default.temporaryDirectory.appendingPathComponent("argo-lists-page-\(UUID().uuidString)")
        try? FileManager.default.createDirectory(at: url, withIntermediateDirectories: true)
        return url
    }()
    let mine = "https://lists.example/mine.txt"

    func groups(_ json: String?) throws -> [String: [[String: Any]]] {
        let state = try #require(JSONSerialization.jsonObject(with: Data(BlockListsPage.state(json: json, folder: folder).utf8)) as? [String: Any])
        let all = try #require(state["groups"] as? [[String: Any]])
        return Dictionary(uniqueKeysWithValues: all.map { ($0["title"] as? String ?? "", $0["rows"] as? [[String: Any]] ?? []) })
    }

    func changed(_ key: String, _ value: String, _ json: String?) throws -> String {
        try #require(BlockListsPage.changing(key, value, json: json, folder: folder).json)
    }

    @Test func everyListOfTheCatalogIsThere() throws {
        let all = try groups(nil)
        #expect(all.values.joined().count == DesktopFilterList.catalog.count + 1)
        #expect(all["Your lists"] == nil)
        let ads = try #require(all["Ads"])
        #expect(ads.first?["id"] as? String == "argo" && ads.first?["on"] as? Bool == true)
        let on = Set(all.values.joined().filter { $0["on"] as? Bool == true }.compactMap { $0["id"] as? String })
        #expect(on == Set(DesktopFilterList.standardAddresses + ["argo"]))
    }

    @Test func aListIsSwitchedAddedAndRemoved() throws {
        let german = try #require(DesktopFilterList.catalog.first { $0.name == "German" }?.address)
        var json = try changed("on", german, nil)
        #expect(settingsLoaded(json).settings.customBlocklists.contains(german))
        json = try changed("off", german, json)
        #expect(!settingsLoaded(json).settings.customBlocklists.contains(german))
        json = try changed("off", "argo", json)
        #expect(!settingsLoaded(json).settings.blockAdsAndTrackers)

        json = try changed("add", mine, json)
        #expect(try groups(json)["Your lists"]?.first?["name"] as? String == "lists.example")
        #expect(BlockListsPage.changing("add", mine, json: json, folder: folder).note == "That list is already here.")
        #expect(BlockListsPage.changing("add", "not a list", json: json, folder: folder).json == nil)
        #expect(BlockListsPage.changing("on", "https://unknown.example/", json: json, folder: folder).json == nil)
        _ = BlockLists.store("! Title: Mine\n||ads.example^\n", for: mine, in: folder, now: Date())
        #expect(try groups(json)["Your lists"]?.first?["name"] as? String == "Mine")
        json = try changed("off", mine, json)
        #expect(try groups(json)["Your lists"]?.first?["on"] as? Bool == false)
        json = try changed("remove", mine, json)
        #expect(try groups(json)["Your lists"] == nil)
        #expect(!FileManager.default.fileExists(atPath: BlockLists.file(in: folder, for: mine).path))
        #expect(BlockListsPage.changing("remove", german, json: json, folder: folder).json == nil)
    }

    @Test func myFiltersBlockAndAllow() throws {
        let json = try changed("filters", "||own.example^\nexample.org##.promo\n@@||cdn.example/ok.js", nil)
        let s = settingsLoaded(json).settings
        let page = "https://news.example/"
        let b = Blocker(domains: "", filters: "", settings: s)
        #expect(b.verdict(url: "https://own.example/a.js", page: page, type: "script") != .allow)
        #expect(b.verdict(url: "https://cdn.example/ok.js", page: page, type: "script") == .allow)
        let off = settingsLoaded(try changed("useFilters", "0", json)).settings
        #expect(Blocker(domains: "", filters: "", settings: off).verdict(url: "https://own.example/a.js", page: page, type: "script") == .allow)
        #expect(settingsLoaded(try changed("filters", "  \n", json)).settings.personalBlockFilters == nil)
    }
}
