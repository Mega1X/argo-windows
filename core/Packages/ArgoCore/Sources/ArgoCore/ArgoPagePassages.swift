#if canImport(Darwin) // apple-only file: see core/PORTING.md
import Foundation

/// Verbatim excerpts from the bounded, visible HTML snapshot used by Ask on Page.
/// No model, network request or retained document index is involved.
public enum ArgoPagePassages {
    private struct Passage {
        let text: String
        let terms: Set<String>
    }

    /// A nil question selects representative passages; a question selects only lexical matches.
    /// The result is in page order so that an excerpt is read in its original context.
    public static func select(in page: AskOnPagePrompt.Page, question: String?) -> [String] {
        let query = terms(in: AskOnPage.prefix(question ?? "", maximumBytes: 2048))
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
                // More matched terms lead; a rare term settles ties within the same match count.
                let rarity = shared.reduce(0.0) { $0 + 1.0 / Double(occurrences[$1] ?? 1) }
                return (index, Double(shared.count) + rarity / Double(query.count + 1))
            }
            let repeated = passage.terms.filter { occurrences[$0, default: 0] > 1 }.count
            let topical = min(2, title.intersection(passage.terms).count)
            let density = Double(repeated) / Double(max(1, passage.terms.count))
            return (index, Double(topical) + density + (index == 0 ? 1.0 : 0.0))
        }
        let best = ranked.sorted {
            $0.score == $1.score ? $0.index < $1.index : $0.score > $1.score
        }.prefix(3)
        return best.map(\.index).sorted().map { passages[$0].text }
    }

    private static func collect(_ page: AskOnPagePrompt.Page) -> [Passage] {
        var result: [Passage] = []
        var seen: Set<String> = [page.title.trimmingCharacters(in: .whitespacesAndNewlines).lowercased()]
        for line in page.text.split(whereSeparator: \.isNewline) {
            let paragraph = String(line)
            paragraph.enumerateSubstrings(in: paragraph.startIndex..<paragraph.endIndex, options: .bySentences) { _, range, _, _ in
                var rest = paragraph[range]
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

    private static func terms(in text: String) -> Set<String> {
        var result: Set<String> = []
        text.enumerateSubstrings(in: text.startIndex..<text.endIndex, options: .byWords) { word, _, _, _ in
            guard let word else { return }
            let folded = word.folding(options: [.caseInsensitive, .diacriticInsensitive], locale: Locale(identifier: "en_US_POSIX"))
            if !commonWords.contains(folded) { result.insert(folded) }
        }
        return result
    }

    private static let commonWords: Set<String> = [
        "a", "about", "an", "and", "are", "as", "at", "be", "by", "can", "could", "did", "do", "does",
        "for", "from", "how", "i", "in", "is", "it", "me", "of", "on", "or", "page", "say", "says",
        "should", "that", "the", "their", "these", "they", "this", "those", "to", "was", "we", "were",
        "what", "when", "where", "which", "who", "why", "will", "with", "would", "you"
    ]
}
#endif
