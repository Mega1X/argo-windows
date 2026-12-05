#if canImport(Darwin) // apple-only file: see core/PORTING.md
import ArgoCore
import Foundation
import Testing

struct ArgoPagePassagesTests {
    private func page(_ lines: [String], title: String = "Silver Marsh") -> AskOnPagePrompt.Page {
        .init(url: "https://example.org/marsh", title: title, text: lines.joined(separator: "\n"))
    }

    @Test func summariesQuoteDistinctPassagesInReadingOrder() {
        let lead = "Silver Marsh is recovering after a decade of drainage."
        let restoration = "The team restored the flow of water and planted native rushes."
        let birds = "Bird counts doubled across Silver Marsh during the first spring."
        let article = page(["Silver Marsh", lead, restoration, restoration, birds])
        let result = ArgoPagePassages.select(in: article, question: nil)
        #expect(result == [lead, restoration, birds])
        #expect(result.allSatisfy { article.text.contains($0) })
    }

    @Test func questionsFindVerbatimEvidenceAndCanReturnNoMatch() {
        let match = "Bird counts doubled across Silver Marsh during the first spring."
        let article = page(["The team restored the flow of water.", match, "Spring work also included planting rushes."])
        #expect(ArgoPagePassages.select(in: article, question: "How did bird counts change?") == [match])
        #expect(ArgoPagePassages.select(in: article, question: "How expensive are concert tickets?").isEmpty)
        #expect(ArgoPagePassages.select(in: article, question: "What is it about?").isEmpty)
        #expect(ArgoPagePassages.select(in: article, question: "   ").isEmpty)
    }

    @Test func handlesAccentsAndLongSentencesWithoutRewritingTheSource() {
        let exact = "Énergie solaire et batteries alimentent le bâtiment."
        #expect(ArgoPagePassages.select(in: page([exact]), question: "energie solaire") == [exact])
        let long = String(repeating: "plain text on the wetlands ", count: 68) + "protected nesting grounds at sunrise."
        let result = ArgoPagePassages.select(in: page([long]), question: "protected nesting grounds")
        #expect(result.contains { $0.contains("protected nesting grounds") })
        #expect(result.allSatisfy { $0.count <= 480 && long.contains($0) })
    }
}
#endif
