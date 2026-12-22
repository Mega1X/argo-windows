import ArgoCore
import Foundation

/// Argo Proof, the Mac's bundled writing checker (resources/argo-proof: the Harper grammar engine in an MV3 extension).
/// Windows has no extension engine, so the shell keeps the engine in a hidden page of Argo's own (argo-proof://offline,
/// as the Mac's NativeWorkspace ProofHarper) and runs the Mac's editor.js and rewrite.js in a world of Argo's own in the
/// page's top frame, behind resources/proof/bridge.js. This decides where it runs, the sites it checks by itself,
/// what a page's message may ask, the engine's call, the answer the page gets and the words learned. Nothing leaves
/// this PC: the engine is a file beside argo.exe and the words stay in the data folder.
public enum Proof {
    /// settings.json: Settings ▸ Argo Proof turned off (absent: on, as the Mac's bundled extension starts enabled).
    public static let offKey = "argoProofOff"
    /// settings.json: the sites Proof checks by itself, the Mac popup's "Enable automatically on this site".
    public static let sitesKey = "proofSites"
    /// The Mac worker's limits: a paragraph of at most 8,192 characters, at most 24 suggestions.
    public static let maxLength = 8192
    public static let maxIssues = 24
    /// The engine's own address for its compiled code, one of the two its engine.js accepts.
    public static let engineURL = "argo-proof://offline/engine.wasm"

    /// Pages Proof works on: a website's, never in an incognito or Stronghold window (the Mac's manifest says
    /// "incognito": "not_allowed", and its worker takes only http and https pages).
    public static func allows(url: String, isPrivate: Bool) -> Bool {
        !isPrivate && site(of: url) != nil
    }

    /// The site a page belongs to for automatic checks: its host, as the Mac's origin pattern for the site.
    public static func site(of page: String) -> String? {
        AppSettings.filterHost(page)
    }

    static func object(_ json: String?) -> [String: Any] {
        guard let json, let read = try? JSONSerialization.jsonObject(with: Data(json.utf8)) as? [String: Any] else { return [:] }
        return read
    }

    static func text(_ object: [String: Any]) -> String? {
        guard let data = try? JSONSerialization.data(withJSONObject: object, options: [.prettyPrinted, .sortedKeys]) else {
            return nil
        }
        return String(decoding: data, as: UTF8.self)
    }

    /// Whether Settings ▸ Argo Proof is on, by settings.json's text.
    public static func on(settings json: String?) -> Bool {
        (object(json)[offKey] as? Bool) != true
    }

    /// Whether Proof checks `page` by itself: on, and its site turned on.
    public static func automatic(page: String, settings json: String?) -> Bool {
        guard on(settings: json), let site = site(of: page) else { return false }
        return (object(json)[sitesKey] as? [String])?.contains(site) ?? false
    }

    /// settings.json's text with Settings ▸ Argo Proof set, every other key kept.
    public static func turned(_ on: Bool, settings json: String?) -> String? {
        var o = object(json)
        if on { o.removeValue(forKey: offKey) } else { o[offKey] = true }
        return text(o)
    }

    /// settings.json's text with `page`'s site put in or taken out of the sites checked by themselves, every other key
    /// kept; nil for a page without a site.
    public static func toggledSite(page: String, settings json: String?) -> String? {
        guard let site = site(of: page) else { return nil }
        var o = object(json)
        var sites = (o[sitesKey] as? [String]) ?? []
        if let i = sites.firstIndex(of: site) { sites.remove(at: i) } else { sites.append(site) }
        if sites.isEmpty { o.removeValue(forKey: sitesKey) } else { o[sitesKey] = sites.sorted() }
        return text(o)
    }

    /// The script for Argo's world in the page: the bridge, then the Mac's editor.js and rewrite.js, each given the
    /// bridge's `chrome`. Empty when a file is missing.
    public static func pageScript(bridge: String?, editor: String?, rewrite: String?) -> String {
        guard let bridge, let editor, let rewrite, !bridge.isEmpty, !editor.isEmpty, !rewrite.isEmpty else { return "" }
        func given(_ source: String) -> String { "((chrome) => {\n" + source + "\n})(argoProofChrome);\n" }
        return bridge + "\n" + given(editor) + given(rewrite)
    }

    /// What a page's message asks, once checked as the Mac's worker checks it.
    public enum Request: Equatable {
        case lint(id: Int, text: String, language: String)
        case learn(id: Int, word: String)
        /// The page let go of the selection an instruction was for.
        case instructionEnded(id: Int)
    }

    /// The bridge's message ({"id": n, "message": {...}}) as a request; nil for anything else. Only "lint" (a
    /// paragraph of at most 8,192 characters) and "learn" (one word) are taken, as the Mac's worker takes them.
    public static func request(_ raw: String) -> Request? {
        guard let o = try? JSONSerialization.jsonObject(with: Data(raw.utf8)) as? [String: Any],
              let id = o["id"] as? Int, id > 0, let message = o["message"] as? [String: Any],
              let type = message["type"] as? String else { return nil }
        switch type {
        case "lint":
            guard let text = message["text"] as? String, text.utf16.count <= maxLength else { return nil }
            let language = (message["language"] as? String).flatMap { $0.count <= 35 ? $0 : nil } ?? "en-US"
            return .lint(id: id, text: text, language: language)
        case "learn":
            guard let word = message["word"] as? String, isWord(word) else { return nil }
            return .learn(id: id, word: word)
        case "instructionEnded":
            return .instructionEnded(id: id)
        default:
            return nil
        }
    }

    /// `value` as a JavaScript literal (a JSON string), safe on one line.
    static func literal(_ value: String) -> String {
        guard let data = try? JSONSerialization.data(withJSONObject: [value], options: [.fragmentsAllowed]) else { return "\"\"" }
        let array = String(decoding: data, as: UTF8.self)
        return String(array.dropFirst().dropLast())
            .replacingOccurrences(of: "\u{2028}", with: "\\u2028").replacingOccurrences(of: "\u{2029}", with: "\\u2029")
    }

    /// The engine page's expression for a paragraph: a promise of the engine's suggestions.
    public static func engineExpression(text: String, language: String) -> String {
        "ArgoProofEngine.check(\(literal(text)), \(literal(engineURL)), \(literal(language)))"
    }

    /// A word Learn word keeps, as the Mac's worker allows it: a letter, then 1 to 47 letters, marks, apostrophes or
    /// hyphens.
    public static func isWord(_ term: String) -> Bool {
        term.range(of: "^[\\p{L}][\\p{L}\\p{M}'’-]{1,47}$", options: .regularExpression) != nil
    }

    /// The form a learned word is kept and compared in, as the Mac's wordKey: NFC and lower case.
    public static func key(_ word: String) -> String {
        word.precomposedStringWithCanonicalMapping.lowercased(with: Locale(identifier: "en"))
    }

    /// The learned words in proof-words.json's text.
    public static func words(_ file: String?) -> Set<String> {
        Set((object(file)["words"] as? [String] ?? []).filter(isWord).map(key))
    }

    /// proof-words.json's text with `word` learned; nil for a word Proof doesn't keep.
    public static func learned(_ word: String, file: String?) -> String? {
        guard isWord(word) else { return nil }
        var o = object(file)
        var list = words(file)
        list.insert(key(word))
        o["words"] = list.sorted()
        return text(o)
    }

    /// The page's answer for a paragraph: the engine's suggestions (`answer`, JSON; nil when the engine failed),
    /// each checked against the paragraph, without the learned words, at most 24, as the Mac's worker answers.
    public static func reply(text: String, answer: String?, words: Set<String>) -> [String: Any] {
        guard let answer, let rows = try? JSONSerialization.jsonObject(with: Data(answer.utf8)) as? [[String: Any]] else {
            return ["error": "The local grammar engine is unavailable."]
        }
        let units = Array(text.utf16)
        var issues: [[String: Any]] = []
        for row in rows {
            guard issues.count < maxIssues, let start = row["start"] as? Int, let end = row["end"] as? Int,
                  start >= 0, end > start, end <= units.count, let original = row["text"] as? String,
                  String(decoding: units[start..<end], as: UTF16.self) == original,
                  let detail = row["detail"] as? String,
                  let suggestions = (row["suggestions"] as? [Any])?.compactMap({ $0 as? String }), !suggestions.isEmpty
            else { continue }
            if isWord(original) && words.contains(key(original)) { continue }
            issues.append(["start": start, "end": end, "text": original,
                           "kind": row["kind"] as? String == "spelling" ? "spelling" : "grammar",
                           "detail": detail, "suggestions": Array(suggestions.prefix(4))])
        }
        return ["issues": issues]
    }

    /// The script that hands message `id`'s answer back to the page's world.
    public static func answerScript(id: Int, reply: [String: Any]) -> String {
        guard let data = try? JSONSerialization.data(withJSONObject: reply, options: [.sortedKeys]) else {
            return "argoProofBridge.answer(\(id), {\"error\":\"Unable to check this draft.\"})"
        }
        let json = String(decoding: data, as: UTF8.self)
            .replacingOccurrences(of: "\u{2028}", with: "\\u2028").replacingOccurrences(of: "\u{2029}", with: "\\u2029")
        return "argoProofBridge.answer(\(id), " + json + ")"
    }

    /// What a reply says, for the check log (never the paragraph): its count and first change.
    public static func summary(_ reply: [String: Any]) -> String {
        if reply["stale"] != nil { return "stale" }
        guard let issues = reply["issues"] as? [[String: Any]] else { return "unavailable" }
        guard let first = issues.first, let text = first["text"] as? String,
              let change = (first["suggestions"] as? [String])?.first else { return "no suggestions" }
        return "\(issues.count) suggestions, first \(text) → \(change.isEmpty ? "(remove)" : change)"
    }

    /// The commands Argo gives the page's editor, as the Mac's worker sends them: check the focused draft, open Fix
    /// just this on the selection, stop.
    public static let commands: Set<String> = ["focusProof", "rewriteSelection", "endProof"]

    /// The script for `command` in Argo's world in the page; nil for one Proof doesn't have. "instruct" holds the
    /// selection for an instruction (ProofInstruction).
    public static func commandScript(_ command: String) -> String? {
        if command == "instruct" { return "argoProofBridge.instruct()" }
        return commands.contains(command) ? "argoProofBridge.command(\(literal(command)))" : nil
    }

    /// The editor's answer to a command ({"message": ..., "opened": ...}) as the notice Argo shows, or "" for none:
    /// a check that found a draft says nothing more, as the Mac's shortcut doesn't.
    public static func notice(command: String, answer: String?) -> String {
        guard let answer, let o = try? JSONSerialization.jsonObject(with: Data(answer.utf8)) as? [String: Any] else {
            return command == "endProof" ? "" : "Argo Proof is unavailable on this page"
        }
        let message = (o["message"] as? String ?? "").trimmingCharacters(in: CharacterSet(charactersIn: ". "))
        switch command {
        case "focusProof": return message == "Checking this paragraph" ? "" : message
        case "rewriteSelection": return o["opened"] as? Bool == true ? "" : message
        case "instruct", "instructed":
            if o["ready"] as? Bool == true || o["opened"] as? Bool == true { return "" }
            let error = (o["error"] as? String ?? "").trimmingCharacters(in: CharacterSet(charactersIn: ". "))
            return error.isEmpty ? (message.isEmpty ? "Argo Proof is unavailable on this page" : message) : error
        default: return ""
        }
    }
}

/// Argo Proof (ABI 83): whether it works on `url` (`isPrivate`: an incognito or Stronghold window).
@_cdecl("argo_core_proof_allows")
public func argo_core_proof_allows(_ url: UnsafePointer<CChar>?, _ isPrivate: Int32) -> Int32 {
    Proof.allows(url: string(url), isPrivate: isPrivate != 0) ? 1 : 0
}

/// Whether Settings ▸ Argo Proof is on (settings.json's text, NULL: none): 1 or 0.
@_cdecl("argo_core_proof_on")
public func argo_core_proof_on(_ settings: UnsafePointer<CChar>?) -> Int32 {
    Proof.on(settings: settings.map { String(cString: $0) }) ? 1 : 0
}

/// Whether Proof checks `page` by itself: 1 or 0.
@_cdecl("argo_core_proof_automatic")
public func argo_core_proof_automatic(_ settings: UnsafePointer<CChar>?, _ page: UnsafePointer<CChar>?) -> Int32 {
    Proof.automatic(page: string(page), settings: settings.map { String(cString: $0) }) ? 1 : 0
}

/// The script for Argo's world in a page, from resources/proof's files as text (NULL: missing); "" without them.
@_cdecl("argo_core_proof_page_script")
public func argo_core_proof_page_script(_ bridge: UnsafePointer<CChar>?, _ editor: UnsafePointer<CChar>?,
                                        _ rewrite: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(Proof.pageScript(bridge: bridge.map { String(cString: $0) }, editor: editor.map { String(cString: $0) },
                              rewrite: rewrite.map { String(cString: $0) }))
}

/// A page's message: "lint\t<id>\t<engine expression>", "learn\t<id>\t<word>", "instructionEnded\t<id>\t", or "" for one Proof doesn't take.
@_cdecl("argo_core_proof_request")
public func argo_core_proof_request(_ raw: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    switch Proof.request(string(raw)) {
    case .lint(let id, let text, let language)?:
        return returned("lint\t\(id)\t\(Proof.engineExpression(text: text, language: language))")
    case .learn(let id, let word)?:
        return returned("learn\t\(id)\t\(word)")
    case .instructionEnded(let id)?:
        return returned("instructionEnded\t\(id)\t")
    case nil:
        return returned("")
    }
}

/// The answer for a page's message `raw`: "<summary>\n<script>". `answer` is the engine's JSON (NULL: it failed) for
/// a lint, `words` proof-words.json's text; `state` 1: a newer paragraph took its place, 2: a learn saved, 3: a learn
/// that couldn't be saved. "" for a message Proof doesn't take.
@_cdecl("argo_core_proof_reply")
public func argo_core_proof_reply(_ raw: UnsafePointer<CChar>?, _ answer: UnsafePointer<CChar>?,
                                  _ words: UnsafePointer<CChar>?, _ state: Int32) -> UnsafeMutablePointer<CChar> {
    let reply: [String: Any]
    let id: Int
    switch Proof.request(string(raw)) {
    case .lint(let lintID, let text, _)?:
        id = lintID
        reply = state == 1 ? ["stale": true]
            : Proof.reply(text: text, answer: answer.map { String(cString: $0) }, words: Proof.words(words.map { String(cString: $0) }))
    case .learn(let learnID, _)?:
        id = learnID
        reply = ["saved": state == 2]
    case .instructionEnded?, nil:
        return returned("")
    }
    let summary = reply["saved"] != nil ? (state == 2 ? "learned a word" : "a word wasn't saved") : Proof.summary(reply)
    return returned(summary + "\n" + Proof.answerScript(id: id, reply: reply))
}

/// proof-words.json's text (NULL: none) with `word` learned, or "" for a word Proof doesn't keep.
@_cdecl("argo_core_proof_learned")
public func argo_core_proof_learned(_ word: UnsafePointer<CChar>?, _ file: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(Proof.learned(string(word), file: file.map { String(cString: $0) }) ?? "")
}

/// The script for a command in Argo's world in a page, or "" for one Proof doesn't have.
@_cdecl("argo_core_proof_command")
public func argo_core_proof_command(_ command: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(Proof.commandScript(string(command)) ?? "")
}

/// The notice for a command's answer (NULL: the page's world was gone), or "" for none.
@_cdecl("argo_core_proof_notice")
public func argo_core_proof_notice(_ command: UnsafePointer<CChar>?, _ answer: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(Proof.notice(command: string(command), answer: answer.map { String(cString: $0) }))
}
