import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// Ask About This Page and Summarize This Page: the page's own passages (the Mac's ArgoPagePassagesTests), off until
/// Settings turns it on, only on web pages outside incognito.
struct AskPageTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    private func page(_ lines: [String], title: String = "Silver Marsh") -> AskOnPagePrompt.Page {
        .init(url: "https://example.org/marsh", title: title, text: lines.joined(separator: "\n"))
    }

    @Test func summariesQuoteDistinctPassagesInReadingOrder() {
        let lead = "Silver Marsh is recovering after a decade of drainage."
        let restoration = "The team restored the flow of water and planted native rushes."
        let birds = "Bird counts doubled across Silver Marsh during the first spring."
        let article = page(["Silver Marsh", lead, restoration, restoration, birds])
        let result = WindowsPassages.select(in: article, question: nil)
        #expect(result == [lead, restoration, birds])
        #expect(result.allSatisfy { article.text.contains($0) })
    }

    @Test func questionsFindVerbatimEvidenceAndCanReturnNoMatch() {
        let match = "Bird counts doubled across Silver Marsh during the first spring."
        let article = page(["The team restored the flow of water.", match, "Spring work also included planting rushes."])
        #expect(WindowsPassages.select(in: article, question: "How did bird counts change?") == [match])
        #expect(WindowsPassages.select(in: article, question: "How expensive are concert tickets?").isEmpty)
        #expect(WindowsPassages.select(in: article, question: "What is it about?").isEmpty)
        #expect(WindowsPassages.select(in: article, question: "   ").isEmpty)
    }

    @Test func handlesAccentsAndLongSentencesWithoutRewritingTheSource() {
        let exact = "Énergie solaire et batteries alimentent le bâtiment."
        #expect(WindowsPassages.select(in: page([exact]), question: "energie solaire") == [exact])
        let long = String(repeating: "plain text on the wetlands ", count: 68) + "protected nesting grounds at sunrise."
        let result = WindowsPassages.select(in: page([long]), question: "protected nesting grounds")
        #expect(result.contains { $0.contains("protected nesting grounds") })
        #expect(result.allSatisfy { $0.count <= 480 && long.contains($0) })
    }

    @Test func sentencesEndAtTheirMarkBeforeASpace() {
        let line: Substring = "Dr. Kay arrived at 3.5 km. \"Was it far?\" she asked… Yes! It was"
        #expect(WindowsPassages.sentences(in: line).map(String.init)
            == ["Dr.", "Kay arrived at 3.5 km.", "\"Was it far?\"", "she asked…", "Yes!", "It was"])
        #expect(WindowsPassages.terms(in: "Don’t stop: café-au-lait, 42") == ["don’t", "stop", "cafe", "au", "lait", "42"])
    }

    private func evaluation(url: String, text: String, title: String = "Silver Marsh") -> String {
        let value: [String: Any] = ["url": url, "title": title, "text": text, "contentType": "text/html", "truncated": false]
        let data = try! JSONSerialization.data(withJSONObject: ["result": ["type": "object", "value": value]])
        return String(decoding: data, as: UTF8.self)
    }

    @Test func answersOnlyWhenTurnedOnOnAWebPage() throws {
        let url = "https://example.org/marsh"
        let text = "Silver Marsh is recovering after a decade of drainage.\nBird counts doubled across Silver Marsh during the first spring."
        let read = evaluation(url: url, text: text)
        // Off until Settings turns it on (Max).
        #expect(take(argo_core_ask(nil, read, url, "bird counts", 0)).contains(#""state":"off""#))
        let on = take(argo_core_settings_set(nil, "askOnPage", "1"))
        #expect(on.contains(#""askOnPage" : true"#))
        let asked = take(argo_core_ask(on, read, url, "How did bird counts change?", 0))
        let object = try #require(JSONSerialization.jsonObject(with: Data(asked.utf8)) as? [String: Any])
        #expect(object["state"] as? String == "ok")
        #expect(object["summary"] as? Bool == false)
        #expect(object["heading"] as? String == "Matching passages")
        #expect(object["passages"] as? [String] == ["Bird counts doubled across Silver Marsh during the first spring."])
        let summary = take(argo_core_ask(on, read, url, nil, 0))
        #expect(summary.contains(#""heading":"Key passages""#) && summary.contains(#""summary":true"#))
        // Never in incognito, never on Argo's own or a file page, never from another page's reading.
        #expect(take(argo_core_ask(on, read, url, nil, 1)).contains(#""state":"notAPage""#))
        #expect(take(argo_core_ask(on, read, "file:///C:/a.html", nil, 0)).contains(#""state":"notAPage""#))
        #expect(take(argo_core_ask(on, read, "https://example.org/other", nil, 0)).contains(#""state":"unreadable""#))
        #expect(take(argo_core_ask(on, nil, url, nil, 0)).contains(#""state":"unreadable""#))
        #expect(argo_core_ask_can_offer(url, 0) == 1)
        #expect(argo_core_ask_can_offer(url, 1) == 0)
        #expect(argo_core_ask_can_offer("data:text/html,x", 0) == 0)
        #expect(take(argo_core_ask_script()).contains("document.contentType"))
    }

    @Test func theBarHasBoth() {
        for (typed, id) in [("ask about this page", "argoAskPage"), ("summarize this page", "argoSummarizePage"),
                            ("summarize", "argoSummarizePage")] {
            let r = CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google)
            #expect(r.rows.first?.url == id, "\(typed)")
        }
    }
}
