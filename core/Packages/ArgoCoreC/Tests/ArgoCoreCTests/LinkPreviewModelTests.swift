import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// 5-Second Previews with Windows' on-device model: the Mac's rules for when a card opens and what is fetched, its
/// prompt, and the card its answer makes.
struct LinkPreviewModelTests {
    func object(_ text: String) throws -> [String: Any] {
        try #require(JSONSerialization.jsonObject(with: Data(text.utf8)) as? [String: Any])
    }

    var on: AppSettings {
        var s = AppSettings()
        s.fiveSecondPreviews = true
        return s
    }

    let html = """
    <html><head><title>Silver Marsh</title><meta name="description" content="A marsh coming back to life."></head>
    <body><p>Silver Marsh is recovering after a decade of drainage.</p><p>The team restored the flow of water and planted
    native rushes.</p><p>Bird counts doubled across Silver Marsh during the first spring.</p></body></html>
    """

    @Test func aCardOpensWithShiftOrOnArcsSites() {
        #expect(!LinkPreviewModel.mayOpen(settings: AppSettings(), page: "https://news.ycombinator.com/", shiftHeld: true))
        #expect(LinkPreviewModel.mayOpen(settings: on, page: "https://example.com/", shiftHeld: true))
        #expect(!LinkPreviewModel.mayOpen(settings: on, page: "https://example.com/", shiftHeld: false))
        #expect(LinkPreviewModel.mayOpen(settings: on, page: "https://news.ycombinator.com/", shiftHeld: false))
        #expect(LinkPreviewModel.kind(link: "https://marsh.example/story", page: "https://news.ycombinator.com/",
                                      shiftHeld: false, arcLink: true) == "summary")
        #expect(LinkPreviewModel.kind(link: "https://marsh.example/story", page: "https://news.ycombinator.com/",
                                      shiftHeld: false, arcLink: false) == "")
        #expect(LinkPreviewModel.kind(link: "https://example.com/other", page: "https://example.com/",
                                      shiftHeld: true, arcLink: false) == "link")
        #expect(LinkPreviewModel.kind(link: "https://marsh.example/", page: "https://example.com/",
                                      shiftHeld: true, arcLink: false) == "summary")
        #expect(LinkPreviewModel.hoverScript(x: 0.5, y: 0.25, page: "https://news.ycombinator.com/").contains(".titleline"))
    }

    @Test func aPreviewNeverReachesThisPCOrTheLocalNetwork() {
        #expect(LinkPreviewModel.kind(link: "http://192.168.1.1/", page: "https://example.com/", shiftHeld: true, arcLink: false) == "")
        #expect(LinkPreviewModel.kind(link: "http://127.0.0.1:8080/x", page: "https://example.com/", shiftHeld: true, arcLink: false) == "")
        #expect(LinkPreviewModel.target("http://10.0.0.2/", base: "https://example.com/", httpsOnly: false) == "")
        #expect(LinkPreviewModel.target("/next", base: "https://marsh.example/a", httpsOnly: false) == "https://marsh.example/next")
        #expect(LinkPreviewModel.target("http://marsh.example/", base: "", httpsOnly: true) == "https://marsh.example/")
    }

    @Test func theRequestIsTheMacsPromptForThePage() throws {
        #expect(try object(LinkPreviewModel.request(settings: AppSettings(), url: "https://marsh.example/", html: html,
                                                    page: "", language: "English", compact: false))["state"] as? String == "off")
        let request = try object(LinkPreviewModel.request(settings: on, url: "https://marsh.example/", html: html,
                                                          page: "https://www.google.com/search?q=silver+marsh",
                                                          language: "English", compact: false))
        #expect(request["state"] as? String == "ok")
        #expect(request["title"] as? String == "Silver Marsh")
        let prompt = try #require(request["prompt"] as? String)
        #expect(prompt.contains("Bird counts doubled") && prompt.contains("silver marsh"))
        #expect((request["schema"] as? String)?.contains("quickSummary") == true)
    }

    @Test func theAnswerMakesACardOrNone() throws {
        let card = try object(LinkPreviewModel.card(link: "https://www.marsh.example/", title: "Silver Marsh",
                                                    output: LinkPreviewModel.fakeOutput(html: html)))
        #expect(card["state"] as? String == "ok")
        #expect(card["host"] as? String == "marsh.example")
        #expect((card["details"] as? [Any])?.count ?? 0 >= 2)
        let blocked = #"{"blocked":true,"quickSummary":"x","details":[]}"#
        #expect(try object(LinkPreviewModel.card(link: "https://marsh.example/", title: "", output: blocked))["state"] as? String == "none")
        let page = LinkPreviewModel.page(state: "ok", link: "https://www.marsh.example/",
                                         card: LinkPreviewModel.card(link: "https://www.marsh.example/", title: "Silver <Marsh>",
                                                                     output: LinkPreviewModel.fakeOutput(html: html)))
        #expect(page.contains("Silver &lt;Marsh&gt;") && !page.contains("<Marsh>"))
        #expect(LinkPreviewModel.page(state: "none", link: "https://marsh.example/", card: "").contains("No preview available"))
    }

    @Test func settingsHasTheSwitch() {
        #expect(SettingsPage.rows(nil).contains { $0.key == "fiveSecondPreviews" && $0.label == "5-Second Previews" })
    }
}
