import ArgoCore
import Foundation

/// Argo Proof's own two pages, from the Mac's extension: the writing desk (desk.html, desk.css and desk.js) in a tab,
/// and the popup's "Type or speak an instruction" (instruction.js behind popup.css) in a small window beside the page.
public enum ProofDesk {
    /// Nothing either page shows can load or send anything: both are whole in their own address.
    static let policy = "<meta http-equiv=\"Content-Security-Policy\" content=\"default-src 'none'; "
        + "style-src 'unsafe-inline'; script-src 'unsafe-inline'; base-uri 'none'; form-action 'none'\">"

    /// The desk's page: the Mac's files unchanged but for "this Mac", with bridge.js standing in for chrome.*; ""
    /// when a file is missing or isn't laid out as the Mac's.
    public static func page(html: String?, css: String?, script: String?, bridge: String?) -> String {
        guard var html, let css, let script, let bridge, !css.isEmpty, !script.isEmpty, !bridge.isEmpty else { return "" }
        let given = "<script>" + bridge + "\n((chrome) => {\n" + script + "\n})(argoProofChrome);</script>\n"
        for (mark, text) in [("<link rel=\"stylesheet\" href=\"desk.css\">", policy + "<style>" + css + "</style>"),
                             ("<script defer src=\"desk.js\"></script>", ""), ("</body>", given + "</body>")] {
            guard let place = html.range(of: mark) else { return "" }
            html.replaceSubrange(place, with: text)
        }
        return html.replacingOccurrences(of: "on this Mac", with: "on this PC")
    }

    /// What the desk's page may ask: a check of its draft, as a page's paragraph is ("deskLint").
    public static func request(_ raw: String) -> Proof.Request? {
        guard var o = try? JSONSerialization.jsonObject(with: Data(raw.utf8)) as? [String: Any],
              var message = o["message"] as? [String: Any], message["type"] as? String == "deskLint" else { return nil }
        message["type"] = "lint"
        o["message"] = message
        guard let data = try? JSONSerialization.data(withJSONObject: o) else { return nil }
        return Proof.request(String(decoding: data, as: UTF8.self))
    }
}

/// Type or speak an instruction: the words stay in Argo's own window, and only one of three styles leaves it for the
/// page, with the token of the selection the page's editor holds.
public enum ProofInstruction {
    /// The styles instruction.js's rules give, which are rewrite.js's.
    public static let styles: Set<String> = ["warmer", "shorter", "plain"]
    /// How long an instruction is listened to, and how much of it is kept, as on the Mac.
    public static let listenSeconds = 15
    public static let maxLength = 160

    /// The token in the editor's answer to "instruct"; nil when it holds no selection.
    public static func token(_ answer: String) -> String? {
        guard let o = try? JSONSerialization.jsonObject(with: Data(answer.utf8)) as? [String: Any],
              o["ready"] as? Bool == true, let token = o["token"] as? String, !token.isEmpty, token.count <= 64 else { return nil }
        return token
    }

    /// The script that hands the page's editor `style` for the selection `token`; nil for another style.
    public static func script(token: String, style: String) -> String? {
        guard styles.contains(style), !token.isEmpty else { return nil }
        return "argoProofBridge.instructed(\(Proof.literal(token)), \(Proof.literal(style)))"
    }

    /// The window's speech line and its buttons for `state`: "ready", "listening", "thinking", "missing" (no model),
    /// "bad", "failed", "downloading" (`detail`: its share, 0 to 1), "heard" (`detail`: the words) and "error"
    /// (`detail`: why).
    static func speech(state: String, detail: String) -> [String: Any] {
        func shown(_ status: String, speak: Bool = false, label: String = "Speak", install: String = "") -> [String: Any] {
            ["status": status, "speak": speak, "label": label, "install": install]
        }
        switch state {
        case "ready": return shown("Speak on this PC, or type a direction.", speak: true)
        case "listening": return shown("Listening on this PC…", speak: true, label: "Stop")
        case "thinking": return shown("Transcribing on this PC…")
        case "heard":
            var heard = shown("Review your instruction, then choose Preview.", speak: true)
            heard["words"] = String(detail.trimmingCharacters(in: .whitespacesAndNewlines).prefix(maxLength))
            return heard
        case "downloading":
            let share = Double(detail) ?? 0
            let percent = Int((min(1, max(0, share.isFinite ? share : 0)) * 100).rounded(.down))
            return shown("The English model is downloading, \(percent)%. You can type now.")
        case "failed", "bad":
            return shown("The English model isn’t ready. You can type now.", install: "Download again (78 MB)")
        case "error": return shown(detail.isEmpty ? "Speech stopped. Type your instruction or try again." : detail, speak: true)
        default: return shown("Speaking needs the English model. You can type now.", install: "Download English model (78 MB)")
        }
    }

    /// The script that shows `state` in the window.
    public static func speechScript(state: String, detail: String) -> String {
        guard let data = try? JSONSerialization.data(withJSONObject: speech(state: state, detail: detail), options: [.sortedKeys]) else {
            return ""
        }
        return "argoInstruction.speech(JSON.parse(" + Proof.literal(String(decoding: data, as: UTF8.self)) + "))"
    }

    /// The window's page. It says "speak", "stop" (what was said is used), "quiet" (it isn't), "install", "cancel" and
    /// "preview <style>" as console lines starting with `mark`; the instruction itself is never said.
    public static func page(rules: String?, css: String?, mark: String) -> String {
        guard let rules, let css, !rules.isEmpty, !css.isEmpty else { return "" }
        let safeMark = mark.filter { $0.isASCII && ($0.isLetter || $0.isNumber) }
        guard !safeMark.isEmpty else { return "" }
        return """
            <!doctype html><html lang="en"><head><meta charset="utf-8"><title>Rewrite instruction</title>\(ProofDesk.policy)
            <style>\(css)
            body{width:auto}#guide-form{margin-top:0}.actions button{flex:1}#install-speech{width:100%;margin-top:6px}
            </style></head><body><main>
            <section id="guide-form" aria-label="Rewrite instruction">
            <label for="instruction">Instruction</label>
            <input type="text" id="instruction" maxlength="\(maxLength)" spellcheck="false" autocomplete="off" placeholder="Make this warmer, keep the date">
            <div class="actions"><button type="button" id="speak" disabled>Speak</button><button type="button" id="preview" disabled>Preview</button><button type="button" id="cancel-guide">Cancel</button></div>
            <button type="button" id="install-speech" hidden></button>
            <p id="speech-status" role="status">You can ask for warmer, shorter, or plainer wording.</p></section>
            </main><script>\(rules)</script><script>
            (() => {
              const say = text => console.log('\(safeMark) ' + text);
              const $ = id => document.getElementById(id);
              const words = $('instruction'), speak = $('speak'), preview = $('preview'), install = $('install-speech');
              const status = text => { $('speech-status').textContent = text; };
              let listening = false, sent = false;
              const edited = () => { preview.disabled = sent || !words.value.trim(); };
              function send() {
                if (sent || !words.value.trim()) return;
                const style = ArgoProofInstruction.styleFor(words.value);
                if (!style) { status('Try “make this warmer”, “make this shorter”, or “use plain language”.'); return; }
                sent = true; edited(); speak.disabled = true;
                say('preview ' + style);
              }
              words.addEventListener('input', () => { if (listening) say('quiet'); edited(); });
              words.addEventListener('keydown', event => {
                if (event.isTrusted && event.key === 'Enter' && !event.isComposing) { event.preventDefault(); send(); }
              });
              preview.addEventListener('click', event => { if (event.isTrusted) send(); });
              speak.addEventListener('click', event => { if (event.isTrusted) say(listening ? 'stop' : 'speak'); });
              install.addEventListener('click', event => { if (event.isTrusted) { install.disabled = true; say('install'); } });
              $('cancel-guide').addEventListener('click', () => say('cancel'));
              globalThis.argoInstruction = {speech(shown) {
                if (sent) return;
                listening = shown.label === 'Stop';
                speak.textContent = shown.label; speak.disabled = !shown.speak;
                install.hidden = !shown.install; install.disabled = false; install.textContent = shown.install;
                status(shown.status);
                if (typeof shown.words === 'string') { words.value = shown.words; edited(); words.focus(); }
              }};
              words.focus();
            })();
            </script></body></html>
            """
    }
}

/// Argo Proof's writing desk (ABI 84): its page from resources/proof's files as text (NULL: missing), or "".
@_cdecl("argo_core_proof_desk")
public func argo_core_proof_desk(_ html: UnsafePointer<CChar>?, _ css: UnsafePointer<CChar>?, _ script: UnsafePointer<CChar>?,
                                 _ bridge: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(ProofDesk.page(html: html.map { String(cString: $0) }, css: css.map { String(cString: $0) },
                            script: script.map { String(cString: $0) }, bridge: bridge.map { String(cString: $0) }))
}

/// The desk's message as the page's it stands for (a "lint" for argo_core_proof_request and argo_core_proof_reply), or
/// "" for one the desk may not ask.
@_cdecl("argo_core_proof_desk_message")
public func argo_core_proof_desk_message(_ raw: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    guard case .lint(let id, let text, let language)? = ProofDesk.request(string(raw)),
          let data = try? JSONSerialization.data(withJSONObject: [
              "id": id, "message": ["type": "lint", "text": text, "language": language]] as [String: Any]) else { return returned("") }
    return returned(String(decoding: data, as: UTF8.self))
}

/// The instruction window's page, from instruction.js and popup.css as text (NULL: missing), or "".
@_cdecl("argo_core_proof_instruction_page")
public func argo_core_proof_instruction_page(_ rules: UnsafePointer<CChar>?, _ css: UnsafePointer<CChar>?,
                                             _ mark: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(ProofInstruction.page(rules: rules.map { String(cString: $0) }, css: css.map { String(cString: $0) }, mark: string(mark)))
}

/// The token in the editor's answer to "instruct", or "" when it holds no selection.
@_cdecl("argo_core_proof_instruction_token")
public func argo_core_proof_instruction_token(_ answer: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(ProofInstruction.token(string(answer)) ?? "")
}

/// The script that hands the page's editor a style for a token, or "" for a style Proof doesn't have.
@_cdecl("argo_core_proof_instruction_script")
public func argo_core_proof_instruction_script(_ token: UnsafePointer<CChar>?, _ style: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(ProofInstruction.script(token: string(token), style: string(style)) ?? "")
}

/// The script that shows a speech state in the instruction window.
@_cdecl("argo_core_proof_instruction_speech")
public func argo_core_proof_instruction_speech(_ state: UnsafePointer<CChar>?, _ detail: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(ProofInstruction.speechScript(state: string(state), detail: string(detail)))
}
