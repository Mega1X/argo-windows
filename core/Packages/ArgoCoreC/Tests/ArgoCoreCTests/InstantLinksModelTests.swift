import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// Instant Links with Windows' on-device model: the Mac's prompt and rules, and Google's results read as Arc reads them.
struct InstantLinksModelTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    func object(_ text: String) throws -> [String: Any] {
        try #require(JSONSerialization.jsonObject(with: Data(text.utf8)) as? [String: Any])
    }

    var on: AppSettings {
        var s = AppSettings()
        s.instantLinks = true
        return s
    }

    @Test func offUntilSettingsTurnsItOn() throws {
        #expect(try object(InstantLinksModel.request(settings: AppSettings(), phrase: "pizza"))["state"] as? String == "off")
        #expect(try object(InstantLinksModel.request(settings: on, phrase: "  "))["state"] as? String == "empty")
        let request = try object(InstantLinksModel.request(settings: on, phrase: " top 3 pizza places in naples "))
        #expect(request["state"] as? String == "ok")
        #expect(request["prompt"] as? String == "top 3 pizza places in naples")
        #expect((request["instructions"] as? String)?.contains("Google searches") == true)
        #expect((request["schema"] as? String)?.contains("\"maxItems\":4") == true)
    }

    @Test func theAnswerIsCheckedByTheMacsRules() throws {
        let plan = try object(InstantLinksModel.plan(
            output: #"{"title":"Pizza in Naples","format":"tab","searches":[{"query":"best pizza naples","count":3}]}"#,
            phrase: "top 3 pizza places in naples"))
        #expect(plan["state"] as? String == "ok")
        #expect(plan["format"] as? String == "tab")
        #expect(plan["fellBack"] as? Bool == false)
        let searches = try #require(plan["searches"] as? [[String: Any]])
        #expect(searches.count == 1 && searches[0]["query"] as? String == "best pizza naples")
        #expect((searches[0]["count"] as? NSNumber)?.intValue == 3)
    }

    @Test func withoutAnAnswerThePhraseIsSearchedAsTyped() throws {
        for output in ["", "not json", #"{"title":"X","format":"tab","searches":[]}"#] {
            let plan = try object(InstantLinksModel.plan(output: output, phrase: "a folder of lasagna recipes"))
            #expect(plan["fellBack"] as? Bool == true, "\(output)")
            #expect(plan["format"] as? String == "folder")
            let searches = try #require(plan["searches"] as? [[String: Any]])
            #expect(searches.first?["query"] as? String == InstantLinks.plainPlan(for: "a folder of lasagna recipes").searches[0].query)
        }
    }

    @Test func resultsAreWebPagesOnlyAndGooglesOwnAreLeftOut() throws {
        let json = #"{"links":["https://www.google.com/url?q=https://a.example/&sa=U","https://maps.google.com/x","https://b.example/","https://b.example/","javascript:void(0)","https://c.example/"],"blocked":false}"#
        let read = try object(InstantLinksModel.results(json: json, limit: 2))
        #expect(read["links"] as? [String] == ["https://a.example/", "https://b.example/"])
        #expect(read["blocked"] as? Bool == false)
        #expect(InstantLinksModel.searchPage("pizza naples").hasPrefix("https://www.google.com/search?q=pizza"))
        #expect(take(argo_core_instant_links_script(3)).contains("#main"))
    }

    @Test func theWebsiteChecksSearchOpensTwoResults() throws {
        // The check's phrase, planned without the model, and its stand-in results page on this PC.
        let plan = try object(InstantLinksModel.plan(output: "", phrase: "top 2 marsh birds"))
        #expect(plan["format"] as? String == "tab")
        let searches = try #require(plan["searches"] as? [[String: Any]])
        #expect(searches.count == 1 && (searches[0]["count"] as? NSNumber)?.intValue == 2)
        let json = #"{"links":["http://127.0.0.1:5000/result-1","http://127.0.0.1:5000/result-2","http://127.0.0.1:5000/result-3"],"blocked":false}"#
        let read = try object(InstantLinksModel.results(json: json, limit: 2))
        #expect(read["links"] as? [String] == ["http://127.0.0.1:5000/result-1", "http://127.0.0.1:5000/result-2"])
    }

    @Test func throughTheCFunctions() throws {
        let plan = try object(take(argo_core_instant_links_plan("", "barbie trailer")))
        #expect(plan["title"] as? String == "Barbie Trailer")
        #expect(try object(take(argo_core_instant_links_request(nil, "x")))["state"] as? String == "off")
    }
}
