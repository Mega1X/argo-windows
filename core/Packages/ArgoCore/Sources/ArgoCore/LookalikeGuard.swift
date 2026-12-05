import Foundation

/// The lookalike login guard: before Argo fills a saved sign-in, is this page's address one of the
/// person's own sites, or one that only looks like one? Decided on this Mac from the sites the person
/// has history or pins for; nothing is looked up anywhere.
///
/// Thresholds, kept conservative so a site the person simply hasn't visited is rarely called a copy:
/// - homoglyphs: the address folds to the same skeleton as a known site (Cyrillic а, 0 for o, rn for m);
/// - typos: Damerau-Levenshtein distance on the name before the ending, counted on skeletons. Names of
///   3 letters or fewer never match, 4–7 letters match at distance 1, 8 or more at distance 2. So
///   `bbc.com` is not `cbc.ca`, and `gitlab.com` is not `github.com` (distance 2 on 6 letters);
/// - the same name under another ending (`paypal.co` for `paypal.com`) counts only for names of 5 or more
///   letters, and so does every match across endings;
/// - a borrowed name: the known site whole among the subdomains (`paypal.com.secure-login.xyz`), or its
///   name of 5 or more letters as a subdomain or a hyphenated part (`paypal-login.com`, `accounts-google.verify.io`).
public enum LookalikeGuard {
    public enum Reason: Equatable, Sendable {
        /// Letters from another script, or digits, that read as the known site's (`аpple.com`, `paypa1.com`).
        case homoglyph
        /// One or two letters added, dropped, changed or swapped (`gooogle.com`, `amazom.com`).
        case typo(distance: Int)
        /// The same name under another ending (`paypal.co`).
        case otherEnding
        /// The known site's name used inside another site's address (`paypal-login.com`).
        case borrowedName
    }

    public enum Verdict: Equatable, Sendable {
        /// One of the person's own sites, or a site its owner also uses (`sameOwner`).
        case familiar
        /// Looks like nothing the person uses (or is no web site: an IP address, localhost, one label).
        case unfamiliar
        /// Looks like `of`, a site the person uses, without being it.
        case lookalike(of: String, reason: Reason)

        /// The real site the warning points to.
        public var realSite: String? { if case .lookalike(let site, _) = self { return site }; return nil }
        /// The address the warning's button opens instead.
        public var realAddress: String? { realSite.map { "https://" + $0 } }
    }

    /// The verdict for `host`. `knownSites` are the registrable domains the person has history or pins for;
    /// `sameOwner` maps a known site to other sites its owner runs (`google.com: ["youtube.com"]`), which are
    /// then familiar too.
    public static func verdict(host: String, knownSites: Set<String>, sameOwner: [String: Set<String>] = [:]) -> Verdict {
        guard let name = Name(host: host) else { return .unfamiliar }
        let known = Set(knownSites.compactMap { Name(host: $0)?.site })
        if known.contains(name.site) { return .familiar }
        for (owner, others) in sameOwner where known.contains(Name(host: owner)?.site ?? "") {
            if others.contains(where: { Name(host: $0)?.site == name.site }) { return .familiar }
        }
        var best: (rank: Int, site: String, reason: Reason)?
        for site in known.sorted() {
            guard let k = Name(host: site), let (rank, reason) = match(name, k) else { continue }
            if best == nil || rank < best!.rank { best = (rank, site, reason) }
        }
        return best.map { .lookalike(of: $0.site, reason: $0.reason) } ?? .unfamiliar
    }

    /// Whether Argo may fill a saved sign-in on `host`: never on a lookalike.
    public static func shouldFill(host: String, knownSites: Set<String>, sameOwner: [String: Set<String>] = [:]) -> Bool {
        verdict(host: host, knownSites: knownSites, sameOwner: sameOwner).realSite == nil
    }

    /// How `c` resembles `k`, with a rank (lower is stronger), or nil.
    private static func match(_ c: Name, _ k: Name) -> (Int, Reason)? {
        let sameEnding = c.ending == k.ending
        let long = k.label.count >= 5
        if sameEnding || long {
            if c.label == k.label { return (1, .otherEnding) }
            if c.skeleton == k.skeleton { return (0, .homoglyph) }
            let n = k.skeleton.count, limit = n <= 3 ? 0 : n < 8 ? 1 : 2
            if limit > 0, let d = distance(c.skeleton, k.skeleton, limit: limit) { return (1 + d, .typo(distance: d)) }
        }
        // The whole known site among the subdomains, at any length.
        let sub = c.labels.dropLast(c.siteLabelCount).map(skeleton), whole = k.labels.map(skeleton)
        if sub.count >= whole.count, (0...(sub.count - whole.count)).contains(where: { Array(sub[$0..<$0 + whole.count]) == whole }) {
            return (4, .borrowedName)
        }
        // Its name as a subdomain or as a hyphenated part of any label.
        if long {
            let pieces = (sub + [c.skeleton]).flatMap { $0.split(separator: "-").map(String.init) }
            if pieces.contains(k.skeleton) { return (4, .borrowedName) }
        }
        return nil
    }

    // MARK: Names

    /// A host as the guard compares it: Unicode (punycode decoded), NFKC, lowercase, split at its registrable domain.
    struct Name {
        let labels: [String]
        let site: String
        let siteLabelCount: Int
        var label: String { labels[labels.count - siteLabelCount] }
        var ending: String { labels.suffix(siteLabelCount - 1).joined(separator: ".") }
        var skeleton: String { LookalikeGuard.skeleton(label) }

        init?(host raw: String) {
            var host = raw.precomposedStringWithCompatibilityMapping.lowercased()
                .replacingOccurrences(of: "\u{3002}", with: ".").trimmingCharacters(in: CharacterSet(charactersIn: ".[] "))
            if host.contains(":") || host.allSatisfy({ $0.isASCII && ($0.isNumber || $0 == ".") }) { return nil }  // IP literals
            let labels = host.split(separator: ".", omittingEmptySubsequences: false).map { label -> String in
                guard label.hasPrefix("xn--"), let decoded = Punycode.decode(String(label.dropFirst(4))) else { return String(label) }
                return decoded.precomposedStringWithCompatibilityMapping.lowercased()
            }
            guard labels.count >= 2, !labels.contains(""), labels.last != "localhost" else { return nil }
            host = labels.joined(separator: ".")
            self.labels = labels
            site = SiteKey.site(ofHost: host)
            siteLabelCount = site.split(separator: ".").count
        }
    }

    /// The label folded so that lookalikes become equal: marks dropped, lookalike letters and digits mapped to
    /// the Latin letter they pass for, then `rn` read as `m` and `vv` as `w`. Inspired by Unicode's UTS #39
    /// skeletons, with a compact table of the letters seen in lookalike addresses.
    static func skeleton(_ label: String) -> String {
        var out = ""
        for scalar in label.decomposedStringWithCanonicalMapping.unicodeScalars where scalar.properties.generalCategory != .nonspacingMark {
            out.unicodeScalars.append(confusables[scalar] ?? scalar)
        }
        return out.replacingOccurrences(of: "rn", with: "m").replacingOccurrences(of: "vv", with: "w")
    }

    private static let confusables: [Unicode.Scalar: Unicode.Scalar] = {
        let pairs: [(String, Character)] = [
            // Cyrillic
            ("а", "a"), ("в", "b"), ("ь", "b"), ("с", "c"), ("ԁ", "d"), ("е", "e"), ("һ", "h"), ("н", "h"), ("і", "i"),
            ("ј", "j"), ("к", "k"), ("ӏ", "l"), ("м", "m"), ("п", "n"), ("о", "o"), ("р", "p"), ("ԛ", "q"), ("г", "r"),
            ("ѕ", "s"), ("т", "t"), ("ц", "u"), ("ѵ", "v"), ("ԝ", "w"), ("ѡ", "w"), ("х", "x"), ("у", "y"), ("ү", "y"),
            // Greek
            ("α", "a"), ("β", "b"), ("ϲ", "c"), ("ε", "e"), ("η", "n"), ("ι", "i"), ("κ", "k"), ("ν", "v"), ("ο", "o"),
            ("ρ", "p"), ("τ", "t"), ("υ", "u"), ("μ", "u"), ("χ", "x"), ("γ", "y"), ("ω", "w"),
            // Latin lookalikes and digits
            ("ı", "i"), ("ɩ", "i"), ("ł", "l"), ("ƚ", "l"), ("ɑ", "a"), ("ɡ", "g"), ("ɢ", "g"), ("ʟ", "l"), ("ꞁ", "l"),
            ("0", "o"), ("1", "l"), ("3", "e"), ("5", "s"),
        ]
        var map: [Unicode.Scalar: Unicode.Scalar] = [:]
        for (from, to) in pairs { map[from.unicodeScalars.first!] = to.unicodeScalars.first! }
        return map
    }()

    /// Damerau-Levenshtein distance (optimal string alignment: a swap of neighbours counts 1), or nil when over `limit`.
    static func distance(_ a: String, _ b: String, limit: Int) -> Int? {
        let a = Array(a), b = Array(b)
        guard abs(a.count - b.count) <= limit else { return nil }
        if a.isEmpty || b.isEmpty { return max(a.count, b.count) }
        var d = [[Int]](repeating: [Int](repeating: 0, count: b.count + 1), count: a.count + 1)
        for i in 0...a.count { d[i][0] = i }
        for j in 0...b.count { d[0][j] = j }
        for i in 1...a.count {
            for j in 1...b.count {
                let cost = a[i - 1] == b[j - 1] ? 0 : 1
                d[i][j] = min(d[i - 1][j] + 1, d[i][j - 1] + 1, d[i - 1][j - 1] + cost)
                if i > 1, j > 1, a[i - 1] == b[j - 2], a[i - 2] == b[j - 1] { d[i][j] = min(d[i][j], d[i - 2][j - 2] + 1) }
            }
        }
        return d[a.count][b.count] <= limit ? d[a.count][b.count] : nil
    }
}

/// RFC 3492 punycode, the encoding of a non-ASCII label after `xn--`. Foundation reads such hosts
/// but does not decode them.
public enum Punycode {
    private static let base = 36, tMin = 1, tMax = 26, skew = 38, damp = 700

    /// The Unicode label for `encoded` (without its `xn--`), or nil when it is not valid punycode.
    public static func decode(_ encoded: String) -> String? {
        let input = Array(encoded.unicodeScalars)
        guard input.count <= 255 else { return nil }
        let delimiter = input.lastIndex(of: "-") ?? 0
        var output = Array(input[..<delimiter])
        guard output.allSatisfy(\.isASCII) else { return nil }
        var n = 128, i = 0, bias = 72, pos = delimiter > 0 ? delimiter + 1 : 0
        while pos < input.count {
            let oldI = i
            var w = 1, k = base
            while true {
                guard pos < input.count, let digit = digit(input[pos]) else { return nil }
                pos += 1
                guard digit <= (Int(Int32.max) - i) / w else { return nil }
                i += digit * w
                let t = k <= bias ? tMin : k >= bias + tMax ? tMax : k - bias
                if digit < t { break }
                guard w <= Int(Int32.max) / (base - t) else { return nil }
                w *= base - t
                k += base
            }
            bias = adapt(i - oldI, output.count + 1, first: oldI == 0)
            n += i / (output.count + 1)
            i %= output.count + 1
            guard let scalar = Unicode.Scalar(n), n >= 128 else { return nil }
            output.insert(scalar, at: i)
            i += 1
        }
        var s = ""
        s.unicodeScalars.append(contentsOf: output)
        return s
    }

    private static func digit(_ c: Unicode.Scalar) -> Int? {
        switch c.value {
        case 0x30...0x39: return Int(c.value) - 0x30 + 26
        case 0x41...0x5A: return Int(c.value) - 0x41
        case 0x61...0x7A: return Int(c.value) - 0x61
        default: return nil
        }
    }

    private static func adapt(_ delta: Int, _ points: Int, first: Bool) -> Int {
        var delta = first ? delta / damp : delta / 2, k = 0
        delta += delta / points
        while delta > ((base - tMin) * tMax) / 2 { delta /= base - tMin; k += base }
        return k + (base - tMin + 1) * delta / (delta + skew)
    }
}

// MARK: What the page tells Argo

extension LookalikeGuard {
    /// The expression Argo leaves waiting in its isolated world of a page's top frame: it settles once, with
    /// "focus" when a password field takes focus (only asked for on a lookalike page, `watchFocus`), or with
    /// "typed:" and the password when a password field of 8 or more characters loses focus. Argo hashes what it
    /// gets at once (PasswordReuse) and keeps only the salted hash; nothing leaves the Mac.
    public static func passwordWatchExpression(watchFocus: Bool) -> String {
        """
        new Promise(resolve => {
          const isPassword = t => t instanceof HTMLInputElement && t.type === 'password';
          const done = v => { removeEventListener('focusin', onFocus, true); removeEventListener('focusout', onBlur, true); resolve(v); };
          const onFocus = e => { if (\(watchFocus ? "true" : "false") && isPassword(e.target)) done('focus'); };
          const onBlur = e => { if (isPassword(e.target) && e.target.value.length >= 8) done('typed:' + e.target.value); };
          addEventListener('focusin', onFocus, true);
          addEventListener('focusout', onBlur, true);
        })
        """
    }

    /// What the page's answer was.
    public enum PasswordSignal: Equatable, Sendable {
        case focused
        case typed(String)
        /// Parses the watch's answer; nil for anything else.
        public init?(_ answer: String) {
            if answer == "focus" { self = .focused } else if answer.hasPrefix("typed:"), answer.count > 6 {
                self = .typed(String(answer.dropFirst(6)))
            } else { return nil }
        }
    }

    /// The sheet's words, calm and short.
    public static func lookalikeMessage(host: String, realSite: String) -> (title: String, detail: String, go: String, stay: String) {
        ("This may not be \(realSite)",
         "\(host) looks like \(realSite), a site you use, but it isn’t the same site. Argo won’t fill passwords here.",
         "Go to \(realSite)", "Stay here")
    }

    public static func reuseMessage(host: String, otherSite: String) -> (title: String, detail: String, ok: String) {
        ("You use this password on \(otherSite)",
         "If \(host) isn’t a site you trust, change your password on \(otherSite).",
         "OK")
    }
}
