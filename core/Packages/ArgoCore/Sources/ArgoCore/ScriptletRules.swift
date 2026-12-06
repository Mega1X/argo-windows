import Foundation

/// The lists' scriptlets (`example.com##+js(name, args…)`), run before the page's first paint in Argo's isolated world
/// (never the page's: CLAUDE.md). An isolated world shares the page's DOM, cookies and storage but none of its
/// JavaScript, so the scriptlets Argo runs are the ones that work on those: removing attributes and classes that
/// anti-adblock walls and overlays use, removing their nodes, and setting the consent cookie or storage flag a site
/// checks. Scriptlets that would have to change the page's own JavaScript (abort-on-property-read, set-constant,
/// json-prune and the rest) are left out and counted in `skipped`; the engine's stand-ins cover the commonest of
/// those cases (NetworkFilterFile).
public struct ScriptletRules: Equatable, Sendable {
    public struct Call: Equatable, Hashable, Sendable {
        public let name: String
        public let args: [String]
    }

    struct Rule: Equatable, Sendable {
        var call: Call
        var hosts: [String]     // empty: every site
        var excluded: [String]
        var exception: Bool
    }

    private var rules: [Rule] = []
    public private(set) var skipped = 0

    /// The scriptlets Argo runs, by every name lists use for them.
    static let names: [String: String] = [
        "remove-attr": "removeAttr", "remove-attr.js": "removeAttr", "ra": "removeAttr", "ra.js": "removeAttr",
        "remove-class": "removeClass", "remove-class.js": "removeClass", "rc": "removeClass", "rc.js": "removeClass",
        "remove-node-text": "removeNodeText", "remove-node-text.js": "removeNodeText", "rmnt": "removeNodeText",
        "rmnt.js": "removeNodeText",
        "set-cookie": "setCookie", "set-cookie.js": "setCookie",
        "set-local-storage-item": "setLocalItem", "set-local-storage-item.js": "setLocalItem",
        "set-session-storage-item": "setSessionItem", "set-session-storage-item.js": "setSessionItem",
    ]

    /// Values a list may set in a cookie or storage: consent answers and small numbers, as list authors use them.
    static func safeValue(_ v: String) -> Bool {
        let words: Set<String> = ["", "true", "false", "yes", "no", "y", "n", "on", "off", "ok", "accept", "accepted",
                                  "reject", "rejected", "allow", "allowed", "deny", "denied", "necessary", "required",
                                  "$remove$", "undefined", "null", "emptyArr", "emptyObj", "dismiss", "dismissed", "hide"]
        if words.contains(v) { return true }
        if let n = Int(v), (0...32767).contains(n) { return true }
        return false
    }

    public init(lines: [String]) {
        for line in lines {
            guard let rule = Self.parse(line) else {
                if line.contains("#+js(") { skipped += 1 }
                continue
            }
            rules.append(rule)
        }
    }

    static func parse(_ line: String) -> Rule? {
        let exception = line.contains("#@#+js(")
        let marker = exception ? "#@#+js(" : "##+js("
        guard let range = line.range(of: marker), line.hasSuffix(")") else { return nil }
        let domains = String(line[..<range.lowerBound])
        let inner = String(line[range.upperBound..<line.index(before: line.endIndex)])
        let parts = splitArgs(inner)
        guard let first = parts.first, let fn = names[first.lowercased()] else { return nil }
        let args = Array(parts.dropFirst())
        switch fn {
        case "removeAttr", "removeClass":
            guard let names = args.first, !names.isEmpty, args.count <= 3,
                  names.allSatisfy({ $0.isLetter || $0.isNumber || "-_|".contains($0) }) else { return nil }
        case "removeNodeText":
            guard args.count >= 2, args[0].allSatisfy({ $0.isLetter || $0 == "#" }) else { return nil }
        case "setCookie", "setLocalItem", "setSessionItem":
            guard args.count >= 2, !args[0].isEmpty, args[0].count <= 128, safeValue(args[1]) else { return nil }
        default: return nil
        }
        var hosts: [String] = [], excluded: [String] = []
        for d in domains.split(separator: ",") {
            let name = d.trimmingCharacters(in: .whitespaces).lowercased()
            if name.hasPrefix("~") { excluded.append(String(name.dropFirst())) } else if !name.isEmpty { hosts.append(name) }
        }
        // A scriptlet for every site is too broad to run before every page: lists scope theirs.
        if hosts.isEmpty && !exception { return nil }
        return Rule(call: Call(name: fn, args: Array(args.prefix(3))), hosts: hosts, excluded: excluded, exception: exception)
    }

    /// Splits "a, b\, c, 'd, e'" into ["a", "b, c", "d, e"].
    public static func splitArgs(_ s: String) -> [String] {
        var out: [String] = [], cur = "", quote: Character?, escaped = false
        for ch in s {
            if escaped { cur.append(ch); escaped = false; continue }
            if ch == "\\" { escaped = true; continue }
            if let q = quote { if ch == q { quote = nil } else { cur.append(ch) }; continue }
            if (ch == "'" || ch == "\"") && cur.trimmingCharacters(in: .whitespaces).isEmpty { quote = ch; cur = ""; continue }
            if ch == "," { out.append(cur.trimmingCharacters(in: .whitespaces)); cur = ""; continue }
            cur.append(ch)
        }
        out.append(cur.trimmingCharacters(in: .whitespaces))
        return out
    }

    private static func covers(_ domain: String, host: String) -> Bool {
        host == domain || host.hasSuffix("." + domain)
    }

    /// The scriptlets for a page on `host`, without those an exception turns off.
    public func calls(host: String) -> [Call] {
        let h = host.lowercased()
        var on: [Call] = [], off = Set<Call>()
        for r in rules {
            guard !r.excluded.contains(where: { Self.covers($0, host: h) }) else { continue }
            guard r.hosts.isEmpty || r.hosts.contains(where: { Self.covers($0, host: h) }) else { continue }
            if r.exception { off.insert(r.call) } else if !on.contains(r.call) { on.append(r.call) }
        }
        return on.filter { !off.contains($0) }
    }

    /// The script for Argo's isolated world on `host`; empty when nothing applies.
    public func script(host: String) -> String {
        let calls = self.calls(host: host)
        guard !calls.isEmpty else { return "" }
        let list = calls.map { c in
            "[" + ([c.name] + c.args).map(Self.literal).joined(separator: ",") + "]"
        }.joined(separator: ",")
        return Self.library + "(\(list.isEmpty ? "[]" : "[" + list + "]"));"
    }

    static func literal(_ s: String) -> String {
        String(data: (try? JSONSerialization.data(withJSONObject: [s], options: .withoutEscapingSlashes)) ?? Data("[\"\"]".utf8),
               encoding: .utf8).map { String($0.dropFirst().dropLast()) } ?? "\"\""
    }

    /// The scriptlets themselves. They touch the DOM, cookies and storage only, and read nothing they send anywhere.
    static let library = """
    ((calls) => {
      const watch = fn => { fn(); new MutationObserver(fn).observe(document, { childList: true, subtree: true, attributes: true }); };
      const each = (sel, f) => { try { for (const e of document.querySelectorAll(sel)) f(e); } catch {} };
      const run = {
        removeAttr(names, sel) {
          const list = names.split('|');
          const s = sel || list.map(n => '[' + n + ']').join(',');
          watch(() => each(s, e => list.forEach(n => e.removeAttribute(n))));
        },
        removeClass(names, sel) {
          const list = names.split('|');
          const s = sel || list.map(n => '.' + n).join(',');
          watch(() => each(s, e => e.classList.remove(...list)));
        },
        removeNodeText(name, needle) {
          const re = needle.startsWith('/') && needle.endsWith('/') ? new RegExp(needle.slice(1, -1)) : null;
          const hit = t => re ? re.test(t) : t.includes(needle);
          const tag = name.toUpperCase();
          new MutationObserver(list => {
            for (const m of list) for (const n of m.addedNodes) {
              if ((n.nodeName === tag || (tag === '#TEXT' && n.nodeType === 3)) && hit(n.textContent || '')) n.remove();
            }
          }).observe(document, { childList: true, subtree: true });
        },
        setCookie(name, value) {
          if (value === '$remove$') { document.cookie = encodeURIComponent(name) + '=; max-age=0; path=/'; return; }
          document.cookie = encodeURIComponent(name) + '=' + encodeURIComponent(value) + '; path=/; max-age=31536000';
        },
        setLocalItem(key, value) { try { value === '$remove$' ? localStorage.removeItem(key) : localStorage.setItem(key, value); } catch {} },
        setSessionItem(key, value) { try { value === '$remove$' ? sessionStorage.removeItem(key) : sessionStorage.setItem(key, value); } catch {} },
      };
      for (const [fn, ...args] of calls) { try { run[fn](...args); } catch {} }
    })
    """
}
