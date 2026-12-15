import ArgoCore
import Foundation

/// Verbatim passages from the page (the Mac's ArgoPagePassages, which Argo shows for Ask About This Page and Summarize
/// This Page when no on-device model can answer). The Mac's splits text with Foundation's sentence and word
/// enumeration, which only Apple's Foundation has, so the same choice is made here with Windows' own splitting:
/// a sentence ends after . ! ? or … before a space, a word is a run of letters and digits (an apostrophe inside one
/// stays). No model, network request or kept index is involved.
public enum WindowsPassages {
    private struct Passage {
        let text: String
        let terms: Set<String>
    }

    /// A nil question picks passages that stand for the page; a question picks only passages that share its words.
    /// At most three, in page order.
    public static func select(in page: AskOnPagePrompt.Page, question: String?) -> [String] {
        let query = terms(in: prefix(question ?? "", maximumBytes: 2048))
        if question != nil && query.isEmpty { return [] }
        let passages = collect(page)
        let title = terms(in: page.title)
        var occurrences: [String: Int] = [:]
        for passage in passages {
            for term in passage.terms { occurrences[term, default: 0] += 1 }
        }

        let ranked = passages.enumerated().compactMap { index, passage -> (index: Int, score: Double)? in
            if question != nil {
                let shared = query.intersection(passage.terms)
                guard shared.count >= (query.count >= 3 ? 2 : 1) else { return nil }
                let rarity = shared.reduce(0.0) { $0 + 1.0 / Double(occurrences[$1] ?? 1) }
                return (index, Double(shared.count) + rarity / Double(query.count + 1))
            }
            let repeated = passage.terms.filter { occurrences[$0, default: 0] > 1 }.count
            let topical = min(2, title.intersection(passage.terms).count)
            let density = Double(repeated) / Double(max(1, passage.terms.count))
            return (index, Double(topical) + density + (index == 0 ? 1.0 : 0.0))
        }
        let best = ranked.sorted { (a: (index: Int, score: Double), b: (index: Int, score: Double)) -> Bool in
            a.score == b.score ? a.index < b.index : a.score > b.score
        }.prefix(3)
        return best.map { $0.index }.sorted().map { passages[$0].text }
    }

    /// At most `maximumBytes` of UTF-8, never cutting a character (AskOnPage.prefix, internal to ArgoCore).
    static func prefix(_ text: String, maximumBytes: Int) -> String {
        var bytes = 0
        var end = text.startIndex
        for index in text.indices {
            let size = text[index].utf8.count
            guard bytes + size <= maximumBytes else { break }
            bytes += size
            end = text.index(after: index)
        }
        return String(text[..<end])
    }

    private static func collect(_ page: AskOnPagePrompt.Page) -> [Passage] {
        var result: [Passage] = []
        var seen: Set<String> = [page.title.trimmingCharacters(in: .whitespacesAndNewlines).lowercased()]
        for line in page.text.split(whereSeparator: \.isNewline) {
            for sentence in sentences(in: Substring(line)) {
                var rest = sentence
                while !rest.isEmpty {
                    let limit = rest.index(rest.startIndex, offsetBy: 480, limitedBy: rest.endIndex) ?? rest.endIndex
                    let end = limit == rest.endIndex ? limit : rest[..<limit].lastIndex(where: \.isWhitespace) ?? limit
                    let excerpt = rest[..<end].trimmingCharacters(in: .whitespacesAndNewlines)
                    rest = rest[end...].drop(while: \.isWhitespace)
                    guard !excerpt.isEmpty, seen.insert(excerpt.lowercased()).inserted else { continue }
                    let words = terms(in: excerpt)
                    if !words.isEmpty { result.append(Passage(text: excerpt, terms: words)) }
                }
            }
        }
        return result
    }

    /// A line's sentences: each ends after its . ! ? or … (and any closing quote or bracket) where a space follows.
    static func sentences(in line: Substring) -> [Substring] {
        var result: [Substring] = []
        var start = line.startIndex
        var i = line.startIndex
        while i < line.endIndex {
            let c = line[i]
            i = line.index(after: i)
            guard ".!?…".contains(c) else { continue }
            var end = i
            while end < line.endIndex, "\"'”’)]".contains(line[end]) { end = line.index(after: end) }
            guard end < line.endIndex, line[end].isWhitespace else { continue }
            result.append(line[start..<end])
            start = line[end...].firstIndex(where: { !$0.isWhitespace }) ?? line.endIndex
            i = start
        }
        if start < line.endIndex { result.append(line[start...]) }
        return result
    }

    static func terms(in text: String) -> Set<String> {
        var result: Set<String> = []
        var word = ""
        let characters = Array(text)
        func finish() {
            if !word.isEmpty {
                let folded = word.folding(options: [.caseInsensitive, .diacriticInsensitive],
                                          locale: Locale(identifier: "en_US_POSIX"))
                if !commonWords.contains(folded) { result.insert(folded) }
            }
            word = ""
        }
        for (i, c) in characters.enumerated() {
            if c.isLetter || c.isNumber {
                word.append(c)
            } else if (c == "'" || c == "’"), !word.isEmpty, i + 1 < characters.count, characters[i + 1].isLetter {
                word.append(c)
            } else {
                finish()
            }
        }
        finish()
        return result
    }

    private static let commonWords: Set<String> = [
        "a", "about", "an", "and", "are", "as", "at", "be", "by", "can", "could", "did", "do", "does",
        "for", "from", "how", "i", "in", "is", "it", "me", "of", "on", "or", "page", "say", "says",
        "should", "that", "the", "their", "these", "they", "this", "those", "to", "was", "we", "were",
        "what", "when", "where", "which", "who", "why", "will", "with", "would", "you"
    ]
}

/// Ask About This Page and Summarize This Page (the Mac's page assistant, ArgoPageAssistant + AskOnPageService), as
/// Argo answers them without an on-device model: the page's own passages. Off until Settings ▸ Max turns it on
/// (askOnPage), only on http(s) pages outside incognito windows (AskOnPagePolicy), and only from what the page shows
/// (AskOnPageContent's script, read through the engine's own Runtime.evaluate).
public enum AskPage {
    public enum Answer: Equatable {
        case off
        case notAPage
        case unreadable
        case passages(summary: Bool, title: String, list: [String])
    }

    /// Whether the page assistant can be offered on `url` (the Mac's canOfferPageAssistant).
    public static func canOffer(url: String, incognito: Bool) -> Bool {
        AskOnPagePolicy.canAsk(page: URL(string: url), incognito: incognito, documentKind: .html)
    }

    /// The answer for `evaluation` (Runtime.evaluate's JSON for AskOnPageContent.script) on `url`; a nil or blank
    /// question is a summary.
    public static func answer(settings: AppSettings, evaluation: String?, url: String, question: String?,
                              incognito: Bool) -> Answer {
        guard settings.askOnPage else { return .off }
        guard canOffer(url: url, incognito: incognito) else { return .notAPage }
        guard let page = AskOnPageContent.page(evaluation: evaluation, expectedURL: url) else { return .unreadable }
        let asked = question.map { $0.trimmingCharacters(in: .whitespacesAndNewlines) }.flatMap { $0.isEmpty ? nil : $0 }
        return .passages(summary: asked == nil, title: page.title,
                         list: WindowsPassages.select(in: page, question: asked))
    }

    /// The answer as the Ask page reads it: {"state", "summary", "title", "heading", "passages", "empty", "text"}.
    public static func json(_ answer: Answer) -> String {
        var object: [String: Any] = [:]
        switch answer {
        case .off:
            object = ["state": "off", "text": "Turn on Ask About This Page in Settings to use it here."]
        case .notAPage:
            object = ["state": "notAPage", "text": "Open a regular web page to use the page assistant."]
        case .unreadable:
            object = ["state": "unreadable", "text": AskOnPagePrompt.unreadable]
        case .passages(let summary, let title, let list):
            object = ["state": "ok", "summary": summary, "title": title, "passages": list,
                      "heading": summary ? "Key passages" : "Matching passages",
                      "empty": summary ? "No readable passages found."
                          : "No matching passages found. Try a word or name from the page."]
        }
        let data = (try? JSONSerialization.data(withJSONObject: object, options: [.sortedKeys])) ?? Data("{}".utf8)
        return String(decoding: data, as: UTF8.self)
    }
}

/// Ask About This Page (ABI 69): the script that reads the page (AskOnPageContent.script).
@_cdecl("argo_core_ask_script")
public func argo_core_ask_script() -> UnsafeMutablePointer<CChar> {
    returned(AskOnPageContent.script)
}

/// Ask About This Page (ABI 69): whether the page assistant can be offered on `url`, 1 or 0.
@_cdecl("argo_core_ask_can_offer")
public func argo_core_ask_can_offer(_ url: UnsafePointer<CChar>?, _ incognito: Int32) -> Int32 {
    AskPage.canOffer(url: string(url), incognito: incognito != 0) ? 1 : 0
}

/// Ask About This Page (ABI 69): the answer as JSON (AskPage.json) for settings.json's text (NULL: the defaults),
/// Runtime.evaluate's answer to argo_core_ask_script on `url`, and `question` (NULL or blank: Summarize This Page).
@_cdecl("argo_core_ask")
public func argo_core_ask(_ settings: UnsafePointer<CChar>?, _ evaluation: UnsafePointer<CChar>?,
                          _ url: UnsafePointer<CChar>?, _ question: UnsafePointer<CChar>?, _ incognito: Int32)
    -> UnsafeMutablePointer<CChar> {
    let answer = AskPage.answer(settings: settingsLoaded(settings.map { String(cString: $0) }).settings,
                                evaluation: evaluation.map { String(cString: $0) }, url: string(url),
                                question: question.map { String(cString: $0) }, incognito: incognito != 0)
    return returned(AskPage.json(answer))
}
