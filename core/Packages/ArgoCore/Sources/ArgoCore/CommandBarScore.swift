import Foundation

/// How well typed text matches a tab, an archived tab or a visited page in the command bar (GitHub #617).
/// The same rules SuggestionEngine had; at 5,000 tabs they ran on Swift strings, grapheme by grapheme,
/// and scoring alone took about 16 ms a keystroke. An ASCII query against ASCII text (nearly every title
/// and address) is now matched on its UTF-8 bytes, which gives the same answer; anything else still goes
/// through String.
public enum CommandBarScore {
    /// One row's text, prepared once per bar opening.
    public struct Key: Sendable {
        public let title: String
        public let words: [Substring]
        public let url: String
        public let host: String
        public let bareHost: String
        let titleBytes: [UInt8], urlBytes: [UInt8], hostBytes: [UInt8], bareHostBytes: [UInt8]
        /// Where each word starts in `titleBytes` (ASCII titles only).
        let wordStarts: [Int]
        let ascii: Bool
        let characterMask: UInt64

        /// `title` and `url` already lowercased; `host` from the address, lowercased.
        public init(title: String, url: String, host: String) {
            self.title = title
            words = title.split(whereSeparator: { !$0.isLetter && !$0.isNumber })
            self.url = url
            self.host = host
            bareHost = host.hasPrefix("www.") ? String(host.dropFirst(4)) : host
            titleBytes = Array(title.utf8); urlBytes = Array(url.utf8); hostBytes = Array(host.utf8); bareHostBytes = Array(bareHost.utf8)
            // Printable ASCII only: "\r\n" is one Character to String, two bytes here.
            ascii = [title, url, host].allSatisfy { $0.utf8.allSatisfy(Self.printable) }
            var mask: UInt64 = 0
            if ascii {
                for b in titleBytes { mask |= CommandBarScore.bit(for: b) }
                for b in urlBytes { mask |= CommandBarScore.bit(for: b) }
                for b in hostBytes { mask |= CommandBarScore.bit(for: b) }
            }
            characterMask = mask
            var starts: [Int] = []
            if ascii {
                var inWord = false
                for (i, b) in titleBytes.enumerated() {
                    let wordByte = (b >= 0x30 && b <= 0x39) || (b >= 0x61 && b <= 0x7A) || (b >= 0x41 && b <= 0x5A)
                    if wordByte && !inWord { starts.append(i) }
                    inWord = wordByte
                }
            }
            wordStarts = starts
        }

        static func printable(_ b: UInt8) -> Bool { b >= 0x20 && b < 0x80 }
    }

    // Printable bytes share 64 bits. A collision only causes the ordinary scorer to run.
    private static func bit(for byte: UInt8) -> UInt64 { UInt64(1) << (byte & 63) }

    static func isWordByte(_ b: UInt8) -> Bool { (b >= 0x30 && b <= 0x39) || (b >= 0x61 && b <= 0x7A) || (b >= 0x41 && b <= 0x5A) }

    /// The typed text is the same for every result in a keystroke. Prepare it once, including
    /// multiword tokenization and the Unicode path for mixed-language titles.
    public struct Query: Sendable {
        public let text: String
        fileprivate let bytes: [UInt8]
        fileprivate let ascii: Bool
        fileprivate let word: Bool
        fileprivate let tokens: [String]
        fileprivate let byteTokens: [[UInt8]]
        fileprivate let characterMask: UInt64
        /// A non-ASCII term with no canonically equivalent printable ASCII spelling cannot
        /// match a printable ASCII field. For multiple terms, the other terms can still score.
        fileprivate let requiresUnicode: Bool

        public init(_ lowercased: String) {
            text = lowercased
            bytes = Array(lowercased.utf8)
            ascii = bytes.allSatisfy(Key.printable)
            word = ascii && bytes.allSatisfy(CommandBarScore.isWordByte)
            tokens = bytes.contains(0x20) ? lowercased.split(separator: " ").map(String.init) : []
            characterMask = ascii ? bytes.reduce(0) { $0 | CommandBarScore.bit(for: $1) } : 0
            if ascii {
                requiresUnicode = false
                byteTokens = tokens.count > 1 ? tokens.map { Array($0.utf8) } : []
            } else {
                let normalized = lowercased.precomposedStringWithCanonicalMapping
                requiresUnicode = !normalized.utf8.allSatisfy(Key.printable)
                byteTokens = tokens.count > 1 ? tokens.compactMap { token in
                    let bytes = Array(token.precomposedStringWithCanonicalMapping.utf8)
                    return bytes.allSatisfy(Key.printable) ? bytes : nil
                } : []
            }
        }
    }

    public static func score(_ q: String, _ key: Key) -> Double {
        score(Query(q), key)
    }

    public static func score(_ query: Query, _ key: Key) -> Double {
        guard key.ascii else { return stringScore(query.text, key, tokens: query.tokens) }
        if query.ascii {
            if query.byteTokens.isEmpty && (query.characterMask & key.characterMask) != query.characterMask { return 0 }
            return asciiScore(query, key)
        }
        if query.requiresUnicode {
            guard query.tokens.count > 1 else { return 0 }
            // The full title prefix cannot match. Only canonically ASCII tokens can contribute partial credit.
            var hits = 0
            for term in query.byteTokens where contains(key.titleBytes, term) || contains(key.urlBytes, term) { hits += 1 }
            return 30 * Double(hits) / Double(query.tokens.count)
        }
        // Rare non-ASCII spellings of ASCII characters (for example the Greek question mark).
        return stringScore(query.text, key, tokens: query.tokens)
    }

    // MARK: Bytes

    private static func asciiScore(_ query: Query, _ key: Key) -> Double {
        let q = query.bytes
        let t = key.titleBytes, u = key.urlBytes
        if !query.byteTokens.isEmpty {
            if hasPrefix(t, q) { return 95 }
            var hits = 0
            for token in query.byteTokens where contains(t, token) || contains(u, token) { hits += 1 }
            return hits == query.byteTokens.count ? 75 : 30 * Double(hits) / Double(query.byteTokens.count)
        }
        // Highest possible score first. A URL match outranks a fuzzy title, so it can skip that scan.
        if hasPrefix(t, q) { return 100 }
        if hasPrefix(key.bareHostBytes, q) || hasPrefix(key.hostBytes, q) { return 95 }
        if query.word, key.wordStarts.contains(where: { hasPrefix(t, q, at: $0) }) { return 85 }
        if contains(key.bareHostBytes, q) { return 70 }
        if contains(t, q) { return 65 }
        if contains(u, q) { return 55 }
        if let f = fuzzy(q, in: t) { return 25 + 25 * f }
        return 0
    }

    static func hasPrefix(_ s: [UInt8], _ p: [UInt8], at start: Int = 0) -> Bool {
        guard s.count - start >= p.count else { return false }
        for i in 0..<p.count where s[start + i] != p[i] { return false }
        return true
    }

    static func contains(_ s: [UInt8], _ p: [UInt8]) -> Bool {
        if p.isEmpty { return true }
        guard s.count >= p.count else { return false }
        #if canImport(Darwin)
        return s.withUnsafeBytes { sb in p.withUnsafeBytes { pb in memmem(sb.baseAddress, sb.count, pb.baseAddress, pb.count) != nil } }
        #else
        // No memmem in Windows' C runtime: the same answer, byte by byte.
        let first = p[0], last = s.count - p.count
        var i = 0
        while i <= last {
            if s[i] == first {
                var j = 1
                while j < p.count, s[i + j] == p[j] { j += 1 }
                if j == p.count { return true }
            }
            i += 1
        }
        return false
        #endif
    }

    static func fuzzy(_ q: [UInt8], in text: [UInt8]) -> Double? {
        guard q.count >= 3 else { return nil }
        var i = 0, gaps = 0, inGap = false
        for c in q {
            var found = false
            while i < text.count {
                let x = text[i]; i += 1
                if x == c { found = true; break }
                inGap = true
            }
            if !found { return nil }
            if inGap { gaps += 1; inGap = false }
        }
        return max(0, 1 - Double(gaps) / Double(q.count))
    }

    // MARK: Strings (any other text, and the reference for the byte path)

    static func stringScore(_ q: String, _ key: Key) -> Double {
        stringScore(q, key, tokens: q.split(separator: " ").map(String.init))
    }

    private static func stringScore(_ q: String, _ key: Key, tokens: [String]) -> Double {
        let t = key.title, u = key.url, host = key.host, bareHost = key.bareHost
        var score = 0.0
        if tokens.count > 1 {
            let hay = t + " " + u
            let hits = tokens.filter { hay.contains($0) }.count
            if hits == tokens.count { score = 75 } else if hits > 0 { score = 30 * Double(hits) / Double(tokens.count) }
            if t.hasPrefix(q) { score = 95 }
            return score
        }
        if t.hasPrefix(q) { score = 100 }
        else if key.words.contains(where: { $0.hasPrefix(q) }) { score = 85 }
        else if t.contains(q) { score = 65 }
        else if let f = fuzzy(q, in: t) { score = 25 + 25 * f }
        if bareHost.hasPrefix(q) || host.hasPrefix(q) { score = max(score, 95) }
        else if bareHost.contains(q) { score = max(score, 70) }
        else if u.contains(q) { score = max(score, 55) }
        return score
    }

    static func fuzzy(_ q: String, in text: String) -> Double? {
        guard q.count >= 3 else { return nil }
        var it = text.makeIterator()
        var gaps = 0
        var inGap = false
        for c in q {
            var found = false
            while let x = it.next() {
                if x == c { found = true; break }
                inGap = true
            }
            if !found { return nil }
            if inGap { gaps += 1; inGap = false }
        }
        return max(0, 1 - Double(gaps) / Double(q.count))
    }
}
