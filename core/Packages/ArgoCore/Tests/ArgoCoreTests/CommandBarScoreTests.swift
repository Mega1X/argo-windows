import ArgoCore
@testable import ArgoCore
import Testing

struct CommandBarScoreTests {
    func key(_ title: String, _ url: String, _ host: String) -> CommandBarScore.Key {
        CommandBarScore.Key(title: title.lowercased(), url: url.lowercased(), host: host.lowercased())
    }

    /// GitHub #617: scoring 5,000 tabs on Swift strings took about 16 ms a keystroke. The byte path gives
    /// the String path's score for every query and text, checked here on 20,000 random pairs.
    @Test(.bug(id: 617))
    func bytesScoreAsStringsDo() {
        var rng = SplitMix(seed: 617)
        let alphabet = Array("abcdefghij klmnop-./:_0123456789".utf8)
        func word(_ n: Int) -> String { String(decoding: (0..<n).map { _ in alphabet[Int(rng.next() % UInt64(alphabet.count))] }, as: UTF8.self) }
        for _ in 0..<20_000 {
            let title = word(Int(rng.next() % 40)), url = word(Int(rng.next() % 50)), host = word(Int(rng.next() % 12))
            let k = key(title, url, host)
            // Queries from the text itself (prefixes, slices) and random ones.
            let source = [title, url, host][Int(rng.next() % 3)]
            let start = source.isEmpty ? 0 : Int(rng.next() % UInt64(source.count))
            let slice = String(source.dropFirst(start).prefix(1 + Int(rng.next() % 6)))
            for q in [slice, word(1 + Int(rng.next() % 5)), String(title.prefix(3))] where !q.isEmpty {
                let q = q.trimmingCharacters(in: .whitespaces)
                guard !q.isEmpty else { continue }
                #expect(CommandBarScore.score(q, k) == CommandBarScore.stringScore(q, k), "\(q) in \(title) | \(url) | \(host)")
            }
        }
    }

    @Test func optimizedScoresMatchTheUnicodeReference() {
        let fixtures = [
            key("review résumé and cafe\u{301}", "example.test/one", "www.example.test"),
            key("release ; review", "www.team.example/release", "www.team.example"),
            key("alpha go; cross", "www.x.example/go", "www.x.example"),
            key("a!b / title", "test.example/x?=y", "test.example"),
            key("️emoji 🏳️‍🌈", "münchen.example/概要", "münchen.example"),
            key("", "", ""), key("one two", "docs.test/three", "docs.test"),
            key("a\tb line\r\n", "x.test/q", "x.test")
        ]
        let terms = [
            "r", "ré", "résumé", "re\u{301}sume\u{301}", "ö", "概要", "👩🏽‍💻",
            ";", "`", "K", "ﬁ", "ａ", "a\u{fe0f}", "a\u{200d}b", "\u{034f}",
            "release ;", "release résumé", "résumé release", "release release résumé",
            "release ; résumé", "a!", "a!z", "example", "www.", "go", "goc",
            "one  two", "one\t two", "\r\n", "completelyabsent"
        ]
        for term in terms {
            let prepared = CommandBarScore.Query(term)
            for fixture in fixtures {
                #expect(CommandBarScore.score(prepared, fixture) == CommandBarScore.stringScore(term, fixture),
                        "different score for \(term.debugDescription) in \(fixture.title.debugDescription)")
            }
        }
    }

    @Test func mixedTermsKeepPartialCreditOnPrintableRows() {
        let row = key("release ; notes", "team.example/guide", "team.example")
        #expect(CommandBarScore.score("release résumé", row) == 15)
        #expect(CommandBarScore.score("release guide résumé", row) == 20)
        #expect(CommandBarScore.score("release ; résumé", row) == 20)
        #expect(CommandBarScore.score("résumé", row) == 0)
        #expect(CommandBarScore.score(";", row) == CommandBarScore.stringScore(";", row))
    }

    @Test func knownScores() {
        let k = key("React Hooks Guide - GitHub", "github.com/facebook/react", "www.github.com")
        #expect(CommandBarScore.score("react", k) == 100)
        #expect(CommandBarScore.score("hooks", k) == 85)
        #expect(CommandBarScore.score("ooks", k) == 65)
        #expect(CommandBarScore.score("rhg", k) > 25)
        #expect(CommandBarScore.score("git", k) == 95)
        #expect(CommandBarScore.score("react guide", k) == 75)
        #expect(CommandBarScore.score("react -", k) == CommandBarScore.stringScore("react -", k))
        // A word's prefix never reaches past the word.
        #expect(CommandBarScore.score("hooks-", key("react hooks- x", "", "")) == CommandBarScore.stringScore("hooks-", key("react hooks- x", "", "")))
        // Other text goes through String.
        let accented = key("Café Crème", "cafe.example", "cafe.example")
        #expect(CommandBarScore.score("café", accented) == 100 && CommandBarScore.score("crè", accented) == 85)
        #expect(CommandBarScore.score("line", key("first\r\nline", "", "")) == CommandBarScore.stringScore("line", key("first\r\nline", "", "")))
    }
}

/// A small seeded generator, so the random pairs are the same every run.
struct SplitMix: RandomNumberGenerator {
    var state: UInt64
    init(seed: UInt64) { state = seed }
    mutating func next() -> UInt64 {
        state &+= 0x9E3779B97F4A7C15
        var z = state
        z = (z ^ (z >> 30)) &* 0xBF58476D1CE4E5B9
        z = (z ^ (z >> 27)) &* 0x94D049BB133111EB
        return z ^ (z >> 31)
    }
}
