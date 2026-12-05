import ArgoCore
import Foundation
import Testing

/// The rules file the engine's own matcher reads (ArgoNetworkFilter.h), and the stand-ins lists ask for.
struct NetworkFilterFileTests {
    private func lines(_ list: [String], redirects: Bool = true, paused: [String] = []) -> [String] {
        let rules = DesktopNetworkRules.compile(domains: [], lines: list, redirects: redirects)
        let text = NetworkFilterFile.text(rules: rules, siteExceptions: DesktopNetworkRules.siteExceptions(for: paused, after: rules.count))
        return text.split(separator: "\n").map(String.init)
    }

    private func fields(_ line: String) -> [String] { line.split(separator: "\t", omittingEmptySubsequences: false).map(String.init) }

    @Test func startsWithItsHeaderAndHasElevenFieldsALine() {
        let out = lines(["||ads.example^", "@@||ads.example/ok/$script", "/banner/*/img^$image,third-party"])
        #expect(out.first == NetworkFilterFile.header)
        #expect(out.dropFirst().allSatisfy { fields($0).count == 11 })
    }

    @Test func hostRulesBecomeRequestDomainsWithoutAPattern() throws {
        let line = try #require(lines(["||ads.example^"]).last)
        let f = fields(line)
        #expect(f[0] == "b" && f[1] == "1" && f[5] == "ads.example" && f[10] == "")
        // Every type but the page itself.
        #expect(Int(f[2]) == 4095 & ~1)
    }

    @Test func optionsCarryOver() throws {
        let f = fields(try #require(lines(["/banner/*/img^$image,script,third-party,domain=a.example|~b.a.example,match-case"]).last))
        #expect(f[2] == String(16 | 8))
        #expect(f[3] == "3" && f[4] == "c")
        #expect(f[7] == "a.example" && f[8] == "b.a.example")
        #expect(f[10] == "/banner/*/img^")
    }

    @Test func exceptionsAndImportantRanks() throws {
        let out = lines(["@@||ok.example^", "||bad.example^$important", "@@||site.example^$document"])
        let actions = out.dropFirst().map { fields($0)[0] + fields($0)[1] }
        #expect(Set(actions) == ["a2", "b3", "A2"])
    }

    @Test func pausedSitesAllowEverythingOnTheirPages() throws {
        let out = lines(["||ads.example^"], paused: ["news.example"])
        let pauses = out.filter { fields($0)[0] == "A" }
        #expect(pauses.count == 2)
        #expect(pauses.allSatisfy { fields($0)[1] == "5" && fields($0)[2] == "1" })
        #expect(pauses.contains { fields($0)[10] == "|https://news.example^" })
    }

    @Test func redirectsNameArgosOwnStandIns() throws {
        let out = lines([
            "||googletagservices.com/tag/js/gpt.js$script,redirect=googletagservices_gpt.js",
            "/prebid$script,redirect-rule=noopjs",
            "||ads.example/x.gif$image,redirect=1x1.gif:5",
            "||ads.example/lib.js$redirect=something-argo-lacks.js",
        ])
        let byFilter = Dictionary(out.dropFirst().map { (fields($0)[10].isEmpty ? fields($0)[5] : fields($0)[10], fields($0)) }, uniquingKeysWith: { a, _ in a })
        let gpt = try #require(byFilter.first { $0.key.contains("gpt.js") }?.value)
        #expect(gpt[0] == "r" && gpt[9] == "googletag.js")
        let prebid = try #require(byFilter["/prebid"])
        #expect(prebid[0] == "R" && prebid[9] == "noop.js")
        let gif = try #require(byFilter.first { $0.key.contains("x.gif") }?.value)
        #expect(gif[0] == "r" && gif[9] == "1x1.gif")
        // A stand-in Argo doesn't ship is still a block.
        let lacking = try #require(byFilter.first { $0.key.contains("lib.js") }?.value)
        #expect(lacking[0] == "b" && lacking[9] == "-")
    }

    @Test func theHelpersRulesNeverCarryStandIns() {
        let rules = DesktopNetworkRules.compile(domains: [], lines: [
            "||ads.example/a.js$redirect=noopjs", "/prebid$redirect-rule=noopjs",
        ])
        #expect(rules.count == 1)
        #expect(rules.allSatisfy { $0.resource == nil && $0.action.type == "block" })
        // And the helper's JSON has no field it doesn't know.
        let json = String(decoding: (try? JSONEncoder().encode(rules)) ?? Data(), as: UTF8.self)
        #expect(!json.contains("resource"))
    }

    @Test func anExceptionCantRedirect() {
        #expect(DesktopNetworkRules.compile(domains: [], lines: ["@@||ok.example^$redirect=noopjs"]).isEmpty)
    }

    @Test func everyStandInNameMapsToOneArgoShips() {
        let shipped: Set = ["noop.js", "noop.txt", "noop.html", "noop.css", "noop.json", "1x1.gif",
                            "google-analytics.js", "googletagmanager.js", "googletag.js"]
        #expect(Set(NetworkFilterFile.resources.values).isSubset(of: shipped))
        #expect(NetworkFilterFile.resourceName("NoopJS") == "noop.js")
    }
}
