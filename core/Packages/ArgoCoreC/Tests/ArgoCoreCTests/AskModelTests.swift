import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// Ask About This Page with Windows' on-device model: the Mac's prompt and checks around argo-model.exe.
struct AskModelTests {
    let url = "https://example.org/marsh"
    let text = "Silver Marsh is recovering after a decade of drainage.\nBird counts doubled across Silver Marsh during the first spring."

    func evaluation() -> String {
        let value: [String: Any] = ["url": url, "title": "Silver Marsh", "text": text, "contentType": "text/html", "truncated": false]
        let data = try! JSONSerialization.data(withJSONObject: ["result": ["type": "object", "value": value]])
        return String(decoding: data, as: UTF8.self)
    }

    var on: AppSettings {
        var s = AppSettings()
        s.askOnPage = true
        return s
    }

    func object(_ text: String) throws -> [String: Any] {
        try #require(JSONSerialization.jsonObject(with: Data(text.utf8)) as? [String: Any])
    }

    @Test func aQuestionGetsTheMacsPromptAndASchema() async throws {
        let r = try await object(AskModel.request(settings: on, evaluation: evaluation(), url: url, question: "How did bird counts change?",
                                            incognito: false, form: nil, inputLimit: 3072))
        #expect(r["state"] as? String == "ok")
        #expect(r["form"] as? String == "quoted")
        #expect((r["instructions"] as? String)?.contains("research assistant") == true)
        #expect((r["prompt"] as? String)?.contains("CURRENT QUESTION:") == true)
        #expect((r["prompt"] as? String)?.contains("Bird counts doubled") == true)
        #expect((r["schema"] as? String)?.contains("\"excerpts\"") == true)
        #expect(r["source"] as? String == text)
    }

    @Test func offOtherPagesAndIncognitoNeverAsk() async throws {
        #expect(try await object(AskModel.request(settings: AppSettings(), evaluation: evaluation(), url: url, question: "x",
                                            incognito: false, form: nil, inputLimit: 3072))["state"] as? String == "off")
        #expect(try await object(AskModel.request(settings: on, evaluation: evaluation(), url: url, question: "x",
                                            incognito: true, form: nil, inputLimit: 3072))["state"] as? String == "notAPage")
        #expect(try await object(AskModel.request(settings: on, evaluation: evaluation(), url: "https://example.org/other",
                                            question: "x", incognito: false, form: nil, inputLimit: 3072))["state"] as? String == "unreadable")
    }

    @Test func aSummaryAsksTheMacsQuestionAndASmallBudgetCutsThePage() async throws {
        let r = try await object(AskModel.request(settings: on, evaluation: evaluation(), url: url, question: nil, incognito: false,
                                            form: nil, inputLimit: 3072))
        #expect(r["question"] as? String == AskModel.summaryQuestion)
        #expect(r["summary"] as? Bool == true)
        let plain = try await object(AskModel.request(settings: on, evaluation: evaluation(), url: url, question: "Bird counts?",
                                                incognito: false, form: "plain", inputLimit: 3072))
        #expect(plain["form"] as? String == "plain" && plain["schema"] == nil)
    }

    @Test func onlyThePagesOwnQuotesAreShown() async throws {
        let request = await AskModel.request(settings: on, evaluation: evaluation(), url: url, question: "How did bird counts change?",
                                       incognito: false, form: nil, inputLimit: 3072)
        let output = #"{"excerpts":["Bird counts doubled across Silver Marsh during the first spring.","The moon is made of cheese."],"answer":"They doubled in the first spring.","keyAnswer":"doubled"}"#
        let a = try object(AskModel.answer(request: request, output: output))
        #expect(a["state"] as? String == "ok" && a["model"] as? Bool == true)
        #expect(a["answer"] as? String == "They doubled in the first spring.")
        #expect(a["keyAnswer"] as? String == "doubled")
        let quotes = try #require(a["quotes"] as? [[String: Any]])
        #expect(quotes.count == 1 && quotes[0]["text"] as? String == "Bird counts doubled across Silver Marsh during the first spring.")
    }

    @Test func anEchoOrBrokenAnswerIsNotShown() async throws {
        let request = await AskModel.request(settings: on, evaluation: evaluation(), url: url, question: "How did bird counts change?",
                                       incognito: false, form: nil, inputLimit: 3072)
        #expect(try object(AskModel.answer(request: request, output: #"{"excerpts":[],"answer":"<url>https://example.org</url>","keyAnswer":""}"#))["state"] as? String == "invalid")
        #expect(try object(AskModel.answer(request: request, output: "not json"))["state"] as? String == "invalid")
        #expect(try object(AskModel.answer(request: "{}", output: "{}"))["state"] as? String == "invalid")
    }

    @Test func aSummaryIsTheModelsPointsAndPlainIsItsText() async throws {
        let summary = await AskModel.request(settings: on, evaluation: evaluation(), url: url, question: "Give me a summary",
                                       incognito: false, form: nil, inputLimit: 3072)
        #expect(try object(summary)["form"] as? String == "summary")
        let a = try object(AskModel.answer(request: summary, output: #"{"points":["Marsh recovering","Birds doubled","Birds doubled"]}"#))
        #expect(a["answer"] as? String == "• Marsh recovering\n• Birds doubled")
        let plain = await AskModel.request(settings: on, evaluation: evaluation(), url: url, question: "Bird counts?",
                                     incognito: false, form: "plain", inputLimit: 3072)
        #expect(try object(AskModel.answer(request: plain, output: " They doubled. "))["answer"] as? String == "They doubled.")
    }
}
