import ArgoCore
import Foundation

/// Argo Speak, the Mac's on-device dictation (ArgoSpeak with the Whisper Tiny English engine, ArgoSpeakRules in
/// ArgoCore): hold the right Ctrl key in a text field, talk, and let go; Ctrl+Shift+Space starts and stops it hands-free
/// and Escape cancels. The words are heard by argo-speak.exe beside argo.exe, which records the microphone and runs
/// OpenAI's Whisper model (whisper.cpp) on this PC; nothing heard or typed is saved or sent anywhere. The Mac's Right
/// Option and Option-Space are the right Ctrl key and Ctrl+Shift+Space here: Windows keyboards type characters with the
/// right Alt key (AltGr), and Alt+Space opens a window's menu.
public enum WindowsSpeak {
    /// The Mac's SpeakKeyMachine in one of its states ("idle", "waiting", "holding", "toggled").
    static func machine(_ state: String) -> SpeakKeyMachine? {
        var keys = SpeakKeyMachine()
        switch state {
        case "idle": break
        case "waiting": _ = keys.handle(.holdKeyDown)
        case "holding": _ = keys.handle(.holdKeyDown); _ = keys.handle(.waitEnded)
        case "toggled": _ = keys.handle(.toggleKey)
        default: return nil
        }
        return keys
    }

    static func name(_ state: SpeakKeyMachine.State) -> String {
        switch state {
        case .idle: return "idle"
        case .waiting: return "waiting"
        case .holding: return "holding"
        case .toggled: return "toggled"
        }
    }

    /// The machine's next state and what to do ("wait", "start", "finish", "cancel", or "" for nothing) after `input`
    /// ("holdKeyDown", "holdKeyUp", "otherKeyDown", "toggleKey", "escape", "waitEnded"); nil for an unknown state or input.
    public static func handle(state: String, input: String) -> (state: String, action: String)? {
        guard var keys = machine(state) else { return nil }
        let event: SpeakKeyMachine.Input
        switch input {
        case "holdKeyDown": event = .holdKeyDown
        case "holdKeyUp": event = .holdKeyUp
        case "otherKeyDown": event = .otherKeyDown
        case "toggleKey": event = .toggleKey
        case "escape": event = .escape
        case "waitEnded": event = .waitEnded
        default: return nil
        }
        let action: String
        switch keys.handle(event) {
        case .wait: action = "wait"
        case .start: action = "start"
        case .finish: action = "finish"
        case .cancel: action = "cancel"
        case nil: action = ""
        }
        return (name(keys.state), action)
    }

    /// How long the key stays down alone before listening starts, in milliseconds (the Mac's holdDelay).
    public static var holdDelayMilliseconds: Int { Int(SpeakKeyMachine.holdDelay * 1000) }

    /// Pages Speak types into, as the Mac's ArgoSpeakPage: http, https and file pages, never Argo's own.
    public static func allows(url: String) -> Bool {
        guard let scheme = URL(string: url)?.scheme?.lowercased() else { return false }
        return ["http", "https", "file"].contains(scheme)
    }

    /// The Mac's scripts (SpeakFieldFilter), for Argo's own isolated world in the page's top frame, each called with
    /// the token and the words as JSON data, never as code: "capture" finds the focused field Speak may type into (null
    /// for a password, a code or a locked field) and returns its token and box; "recapture" does that only while the
    /// last field still has the caret; "verify" says whether it still has it; "insert" types the words there as a typed
    /// word would and says whether the cleanup can be undone; "restore" puts back the words as heard; "forget" lets go
    /// of the field. nil for another kind.
    public static func script(_ kind: String, token: String, text: String) -> String? {
        let body: String
        switch kind {
        case "capture": body = SpeakFieldFilter.captureScript
        case "recapture":
            body = "if (!(() => { " + SpeakFieldFilter.verifyScript + " })()) return null;\n" + SpeakFieldFilter.captureScript
        case "verify": body = SpeakFieldFilter.verifyScript
        case "insert": body = SpeakFieldFilter.fieldTraits + "\n" + SpeakFieldFilter.completedInsertScript
        case "restore": body = SpeakFieldFilter.fieldTraits + "\n" + SpeakFieldFilter.restoreScript
        case "forget":
            body = "if (window.__argoSpeakTarget?.token === token) { window.__argoSpeakTarget.tracking?.abort(); "
                + "delete window.__argoSpeakTarget; }"
        default: return nil
        }
        guard let data = try? JSONSerialization.data(withJSONObject: ["token": token, "text": text]) else { return nil }
        return "(({token,text}) => {\n" + body + "\n})(" + String(decoding: data, as: UTF8.self) + ")"
    }

    /// The field a "capture" answer names (its JSON): its token and its box in the page's CSS pixels.
    public static func target(_ answer: String) -> (token: String, box: CGRect)? {
        guard let object = try? JSONSerialization.jsonObject(with: Data(answer.utf8)) as? [String: Any],
              let token = object["token"] as? String, !token.isEmpty,
              let x = (object["x"] as? NSNumber)?.doubleValue, let y = (object["y"] as? NSNumber)?.doubleValue,
              let width = (object["width"] as? NSNumber)?.doubleValue,
              let height = (object["height"] as? NSNumber)?.doubleValue,
              [x, y, width, height].allSatisfy(\.isFinite) else { return nil }
        return (token, CGRect(x: x, y: y, width: width, height: height))
    }

    /// The card's size and the panel's around it, with room for its shadow (the Mac's SpeakReadout).
    public static let card = CGSize(width: 440, height: 135)
    public static let panel = CGSize(width: 452, height: 147)

    /// Where the panel goes in a `width` × `height` page for a field at `box` (CSS pixels) at `zoom` (1 for 100%): 8
    /// points below the field, above it when there is no room below, kept 8 points inside the page, as the Mac's
    /// showPanel keeps it on the screen.
    public static func place(box: CGRect, zoom: Double, width: Double, height: Double) -> CGRect {
        let scale = zoom.isFinite && zoom > 0 ? zoom : 1
        let field = CGRect(x: box.minX * scale, y: box.minY * scale, width: box.width * scale, height: box.height * scale)
        var origin = CGPoint(x: field.minX, y: field.maxY + 8)
        let inner = CGRect(x: 8, y: 8, width: max(0, width - 16), height: max(0, height - 16))
        if origin.y + panel.height > inner.maxY { origin.y = field.minY - 8 - panel.height }
        origin.x = max(inner.minX, min(origin.x, inner.maxX - panel.width))
        origin.y = max(inner.minY, min(origin.y, inner.maxY - panel.height))
        return CGRect(origin: origin, size: panel)
    }

    /// The words as Speak types them: tidied on this PC (filler words, a spoken weekday correction, a capital and a
    /// full stop), or as heard in a private window, where the Mac leaves Stronghold's words alone.
    public static func tidied(_ heard: String, isPrivate: Bool) -> String {
        let words = heard.trimmingCharacters(in: .whitespacesAndNewlines)
        return isPrivate ? words : SpeakTidy.localCleanup(words, language: "en")
    }

    /// The words for one of Argo's own fields, after `before` (the character before the caret, "" at the start): a
    /// space first when that isn't a space or a line break, as the Mac's native fields have it.
    public static func piece(_ words: String, before: String) -> String {
        guard let last = before.last, !last.isWhitespace else { return words }
        return " " + words
    }

    /// argo-speak.exe's last line for a recording ({"ok": true, "text": …} or {"ok": false, "error": …}): the words
    /// heard, or the message for why there are none (the Mac's ArgoWhisperModel.ModelError).
    public static func outcome(_ line: String) -> (ok: Bool, text: String) {
        guard let object = try? JSONSerialization.jsonObject(with: Data(line.utf8)) as? [String: Any] else {
            return (false, message("inference"))
        }
        guard object["ok"] as? Bool == true else { return (false, message(object["error"] as? String ?? "")) }
        let words = (object["text"] as? String ?? "").trimmingCharacters(in: .whitespacesAndNewlines)
        guard words.utf8.count <= 32_768 else { return (false, message("inference")) }
        // Whisper writes what it heard in silence as a mark of its own.
        let blanks = ["", "[blank_audio]", "[silence]", "(silence)", "[ silence ]", "(blank audio)"]
        guard !blanks.contains(words.lowercased()) else { return (false, message("noSpeech")) }
        return (true, words)
    }

    /// What Argo says when Speak can't type: `error` is argo-speak.exe's name for it.
    public static func message(_ error: String) -> String {
        switch error {
        case "badModel": return "The English model did not pass verification. Download it again in Settings, Speak."
        case "model", "unavailable": return "Argo Speak needs its English model. Download it in Settings, Speak."
        case "noSpeech": return "No speech was detected. Hold the right Ctrl key and speak again."
        case "badAudio": return "This recording could not be converted for Whisper."
        case "deadline": return "Whisper took too long. Try a shorter recording."
        case "microphone":
            return "Speak could not open the microphone. Check Microphone in Windows Settings, Privacy and security."
        case "cpu": return "Argo Speak needs a processor with AVX2."
        case "helper": return "Argo Speak isn’t part of this build."
        default: return "Whisper could not transcribe this recording."
        }
    }

    /// Settings ▸ Speak: one row for the English model, by its state ("missing", "ready", "bad", "downloading",
    /// "failed"); `progress` is the download's share (0 to 1), `error` why the last download failed.
    public static func rows(model: String, progress: Double, error: String) -> [SettingsPage.Row] {
        let guide = "Click in a text field, then hold the right Ctrl key while you speak. Release it to insert your words. "
            + "Ctrl+Shift+Space starts or stops hands-free, and Esc cancels. Whisper Tiny English transcribes on "
            + "release, up to \(maximumMinutes) minutes for each recording, entirely on this PC."
        let row: (key: String, detail: String, button: String)
        switch model {
        case "ready":
            row = ("speakRemove", guide, "Remove model")
        case "downloading":
            let percent = Int((min(1, max(0, progress.isFinite ? progress : 0)) * 100).rounded(.down))
            row = ("speakCancel", "Downloading the verified English model, \(percent)%.", "Cancel download")
        case "bad":
            row = ("speakDownload", message("badModel") + " " + guide, "Download again (78 MB)")
        case "failed":
            let why = error.isEmpty ? "" : " (\(error))"
            row = ("speakDownload", "The English model couldn’t be downloaded\(why). " + guide, "Try again (78 MB)")
        default:
            row = ("speakDownload", "Speak needs its English model, downloaded once from Hugging Face and checked on this "
                + "PC. " + guide, "Download model (78 MB)")
        }
        return [SettingsPage.Row(section: "Speak", key: row.key, kind: .button, value: "", label: "Argo Speak",
                                 detail: row.detail, options: [("", row.button)])]
    }

    /// The Mac's limit: five minutes for each recording.
    public static let maximumMinutes = 5

    /// The capsule's own page (the Mac's SpeakReadout): a dark card with the words as heard, a clock, Cancel and the
    /// round Stop and Dictate again button. Its script reports its buttons as console lines starting with `mark`
    /// ("primary", "cancel", "restore") and takes argoSpeak.show(state, words, canCancel, canRestore) and
    /// argoSpeak.level(0…1).
    public static func page(mark: String) -> String {
        let safeMark = mark.filter { $0.isLetter || $0.isNumber }
        let w = Int(card.width), h = Int(card.height)
        return """
            <!doctype html><html><head><meta charset="utf-8"><title>Argo Speak</title><style>
            html,body{margin:0;width:\(Int(panel.width))px;height:\(Int(panel.height))px;overflow:hidden;background:transparent;
              font-family:'Segoe UI Variable Text','Segoe UI',system-ui,sans-serif;user-select:none;cursor:default}
            #card{position:absolute;left:6px;top:4px;width:\(w)px;height:\(h)px;border-radius:16px;background:#1E1E1E;
              box-shadow:0 2px 6px rgba(0,0,0,.28),inset 0 0 0 .8px rgba(255,255,255,.067);overflow:hidden}
            #waves{position:absolute;left:0;top:0;width:\(w)px;height:\(h)px;pointer-events:none}
            #words{position:absolute;left:18px;right:150px;top:15px;bottom:52px;color:#EDEDED;font-size:15px;line-height:20px;
              overflow:hidden;display:flex;flex-direction:column;justify-content:flex-end;white-space:pre-wrap;word-wrap:break-word}
            #words.wait{color:#B8B8B8;justify-content:flex-start}
            #clock{position:absolute;right:18px;top:16px;color:#C2C2C2;font-size:11px;font-variant-numeric:tabular-nums;
              display:flex;align-items:center;gap:5px}
            #clock:before{content:"";width:6px;height:6px;border-radius:3px;background:#fff}
            button{font:inherit;border:0;padding:0;background:none;cursor:default}
            button:focus-visible{outline:2px solid #3C6E9F;outline-offset:2px}
            #cancel{position:absolute;right:13px;top:37px;min-width:68px;height:28px;color:#CCCCCC;font-size:11px;font-weight:600;
              border-radius:6px}
            #cancel span{font:10px Consolas,monospace;margin-left:4px;font-weight:400}
            #cancel:hover{background:rgba(255,255,255,.08)}
            #restore{position:absolute;left:18px;bottom:18px;color:#D6D6D6;font-size:11px;font-weight:600;border-radius:6px;padding:2px 4px;margin-left:-4px}
            #restore:hover{background:rgba(255,255,255,.08)}
            #go{position:absolute;right:14px;bottom:19px;width:41px;height:41px;border-radius:21px;background:#313131;
              box-shadow:inset 0 0 0 .75px rgba(255,255,255,.065);color:#EDEDED;display:flex;align-items:center;justify-content:center}
            #go:disabled{opacity:.7}
            #go .stop{width:9px;height:9px;border-radius:2px;background:#F0F0F0}
            #go .dots{display:flex;gap:2px}#go .dots i{width:3px;height:3px;border-radius:2px;background:#BFBFBF}
            #go .mic{font:16px 'Segoe Fluent Icons','Segoe MDL2 Assets'}
            [hidden]{display:none!important}
            @media (prefers-contrast:more){#words.wait,#clock,#cancel{color:#F5F5F5}#card{box-shadow:inset 0 0 0 .8px rgba(255,255,255,.42)}}
            </style></head><body>
            <div id="card" role="group" aria-label="Argo Speak">
            <canvas id="waves" width="\(w * 2)" height="\(h * 2)" aria-hidden="true"></canvas>
            <div id="words" class="wait" aria-live="polite">Preparing dictation…</div>
            <div id="clock" hidden aria-label="Recorded duration">0:00</div>
            <button id="cancel" hidden aria-label="Cancel dictation" title="Cancel dictation (Esc)">Cancel<span>esc</span></button>
            <button id="restore" hidden title="Restores the words as recognized before cleanup">Use original</button>
            <button id="go" disabled aria-label="Preparing dictation"></button>
            </div>
            <script>
            const M = '\(safeMark)';
            const say = t => console.log(M + ' ' + t);
            const $ = id => document.getElementById(id);
            const still = matchMedia('(prefers-reduced-motion: reduce)');
            const holder = {idle:'Preparing dictation…', listening:'Listening…', thinking:'Transcribing on this PC…',
                            complete:'Dictation complete'};
            const labels = {idle:'Preparing dictation', listening:'Stop and insert text', thinking:'Finishing dictation',
                            complete:'Dictate again'};
            let state = 'idle', started = 0, timer = 0, samples = new Array(24).fill(0), peak = 0, drawn = 0;
            function clock() {
              const s = Math.max(0, Math.floor((Date.now() - started) / 1000));
              $('clock').textContent = Math.floor(s / 60) + ':' + String(s % 60).padStart(2, '0');
            }
            function draw() {
              const c = $('waves'), g = c.getContext('2d');
              g.clearRect(0, 0, c.width, c.height);
              if (state !== 'listening' || still.matches) return;
              const n = samples.length, left = 36, right = 36 + 22 * 14, mid = c.height - 70;
              for (let i = 0; i < n; i++) {
                const v = samples[i], x = left + (right - left) * i / (n - 1), r = 3 + v * 26;
                g.fillStyle = `rgba(255,255,255,${0.12 + v * 0.55})`;
                g.beginPath(); g.roundRect(x - 3, mid - r, 6, r * 2, 3); g.fill();
              }
            }
            setInterval(() => {
              if (state !== 'listening') return;
              samples = samples.slice(1).concat([peak]); peak = 0; draw();
            }, 1000 / 18);
            window.argoSpeak = {
              show(next, words, canCancel, canRestore) {
                if (next === 'listening' && state !== 'listening') {
                  started = Date.now(); clock(); clearInterval(timer); timer = setInterval(clock, 1000);
                  samples = samples.map(() => 0);
                }
                if (next !== 'listening') clearInterval(timer);
                state = next;
                const text = (words || '').slice(-360), has = /\\S/.test(text);
                $('words').textContent = has ? text : holder[next];
                $('words').classList.toggle('wait', !has);
                $('clock').hidden = !(next === 'listening' || next === 'thinking');
                if (next === 'thinking') $('clock').textContent = 'Finishing';
                $('cancel').hidden = next === 'complete' || !canCancel;
                $('restore').hidden = !(next === 'complete' && canRestore);
                const go = $('go');
                go.disabled = !(next === 'listening' || next === 'complete');
                go.setAttribute('aria-label', labels[next]);
                go.title = labels[next];
                go.innerHTML = next === 'listening' ? '<i class="stop"></i>'
                  : next === 'thinking' ? '<span class="dots"><i></i><i></i><i></i></span>'
                  : '<span class="mic">&#xE720;</span>';
                draw();
              },
              level(v) { if (isFinite(v)) peak = Math.max(peak, Math.min(1, Math.max(0, v))); }
            };
            $('go').addEventListener('click', () => say('primary'));
            $('cancel').addEventListener('click', () => say('cancel'));
            $('restore').addEventListener('click', () => say('restore'));
            document.addEventListener('keydown', e => { if (e.key === 'Escape') { e.preventDefault(); say('cancel'); } });
            argoSpeak.show('idle', '', true, false);
            </script></body></html>
            """
    }

    /// The call that shows `state` with `words` on the capsule's page.
    public static func show(state: String, words: String, canCancel: Bool, canRestore: Bool) -> String {
        let data = (try? JSONSerialization.data(withJSONObject: [state, words], options: [.fragmentsAllowed]))
            .map { String(decoding: $0, as: UTF8.self) } ?? "[\"idle\",\"\"]"
        return "argoSpeak.show(...\(data), \(canCancel), \(canRestore))"
    }

    static func rect(_ r: CGRect) -> String {
        [r.minX, r.minY, r.width, r.height].map { String(format: "%.2f", Double($0)) }.joined(separator: "\t")
    }
}

/// Speak (ABI 82): the key machine's next state and action after `input` from `state`, "state\taction"; "" when either
/// is unknown.
@_cdecl("argo_core_speak_key")
public func argo_core_speak_key(_ state: UnsafePointer<CChar>?, _ input: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    guard let next = WindowsSpeak.handle(state: string(state), input: string(input)) else { return returned("") }
    return returned(next.state + "\t" + next.action)
}

/// Speak (ABI 82): how long the key stays down alone before listening starts, in milliseconds.
@_cdecl("argo_core_speak_hold_delay")
public func argo_core_speak_hold_delay() -> Int32 { Int32(WindowsSpeak.holdDelayMilliseconds) }

/// Speak (ABI 82): 1 when Speak types into fields of the page at `url`.
@_cdecl("argo_core_speak_allows")
public func argo_core_speak_allows(_ url: UnsafePointer<CChar>?) -> Int32 {
    WindowsSpeak.allows(url: string(url)) ? 1 : 0
}

/// Speak (ABI 82): the script of `kind` for Argo's isolated world, with `token` and `text` as data; "" for another kind.
@_cdecl("argo_core_speak_script")
public func argo_core_speak_script(_ kind: UnsafePointer<CChar>?, _ token: UnsafePointer<CChar>?,
                                   _ text: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(WindowsSpeak.script(string(kind), token: string(token), text: string(text)) ?? "")
}

/// Speak (ABI 82): for a "capture" answer (JSON) and the page's zoom and size, "token\tx\ty\tw\th" with the panel's
/// place in the page; "" when no field was captured.
@_cdecl("argo_core_speak_target")
public func argo_core_speak_target(_ answer: UnsafePointer<CChar>?, _ zoom: Double, _ width: Double,
                                   _ height: Double) -> UnsafeMutablePointer<CChar> {
    guard let target = WindowsSpeak.target(string(answer)) else { return returned("") }
    let place = WindowsSpeak.place(box: target.box, zoom: zoom, width: width, height: height)
    return returned(target.token + "\t" + WindowsSpeak.rect(place))
}

/// Speak (ABI 82): the words to type for what was heard (`isPrivate`: an incognito or Stronghold window).
@_cdecl("argo_core_speak_tidy")
public func argo_core_speak_tidy(_ heard: UnsafePointer<CChar>?, _ isPrivate: Int32) -> UnsafeMutablePointer<CChar> {
    returned(WindowsSpeak.tidied(string(heard), isPrivate: isPrivate != 0))
}

/// Speak (ABI 82): the words for one of Argo's own fields after the character `before` the caret.
@_cdecl("argo_core_speak_piece")
public func argo_core_speak_piece(_ words: UnsafePointer<CChar>?, _ before: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(WindowsSpeak.piece(string(words), before: string(before)))
}

/// Speak (ABI 82): argo-speak.exe's last line, "1\twords" or "0\tmessage".
@_cdecl("argo_core_speak_outcome")
public func argo_core_speak_outcome(_ line: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let outcome = WindowsSpeak.outcome(string(line))
    return returned((outcome.ok ? "1\t" : "0\t") + outcome.text)
}

/// Speak (ABI 82): the message for argo-speak.exe's `error`.
@_cdecl("argo_core_speak_message")
public func argo_core_speak_message(_ error: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(WindowsSpeak.message(string(error)))
}

/// Speak (ABI 82): Settings ▸ Speak's rows for the model's state, as SettingsPage.lines does them.
@_cdecl("argo_core_speak_settings_rows")
public func argo_core_speak_settings_rows(_ model: UnsafePointer<CChar>?, _ progress: Double,
                                          _ error: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(WindowsSpeak.rows(model: string(model), progress: progress, error: string(error)).map { r in
        [r.section, r.key, r.kind.rawValue, r.value, r.label, r.detail,
         r.options.map { "\($0.0)=\($0.1)" }.joined(separator: "|")].joined(separator: "\t")
    }.joined(separator: "\n"))
}

/// Speak (ABI 82): the capsule's page; its console lines start with `mark`.
@_cdecl("argo_core_speak_page")
public func argo_core_speak_page(_ mark: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(WindowsSpeak.page(mark: string(mark)))
}

/// Speak (ABI 82): the call that shows `state` with `words` on the capsule's page.
@_cdecl("argo_core_speak_show")
public func argo_core_speak_show(_ state: UnsafePointer<CChar>?, _ words: UnsafePointer<CChar>?, _ canCancel: Int32,
                                 _ canRestore: Int32) -> UnsafeMutablePointer<CChar> {
    returned(WindowsSpeak.show(state: string(state), words: string(words), canCancel: canCancel != 0,
                               canRestore: canRestore != 0))
}
