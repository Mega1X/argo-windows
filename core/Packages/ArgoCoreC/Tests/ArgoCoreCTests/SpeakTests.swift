import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// Argo Speak: the key machine, the fields it types into, the capsule's place, the words and argo-speak.exe's answers.
struct SpeakTests {
    @Test func aHoldStartsOnlyWhenTheKeyStaysDownAlone() {
        #expect(WindowsSpeak.handle(state: "idle", input: "holdKeyDown")! == ("waiting", "wait"))
        #expect(WindowsSpeak.handle(state: "waiting", input: "otherKeyDown")! == ("idle", ""))
        #expect(WindowsSpeak.handle(state: "waiting", input: "holdKeyUp")! == ("idle", ""))
        #expect(WindowsSpeak.handle(state: "waiting", input: "waitEnded")! == ("holding", "start"))
        #expect(WindowsSpeak.handle(state: "holding", input: "otherKeyDown")! == ("holding", ""))
        #expect(WindowsSpeak.handle(state: "holding", input: "holdKeyUp")! == ("idle", "finish"))
        #expect(WindowsSpeak.handle(state: "holding", input: "escape")! == ("idle", "cancel"))
        #expect(WindowsSpeak.handle(state: "idle", input: "toggleKey")! == ("toggled", "start"))
        #expect(WindowsSpeak.handle(state: "toggled", input: "holdKeyUp")! == ("toggled", ""))
        #expect(WindowsSpeak.handle(state: "toggled", input: "toggleKey")! == ("idle", "finish"))
        #expect(WindowsSpeak.handle(state: "toggled", input: "escape")! == ("idle", "cancel"))
        #expect(WindowsSpeak.handle(state: "idle", input: "escape")! == ("idle", ""))
        #expect(WindowsSpeak.handle(state: "nowhere", input: "escape") == nil)
        #expect(WindowsSpeak.handle(state: "idle", input: "space") == nil)
        #expect(WindowsSpeak.holdDelayMilliseconds == 300)
    }

    @Test func websitesAndFilesOnlyNeverArgosOwnPages() {
        #expect(WindowsSpeak.allows(url: "https://example.com/form"))
        #expect(WindowsSpeak.allows(url: "http://127.0.0.1:8080/"))
        #expect(WindowsSpeak.allows(url: "file:///C:/notes.html"))
        #expect(!WindowsSpeak.allows(url: "data:text/html,<textarea>"))
        #expect(!WindowsSpeak.allows(url: "argo://settings"))
        #expect(!WindowsSpeak.allows(url: ""))
    }

    @Test func scriptsAreTheMacsWithTheWordsAsData() throws {
        let insert = try #require(WindowsSpeak.script("insert", token: "t1", text: "a\"b</script>`${x}`"))
        #expect(insert.hasPrefix("(({token,text}) => {\n"))
        #expect(insert.contains(SpeakFieldFilter.completedInsertScript))
        #expect(insert.contains("function speakTraits(el)"))
        // The words go in as JSON, so nothing they say runs.
        let data = try #require(insert.components(separatedBy: "\n})(").last?.dropLast())
        let args = try #require(try JSONSerialization.jsonObject(with: Data(data.utf8)) as? [String: String])
        #expect(args == ["token": "t1", "text": "a\"b</script>`${x}`"])
        #expect(try #require(WindowsSpeak.script("capture", token: "", text: "")).contains(SpeakFieldFilter.captureScript))
        let again = try #require(WindowsSpeak.script("recapture", token: "t1", text: ""))
        #expect(again.contains(SpeakFieldFilter.verifyScript) && again.contains(SpeakFieldFilter.captureScript))
        #expect(try #require(WindowsSpeak.script("restore", token: "t1", text: "um hi")).contains(SpeakFieldFilter.restoreScript))
        #expect(try #require(WindowsSpeak.script("forget", token: "t1", text: "")).contains("delete window.__argoSpeakTarget"))
        #expect(WindowsSpeak.script("eval", token: "", text: "") == nil)
    }

    @Test func passwordsAndCodesAreNeverTargets() {
        // The page's own script refuses them; the same rule as ArgoCore's.
        #expect(SpeakFieldFilter.focusedFieldScript.contains("type === 'password'"))
        #expect(SpeakFieldFilter.focusedFieldScript.contains("one-time-code"))
        #expect(!SpeakFieldFilter.allows(tag: "input", type: "password", autocomplete: "", editable: false, readOnly: false))
    }

    @Test func theCapsuleGoesBelowTheFieldOrAboveItInsideThePage() {
        let box = CGRect(x: 100, y: 50, width: 300, height: 30)
        #expect(WindowsSpeak.target(#"{"token":"t","x":100,"y":50,"width":300,"height":30}"#)! == ("t", box))
        #expect(WindowsSpeak.target("null") == nil)
        #expect(WindowsSpeak.target(#"{"token":"","x":1,"y":1,"width":1,"height":1}"#) == nil)
        // Below, 8 points under the field.
        #expect(WindowsSpeak.place(box: box, zoom: 1, width: 1000, height: 700) == CGRect(x: 100, y: 88, width: 440, height: 135))
        // Zoomed to 150%, in the page's points.
        #expect(WindowsSpeak.place(box: box, zoom: 1.5, width: 1000, height: 700) == CGRect(x: 150, y: 128, width: 440, height: 135))
        // No room below: above it.
        let low = CGRect(x: 100, y: 600, width: 300, height: 30)
        #expect(WindowsSpeak.place(box: low, zoom: 1, width: 1000, height: 700) == CGRect(x: 100, y: 457, width: 440, height: 135))
        // Kept inside on the right and at the top.
        let wide = CGRect(x: 900, y: 20, width: 80, height: 600)
        #expect(WindowsSpeak.place(box: wide, zoom: 1, width: 1000, height: 700) == CGRect(x: 552, y: 8, width: 440, height: 135))
    }

    @Test func wordsAreTidiedOnThisPCExceptInPrivateWindows() {
        #expect(WindowsSpeak.tidied("um meet on Friday—actually Thursday ", isPrivate: false) == "Meet on Thursday.")
        #expect(WindowsSpeak.tidied(" um meet on Friday ", isPrivate: true) == "um meet on Friday")
        #expect(WindowsSpeak.piece("Hello.", before: "x") == " Hello.")
        #expect(WindowsSpeak.piece("Hello.", before: " ") == "Hello.")
        #expect(WindowsSpeak.piece("Hello.", before: "") == "Hello.")
    }

    @Test func helperAnswersBecomeWordsOrTheMacsMessages() {
        #expect(WindowsSpeak.outcome(#"{"ok":true,"text":"  The quick brown fox. "}"#) == (true, "The quick brown fox."))
        #expect(WindowsSpeak.outcome(#"{"ok":true,"text":" [BLANK_AUDIO]"}"#) == (false, WindowsSpeak.message("noSpeech")))
        #expect(WindowsSpeak.outcome(#"{"ok":false,"error":"microphone"}"#).text.contains("microphone"))
        #expect(WindowsSpeak.outcome(#"{"ok":false,"error":"model"}"#).text.contains("Download it in Settings"))
        #expect(WindowsSpeak.outcome("") == (false, WindowsSpeak.message("inference")))
        #expect(WindowsSpeak.message("noSpeech").contains("right Ctrl"))
        for error in ["badModel", "model", "noSpeech", "badAudio", "deadline", "microphone", "cpu", "helper", "x"] {
            #expect(!WindowsSpeak.message(error).contains("!"))
        }
    }

    @Test func settingsOffersTheModelByItsState() {
        #expect(WindowsSpeak.rows(model: "missing", progress: 0, error: "").map(\.key) == ["speakDownload"])
        #expect(WindowsSpeak.rows(model: "missing", progress: 0, error: "")[0].options[0].1 == "Download model (78 MB)")
        #expect(WindowsSpeak.rows(model: "ready", progress: 0, error: "").map(\.key) == ["speakRemove"])
        let downloading = WindowsSpeak.rows(model: "downloading", progress: 0.426, error: "")[0]
        #expect(downloading.key == "speakCancel" && downloading.detail.contains("42%"))
        #expect(WindowsSpeak.rows(model: "failed", progress: 0, error: "HTTP 404")[0].detail.contains("(HTTP 404)"))
        #expect(WindowsSpeak.rows(model: "bad", progress: 0, error: "")[0].key == "speakDownload")
        let lines = String(cString: argo_core_speak_settings_rows("ready", 0, ""))
        #expect(lines.hasPrefix("Speak\tspeakRemove\tbutton\t\tArgo Speak\t"))
    }

    @Test func theCapsulePageReportsItsButtonsWithItsMark() {
        let page = WindowsSpeak.page(mark: "argospeak1-x")
        #expect(page.contains("const M = 'argospeak1x'"))
        #expect(page.contains("window.argoSpeak"))
        #expect(page.contains("prefers-reduced-motion"))
        #expect(WindowsSpeak.show(state: "complete", words: "It's \"done\"", canCancel: false, canRestore: true)
            == #"argoSpeak.show(...["complete","It's \"done\""], false, true)"#)
    }

    @Test func theCFunctionsAnswerAsTheShellReadsThem() {
        #expect(String(cString: argo_core_speak_key("idle", "holdKeyDown")) == "waiting\twait")
        #expect(String(cString: argo_core_speak_key("idle", "nothing")) == "")
        #expect(String(cString: argo_core_speak_target(#"{"token":"t","x":100,"y":50,"width":300,"height":30}"#, 1, 1000, 700))
            == "t\t100.00\t88.00\t440.00\t135.00")
        #expect(String(cString: argo_core_speak_outcome(#"{"ok":true,"text":"hi"}"#)) == "1\thi")
        #expect(String(cString: argo_core_speak_tidy("um hello", 0)) == "Hello.")
        #expect(argo_core_speak_allows("https://example.com/") == 1)
    }
}

extension SpeakTests {
    @Test func theBarOpensTheGuide() {
        #expect(CommandBar.commands.contains { $0.id == "argoSpeakGuide" && $0.name == "Open Speak Guide" })
    }
}
