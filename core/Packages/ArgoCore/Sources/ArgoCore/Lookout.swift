import Foundation

/// Lookout: Argo starts loading the page a person is about to open, from what they do in Argo itself
/// (a pointer resting on a link, a press, an address typed into the command bar) and from their own
/// history on this Mac. Nothing is sent anywhere to decide it. The page itself is loaded by Chromium's
/// own speculation rules (prerender, prefetch), so a page that turns out not to be opened is thrown
/// away by Chromium as any unused prerender is.
///
/// The protection (CLAUDE.md): only plain GET navigations to http(s) pages, never an address that looks
/// like it changes something (signing out, deleting, paying, a token in its query), never in a private
/// space, never while the Mac is saving power or data or is critically short of memory, and never on a site the person turned
/// it off for.
public enum Lookout {
    public enum Kind: String, Codable, Sendable {
        case prerender, prefetch
        /// A prerender that stops before the page's first script runs (Chromium's prerender_until_script): the
        /// page's HTML, styles and images load and lay out, and nothing of the page's own code runs until a press
        /// upgrades it to a full prerender. Engines from 0.2.16.
        case prerenderUntilScript = "prerender_until_script"

        /// How far a speculation goes, for upgrades: a prefetch, then until the first script, then all of it.
        var depth: Int { self == .prefetch ? 0 : self == .prerenderUntilScript ? 1 : 2 }
    }

    /// How long the pointer rests on a same-site link before its page is prerendered.
    public static let restDelay: TimeInterval = 0.1
    /// The same with prerender_until_script, which runs none of the page's code and so can start sooner.
    public static let untilScriptRestDelay: TimeInterval = 0.03
    /// How long a speculation the pointer left is kept, in case it comes back.
    public static let leaveGrace: TimeInterval = 1.0
    /// Speculations at once, in one page.
    public static let maxActive = 2
    /// How long a typed complete address waits for the next keystroke before its page starts loading.
    public static let typedPause: TimeInterval = 0.15
    /// Times a page from history was opened before the command bar loads it ahead.
    public static let historyVisits = 3

    // MARK: Which addresses

    private static let riskyWords: Set<String> = [
        "logout", "logoff", "signout", "signoff", "delete", "remove", "unsubscribe", "cancel", "checkout",
        "cart", "confirm", "pay", "payment", "purchase", "buy", "destroy", "revoke", "deactivate",
    ]
    private static let riskyPairs: Set<String> = ["log out", "log off", "sign out", "sign off", "add to"]
    private static let tokenKeys: Set<String> = [
        "token", "access_token", "id_token", "auth", "authtoken", "sig", "signature", "session", "sessionid", "sid",
        "nonce", "code", "otp", "key", "apikey", "api_key", "password", "pass", "secret", "csrf", "xsrf", "ticket",
    ]

    /// Whether Lookout may load `address` before it is opened: an http(s) address with a host and no
    /// user name, whose path and query name nothing that changes state and carry no token.
    public static func isSafe(_ address: String) -> Bool {
        guard let c = URLComponents(string: address), let scheme = c.scheme?.lowercased(), scheme == "http" || scheme == "https",
              let host = c.host, !host.isEmpty, c.user == nil, c.password == nil else { return false }
        let words = (c.percentEncodedPath + " " + (c.percentEncodedQuery ?? "")).removingPercentEncoding?.lowercased() ?? ""
        let tokens = words.split(whereSeparator: { !$0.isLetter && !$0.isNumber }).map(String.init)
        if tokens.contains(where: riskyWords.contains) { return false }
        for (a, b) in zip(tokens, tokens.dropFirst()) where riskyPairs.contains(a + " " + b) { return false }
        for item in c.queryItems ?? [] {
            let name = item.name.lowercased()
            if name == "action" || name == "do" || name == "cmd" { return false }
            if tokenKeys.contains(name) || name.hasSuffix("token") || name.hasSuffix("_sig") { return false }
            // A long run of letters, digits, - and _ is a token whatever its name.
            if let v = item.value, v.count >= 32, v.allSatisfy({ $0.isLetter || $0.isNumber || $0 == "-" || $0 == "_" }) { return false }
        }
        return true
    }

    /// The same site, as Chromium's speculation rules count it: the scheme and the registrable domain.
    public static func sameSite(_ a: String, _ b: String) -> Bool {
        guard let ua = URL(string: a), let ub = URL(string: b), ua.scheme?.lowercased() == ub.scheme?.lowercased(),
              let sa = SiteKey.site(of: a), let sb = SiteKey.site(of: b) else { return false }
        return sa == sb
    }

    /// The same document (only the fragment differs): nothing to load.
    public static func sameDocument(_ a: String, _ b: String) -> Bool {
        func strip(_ s: String) -> String { s.split(separator: "#", maxSplits: 1, omittingEmptySubsequences: false).first.map(String.init) ?? s }
        return strip(a) == strip(b)
    }

    public enum Trigger: Sendable { case rest, press }

    /// What to start for a link on `page`: a rest prerenders a same-site page (only until its first script
    /// with `untilScript`); a press prerenders a same-site page fully and prefetches another site's, which
    /// Chromium does without that site's cookies. nil when the link is not one to load.
    public static func kind(for link: String, on page: String, trigger: Trigger, untilScript: Bool = false) -> Kind? {
        guard isSafe(link), isSafe(page) || page.hasPrefix("http"), !sameDocument(link, page) else { return nil }
        if sameSite(link, page) { return trigger == .rest && untilScript ? .prerenderUntilScript : .prerender }
        return trigger == .press ? .prefetch : nil
    }

    // MARK: When

    /// macOS's memory pressure, as `kern.memorystatus_vm_pressure_level` and Activity Monitor report it.
    public enum Memory: Int, Sendable {
        case normal = 1, warning = 2, critical = 4
        /// The level the kernel reports (1, 2 or 4); anything else counts as normal.
        public init(level: Int) { self = Memory(rawValue: level) ?? (level > 4 ? .critical : .normal) }
    }

    /// What the Mac and the page allow right now. Lookout runs only when every one says yes. Under
    /// memory pressure (warning) a page keeps one speculation instead of `maxActive`; at critical
    /// pressure Lookout pauses.
    public struct Conditions: Equatable, Sendable {
        public var enabled = true
        public var siteAllowed = true
        public var privateSpace = false
        public var lowPower = false
        public var lowData = false
        public var memory = Memory.normal
        public init(enabled: Bool = true, siteAllowed: Bool = true, privateSpace: Bool = false, lowPower: Bool = false,
                    lowData: Bool = false, memory: Memory = .normal) {
            self.enabled = enabled; self.siteAllowed = siteAllowed; self.privateSpace = privateSpace
            self.lowPower = lowPower; self.lowData = lowData; self.memory = memory
        }
        public var allows: Bool { enabled && siteAllowed && !privateSpace && !lowPower && !lowData && memory != .critical }
        /// Speculations a page may hold now.
        public var limit: Int { !allows ? 0 : memory == .warning ? 1 : Lookout.maxActive }
    }

    // MARK: The page's speculations

    public struct Speculation: Equatable, Sendable {
        public let url: String
        public let kind: Kind
        public init(url: String, kind: Kind) { self.url = url; self.kind = kind }
        /// The key of its rules element in the page.
        public var key: String { kind.rawValue + " " + url }
    }

    /// The speculations one page has, newest last, at most `limit` (`maxActive`, or what the Mac's
    /// conditions allow). A prerender of a URL replaces a prefetch of it; a new one past the limit
    /// pushes out the oldest.
    public struct Plan: Equatable, Sendable {
        public private(set) var active: [Speculation] = []
        public init() {}

        @discardableResult
        public mutating func add(_ s: Speculation, limit: Int = Lookout.maxActive) -> Bool {
            let limit = max(1, min(limit, Lookout.maxActive))
            if let i = active.firstIndex(where: { $0.url == s.url }) {
                if active[i].kind.depth >= s.kind.depth { return false }
                active.remove(at: i)
            }
            active.append(s)
            if active.count > limit { active.removeFirst(active.count - limit) }
            return true
        }

        @discardableResult
        public mutating func remove(url: String) -> Bool {
            let before = active.count
            active.removeAll { $0.url == url }
            return active.count != before
        }

        @discardableResult
        public mutating func clear() -> Bool {
            defer { active = [] }
            return !active.isEmpty
        }
    }

    /// The script that makes the page's speculation rules match `plan`: one `speculationrules` element per
    /// speculation, marked with `attribute`, so those that stay are not started again. A page whose
    /// policy asks for a nonce gets the nonce of its own scripts. The rules are only addresses already
    /// on the page, so the page learns nothing new.
    public static func script(for plan: Plan, attribute: String) -> String {
        let want = plan.active.map { s -> [String: Any] in
            let rules: [String: Any] = [s.kind.rawValue: [["source": "list", "urls": [s.url], "eagerness": "immediate"]]]
            return ["key": s.key, "rules": rules]
        }
        let json = (try? JSONSerialization.data(withJSONObject: want, options: [.sortedKeys]))
            .flatMap { String(data: $0, encoding: .utf8) } ?? "[]"
        let attr = attribute.filter { $0.isLetter || $0.isNumber || $0 == "-" }
        return """
        (() => {
          const k = 'data-\(attr)', want = \(json);
          const have = new Map([...document.querySelectorAll('script[' + k + ']')].map(e => [e.getAttribute(k), e]));
          for (const [key, e] of have) if (!want.some(w => w.key === key)) e.remove();
          const n = document.querySelector('script[nonce]');
          for (const w of want) {
            if (have.has(w.key)) continue;
            const s = document.createElement('script');
            s.type = 'speculationrules';
            if (n && n.nonce) s.nonce = n.nonce;
            s.setAttribute(k, w.key);
            s.textContent = JSON.stringify(w.rules);
            (document.head || document.documentElement).append(s);
          }
        })();
        """
    }

    // MARK: The command bar

    /// A typed complete address ("something.com", "news.example.co.uk/path"): the page it opens. nil for
    /// anything that might be a search or isn't a whole domain yet.
    public static func typedAddress(_ text: String) -> String? {
        let t = text.trimmingCharacters(in: .whitespaces)
        guard !t.isEmpty, !t.contains(" ") else { return nil }
        var rest = t
        var scheme = "https"
        for s in ["https://", "http://"] where rest.lowercased().hasPrefix(s) {
            scheme = String(s.dropLast(3)); rest = String(rest.dropFirst(s.count))
        }
        let host = rest.split(separator: "/", maxSplits: 1, omittingEmptySubsequences: false).first.map(String.init) ?? rest
        let labels = host.lowercased().split(separator: ".", omittingEmptySubsequences: false)
        guard labels.count >= 2, labels.allSatisfy({ !$0.isEmpty && $0.count <= 63 }),
              labels.allSatisfy({ $0.allSatisfy { $0.isASCII && ($0.isLetter || $0.isNumber || $0 == "-") } }),
              let tld = labels.last, tld.count >= 2, tld.count <= 24, tld.allSatisfy(\.isLetter),
              !labels.contains(where: { $0.hasPrefix("-") || $0.hasSuffix("-") }) else { return nil }
        let path = rest.count > host.count ? String(rest.dropFirst(host.count)) : "/"
        let address = "\(scheme)://\(host.lowercased())\(path)"
        return isSafe(address) ? address : nil
    }

    /// Whether a page from history is opened often enough to load ahead when it is the command bar's top hit.
    public static func historyQualifies(address: String, visits: Int) -> Bool {
        visits >= historyVisits && isSafe(address)
    }

    /// Two addresses that open the same page (a trailing slash, the host's case).
    public static func samePage(_ a: String, _ b: String) -> Bool {
        func norm(_ s: String) -> String {
            guard var c = URLComponents(string: s) else { return s }
            c.host = c.host?.lowercased(); c.scheme = c.scheme?.lowercased(); c.fragment = nil
            if c.path.isEmpty { c.path = "/" }
            return c.string ?? s
        }
        return norm(a) == norm(b)
    }

    // MARK: Connection warming

    /// The hosts to warm: the most visited first, at most `limit`, safe http(s) only, each once.
    public static func warmHosts(_ visits: [(address: String, visits: Int)], limit: Int = 3) -> [String] {
        var seen = Set<String>()
        var out: [String] = []
        for v in visits.sorted(by: { $0.visits > $1.visits }) where isSafe(v.address) {
            guard let host = URL(string: v.address)?.host?.lowercased(), seen.insert(host).inserted else { continue }
            out.append(host)
            if out.count == limit { break }
        }
        return out
    }
}
