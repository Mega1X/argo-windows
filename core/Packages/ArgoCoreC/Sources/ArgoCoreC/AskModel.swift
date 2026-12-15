import ArgoCore
import Foundation

/// Ask About This Page with Windows' on-device model (the Mac's AskOnPageService with its local model): the request
/// argo-model.exe gives the model, and what Argo shows of its answer. Built with the Mac's own prompt
/// (AskOnPagePrompt.fit) and checks (AskOnPage.completeAnswer: a quote counts only when the page has it). The
/// model is Windows' own on the PC; nothing here or there reaches the network.
public enum AskModel {
    /// The Mac's question for Summarize This Page.
    public static let summaryQuestion = "Summarize this page concisely and cite the most important points."

    /// JSON Schema for each form's answer (the Mac's guided fields), for GenerateStructuredJsonResponseAsync; nil
    /// for plain text.
    public static func schema(_ form: AskOnPage.Form) -> String? {
        switch form {
        case .quoted:
            return #"{"type":"object","properties":{"excerpts":{"type":"array","items":{"type":"string"},"maxItems":4},"answer":{"type":"string"},"keyAnswer":{"type":"string"}},"required":["excerpts","answer","keyAnswer"],"additionalProperties":false}"#
        case .summary:
            return #"{"type":"object","properties":{"points":{"type":"array","items":{"type":"string"},"maxItems":\#(AskOnPagePrompt.summaryPoints)}},"required":["points"],"additionalProperties":false}"#
        case .plain:
            return nil
        }
    }

    static func formName(_ form: AskOnPage.Form) -> String {
        switch form {
        case .quoted: return "quoted"
        case .summary: return "summary"
        case .plain: return "plain"
        }
    }

    static func form(named name: String) -> AskOnPage.Form? {
        switch name {
        case "quoted": return .quoted
        case "summary": return .summary
        case "plain": return .plain
        default: return nil
        }
    }

    /// The request for argo-model.exe as JSON: {"state", "form", "prompt", "instructions", "schema", "source",
    /// "fraction"}, or AskPage's off/notAPage/unreadable answer. `form` asks again in that form (after a refusal);
    /// `inputLimit` smaller after the prompt didn't fit.
    public static func request(settings: AppSettings, evaluation: String?, url: String, question: String?,
                               incognito: Bool, form: String?, inputLimit: Int, now: Date = Date()) async -> String {
        guard settings.askOnPage else { return AskPage.json(.off) }
        guard AskPage.canOffer(url: url, incognito: incognito) else { return AskPage.json(.notAPage) }
        guard let page = AskOnPageContent.page(evaluation: evaluation, expectedURL: url) else {
            return AskPage.json(.unreadable)
        }
        let asked = question.map { $0.trimmingCharacters(in: .whitespacesAndNewlines) }.flatMap { $0.isEmpty ? nil : $0 }
        let formatter = DateFormatter()
        formatter.locale = Locale(identifier: "en_US_POSIX")
        formatter.dateFormat = "MMMM d, yyyy"
        let limit = max(256, min(inputLimit, AskOnPagePrompt.maximumInputTokens))
        // The fit counts UTF-8 bytes, never fewer than the model's tokens.
        guard let fit = try? await AskOnPagePrompt.fit(page: page, question: asked ?? summaryQuestion, language: "English",
                                                       currentDate: formatter.string(from: now), inputLimit: limit,
                                                       form: form.flatMap(Self.form(named:))) else {
            return json(["state": "tooLong", "text": "This question is too long. Try a shorter question."])
        }
        var object: [String: Any] = [
            "state": "ok", "form": formName(fit.form), "summary": asked == nil, "instructions": fit.instructions,
            "prompt": fit.prompt, "source": fit.source, "question": fit.question,
            "fraction": AskOnPagePrompt.fractionLine(fit.fractionRead) ?? "",
        ]
        if let schema = schema(fit.form) { object["schema"] = schema }
        return json(object)
    }

    /// What the Ask page shows for the model's output (argo-model.exe's "text") to `request`: {"state": "ok",
    /// "model": true, "answer", "keyAnswer", "quotes": [{"text", "find", "verified"}], "heading", "fraction"}, or
    /// {"state": "invalid"} when it isn't an answer (the request echoed back, broken fields).
    public static func answer(request: String, output: String) -> String {
        guard let r = object(request), let formName = r["form"] as? String, let form = form(named: formName),
              let source = r["source"] as? String else { return json(["state": "invalid"]) }
        var draft: AskOnPage.Draft
        switch form {
        case .plain:
            draft = AskOnPage.plainDraft(output)
        case .summary:
            guard let fields = object(output), let points = fields["points"] as? [String] else {
                return json(["state": "invalid"])
            }
            draft = AskOnPage.Draft(excerpts: [], answer: AskOnPage.listed(points: Array(points.prefix(AskOnPagePrompt.summaryPoints))),
                                    keyAnswer: nil)
        case .quoted:
            guard let fields = object(output), let answer = fields["answer"] as? String else {
                return json(["state": "invalid"])
            }
            let key = (fields["keyAnswer"] as? String).flatMap { $0.isEmpty ? nil : $0 }
            draft = AskOnPage.Draft(excerpts: Array(((fields["excerpts"] as? [String]) ?? []).prefix(4)), answer: answer,
                                    keyAnswer: key)
        }
        if AskOnPagePrompt.echoesPrompt(draft.answer ?? "") { return json(["state": "invalid", "reason": "echo"]) }
        guard let complete = AskOnPage.completeAnswer(draft, source: source) else { return json(["state": "invalid"]) }
        // A quote the page doesn't have isn't shown as the page's.
        let quotes: [[String: Any]] = complete.quotes.filter { $0.state == .verified }.map {
            ["text": $0.text, "find": $0.findText, "verified": true]
        }
        var object: [String: Any] = [
            "state": "ok", "model": true, "answer": complete.text, "quotes": quotes,
            "heading": (r["summary"] as? Bool) == true ? "Summary" : "Answer",
            "fraction": (r["fraction"] as? String) ?? "",
        ]
        if let key = complete.keyAnswer, complete.emphasisRange != nil { object["keyAnswer"] = key }
        return json(object)
    }

    static func object(_ text: String) -> [String: Any]? {
        (try? JSONSerialization.jsonObject(with: Data(text.utf8))) as? [String: Any]
    }

    static func json(_ object: [String: Any]) -> String {
        let data = (try? JSONSerialization.data(withJSONObject: object, options: [.sortedKeys])) ?? Data("{}".utf8)
        return String(decoding: data, as: UTF8.self)
    }
}

/// Ask with the model (ABI 70): argo-model.exe's request as JSON (AskModel.request) for settings.json's text,
/// Runtime.evaluate's answer to argo_core_ask_script on `url`, the question (NULL or blank: Summarize This Page),
/// the form to ask in (NULL: the question's own) and the input budget in tokens.
@_cdecl("argo_core_ask_model_request")
public func argo_core_ask_model_request(_ settings: UnsafePointer<CChar>?, _ evaluation: UnsafePointer<CChar>?,
                                        _ url: UnsafePointer<CChar>?, _ question: UnsafePointer<CChar>?,
                                        _ incognito: Int32, _ form: UnsafePointer<CChar>?, _ inputLimit: Int32)
    -> UnsafeMutablePointer<CChar> {
    // The shell calls this from its own thread, never Swift's, so waiting here can't starve the task it waits for.
    final class Box: @unchecked Sendable { var value = "" }
    let box = Box(), done = DispatchSemaphore(value: 0)
    let loaded = settingsLoaded(settings.map { String(cString: $0) }).settings
    let page = evaluation.map { String(cString: $0) }, address = string(url)
    let asked = question.map { String(cString: $0) }, again = form.map { String(cString: $0) }
    Task.detached {
        box.value = await AskModel.request(settings: loaded, evaluation: page, url: address, question: asked,
                                           incognito: incognito != 0, form: again, inputLimit: Int(inputLimit))
        done.signal()
    }
    done.wait()
    return returned(box.value)
}

/// Ask with the model (ABI 70): what the Ask page shows for the model's `output` to `request` (AskModel.answer).
@_cdecl("argo_core_ask_model_answer")
public func argo_core_ask_model_answer(_ request: UnsafePointer<CChar>?, _ output: UnsafePointer<CChar>?)
    -> UnsafeMutablePointer<CChar> {
    returned(AskModel.answer(request: string(request), output: string(output)))
}
