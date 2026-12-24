import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// Argo Proof: where it runs, the sites it checks by itself, what a page's message may ask, the engine's call, the
/// answer the page gets, the words learned and the commands.
struct ProofTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    func object(_ text: String) -> [String: Any] {
        (try? JSONSerialization.jsonObject(with: Data(text.utf8)) as? [String: Any]) ?? [:]
    }

    @Test func onlyWebsitesOutsidePrivateWindows() {
        #expect(argo_core_proof_allows("https://mail.example.com/compose", 0) == 1)
        #expect(argo_core_proof_allows("http://127.0.0.1:8080/draft", 0) == 1)
        #expect(argo_core_proof_allows("https://example.com/", 1) == 0)
        #expect(argo_core_proof_allows("data:text/html,<textarea>", 0) == 0)
        #expect(argo_core_proof_allows("file:///C:/draft.html", 0) == 0)
        #expect(argo_core_proof_allows("argo-proof://offline/index.html", 0) == 0)
        #expect(argo_core_proof_allows(nil, 0) == 0)
    }

    @Test func onUntilTurnedOffAndKeepsEveryOtherSetting() throws {
        #expect(argo_core_proof_on(nil) == 1)
        #expect(argo_core_proof_on("{}") == 1)
        let off = try #require(Proof.turned(false, settings: #"{"httpsOnly": false}"#))
        #expect(object(off)["argoProofOff"] as? Bool == true)
        #expect(object(off)["httpsOnly"] as? Bool == false)
        #expect(argo_core_proof_on(off) == 0)
        let on = try #require(Proof.turned(true, settings: off))
        #expect(object(on)["argoProofOff"] == nil)
        #expect(argo_core_proof_on(on) == 1)
    }

    @Test func aSiteTurnedOnIsCheckedByItselfWhileProofIsOn() throws {
        #expect(argo_core_proof_automatic(nil, "https://example.com/") == 0)
        let one = try #require(Proof.toggledSite(page: "https://Docs.Example.com/d/1", settings: #"{"lookout": true}"#))
        #expect(object(one)["proofSites"] as? [String] == ["docs.example.com"])
        #expect(object(one)["lookout"] as? Bool == true)
        #expect(argo_core_proof_automatic(one, "https://docs.example.com/other") == 1)
        #expect(argo_core_proof_automatic(one, "http://docs.example.com/") == 1)
        #expect(argo_core_proof_automatic(one, "https://example.com/") == 0)
        // Settings ▸ Argo Proof off stops it everywhere.
        let off = try #require(Proof.turned(false, settings: one))
        #expect(argo_core_proof_automatic(off, "https://docs.example.com/") == 0)
        // The same page again takes the site out, and the key goes with the last site.
        let none = try #require(Proof.toggledSite(page: "https://docs.example.com/", settings: one))
        #expect(object(none)["proofSites"] == nil)
        #expect(Proof.toggledSite(page: "about:blank", settings: nil) == nil)
    }

    @Test func theSettingsPageHasTheSwitchAndTheBarTurnsSitesOn() throws {
        let row = try #require(SettingsPage.rows(nil).first { $0.key == "argoProof" })
        #expect(row.section == "Argo Proof")
        #expect(row.value == "1")
        #expect(row.kind == .toggle)
        let off = try #require(SettingsPage.setting("argoProof", to: "0", in: nil))
        #expect(SettingsPage.rows(off).first { $0.key == "argoProof" }?.value == "0")
        #expect(SettingsPage.setting("argoProof", to: "maybe", in: nil) == nil)
        let site = try #require(SettingsPage.setting("proofSite", to: "https://example.com/", in: nil))
        #expect(argo_core_proof_automatic(site, "https://example.com/a") == 1)
        // After the earlier rows, which keep their places (the website checks count Tabs to them).
        #expect(SettingsPage.rows(nil).contains { $0.key == "argoProof" })
    }

    @Test func thePageScriptGivesEachMacFileTheBridgesChrome() {
        let script = take(argo_core_proof_page_script("/*bridge*/", "/*editor*/", "/*rewrite*/"))
        #expect(script == "/*bridge*/\n((chrome) => {\n/*editor*/\n})(argoProofChrome);\n((chrome) => {\n/*rewrite*/\n})(argoProofChrome);\n")
        #expect(take(argo_core_proof_page_script("/*bridge*/", nil, "/*rewrite*/")) == "")
        #expect(take(argo_core_proof_page_script("", "/*editor*/", "/*rewrite*/")) == "")
    }

    @Test func aParagraphBecomesTheEnginesCall() {
        let line = take(argo_core_proof_request(#"{"id":3,"message":{"type":"lint","text":"This is an test.\n\tTab \"quoted\"","language":"en-GB"}}"#))
        let parts = line.split(separator: "\t", maxSplits: 2).map(String.init)
        #expect(parts.count == 3)
        #expect(parts[0] == "lint")
        #expect(parts[1] == "3")
        #expect(parts[2] == #"ArgoProofEngine.check("This is an test.\n\tTab \"quoted\"", "argo-proof:\/\/offline\/engine.wasm", "en-GB")"#)
        // One line, whatever the paragraph holds.
        #expect(!parts[2].contains("\n") && !parts[2].contains("\u{2028}"))
        #expect(Proof.engineExpression(text: "a\u{2028}b", language: "en").contains("a\\u2028b"))
        // Without a language, the Mac's default.
        #expect(Proof.request(#"{"id":1,"message":{"type":"lint","text":"x"}}"#) == .lint(id: 1, text: "x", language: "en-US"))
    }

    @Test func onlyWhatTheMacsWorkerTakesIsAsked() {
        let long = String(repeating: "a", count: 8193)
        #expect(take(argo_core_proof_request(#"{"id":1,"message":{"type":"lint","text":"\#(long)"}}"#)) == "")
        #expect(Proof.request(#"{"id":1,"message":{"type":"lint","text":"\#(String(repeating: "a", count: 8192))"}}"#) != nil)
        #expect(take(argo_core_proof_request(#"{"id":1,"message":{"type":"start","mode":"check"}}"#)) == "")
        #expect(take(argo_core_proof_request(#"{"id":0,"message":{"type":"lint","text":"x"}}"#)) == "")
        #expect(take(argo_core_proof_request(#"{"message":{"type":"lint","text":"x"}}"#)) == "")
        #expect(take(argo_core_proof_request("not json")) == "")
        #expect(take(argo_core_proof_request(nil)) == "")
        #expect(take(argo_core_proof_request(#"{"id":2,"message":{"type":"learn","word":"Argonaut"}}"#)) == "learn\t2\tArgonaut")
        #expect(take(argo_core_proof_request(#"{"id":2,"message":{"type":"learn","word":"two words"}}"#)) == "")
        #expect(take(argo_core_proof_request(#"{"id":2,"message":{"type":"learn","word":"x"}}"#)) == "")
    }

    @Test func wordsAreTheMacsWords() {
        #expect(Proof.isWord("Argonaut"))
        #expect(Proof.isWord("don’t"))
        #expect(Proof.isWord("café"))
        #expect(Proof.isWord("well-known"))
        #expect(!Proof.isWord("a"))
        #expect(!Proof.isWord("1password"))
        #expect(!Proof.isWord("two words"))
        #expect(!Proof.isWord(String(repeating: "a", count: 49)))
        #expect(Proof.key("Café") == Proof.key("cafe\u{301}"))
    }

    @Test func aLearnedWordIsKeptOnceInLowerCase() throws {
        let one = try #require(Proof.learned("Argonaut", file: nil))
        #expect(object(one)["words"] as? [String] == ["argonaut"])
        let two = try #require(Proof.learned("ARGONAUT", file: one))
        #expect(object(two)["words"] as? [String] == ["argonaut"])
        #expect(take(argo_core_proof_learned("Hellenic", two)).contains("hellenic"))
        #expect(take(argo_core_proof_learned("no way", two)) == "")
        #expect(Proof.words(#"{"words":["Argonaut","not a word"]}"#) == ["argonaut"])
    }

    let engine = #"[{"start":8,"end":10,"text":"an","kind":"grammar","detail":"Incorrect indefinite article.","suggestions":["a"]},{"start":20,"end":29,"text":"should of","kind":"grammar","detail":"Use `have` rather than `of` here.","suggestions":["should have"]}]"#
    let paragraph = #"{"id":7,"message":{"type":"lint","text":"This is an test. We should of checked.","language":"en-US"}}"#

    @Test func thePageGetsTheEnginesSuggestionsChecked() throws {
        let answer = take(argo_core_proof_reply(paragraph, engine, nil, 0))
        let lines = answer.split(separator: "\n", maxSplits: 1).map(String.init)
        #expect(lines[0] == "2 suggestions, first an → a")
        #expect(lines[1].hasPrefix("argoProofBridge.answer(7, {\"issues\":["))
        let reply = Proof.reply(text: "This is an test. We should of checked.", answer: engine, words: [])
        let issues = try #require(reply["issues"] as? [[String: Any]])
        #expect(issues.count == 2)
        #expect(issues[1]["suggestions"] as? [String] == ["should have"])
    }

    @Test func suggestionsThatDontMatchTheParagraphAreDropped() throws {
        // Offsets are the page's (UTF-16): an emoji before the word moves it by two.
        let text = "🙂 recieve it"
        let good = #"[{"start":3,"end":10,"text":"recieve","kind":"spelling","detail":"Did you mean receive?","suggestions":["receive","relieve","x","y","z"]}]"#
        let issues = try #require(Proof.reply(text: text, answer: good, words: [])["issues"] as? [[String: Any]])
        #expect(issues.count == 1)
        #expect(issues[0]["kind"] as? String == "spelling")
        #expect((issues[0]["suggestions"] as? [String])?.count == 4)
        for bad in [#"[{"start":2,"end":9,"text":"recieve","detail":"d","suggestions":["a"]}]"#,
                    #"[{"start":3,"end":99,"text":"recieve","detail":"d","suggestions":["a"]}]"#,
                    #"[{"start":3,"end":10,"text":"recieve","detail":"d","suggestions":[]}]"#,
                    #"[{"start":3,"end":10,"text":"recieve","suggestions":["a"]}]"#] {
            #expect((Proof.reply(text: text, answer: bad, words: [])["issues"] as? [[String: Any]])?.isEmpty == true)
        }
        let many = "[" + Array(repeating: #"{"start":0,"end":1,"text":"a","detail":"d","suggestions":["b"]}"#, count: 30)
            .joined(separator: ",") + "]"
        #expect((Proof.reply(text: "ab", answer: many, words: [])["issues"] as? [[String: Any]])?.count == 24)
    }

    @Test func aLearnedWordIsNoLongerSuggested() throws {
        let text = "Argonauts sail."
        let answer = #"[{"start":0,"end":9,"text":"Argonauts","kind":"spelling","detail":"d","suggestions":["Argonaut"]}]"#
        let words = try #require(Proof.learned("argonauts", file: nil))
        let issues = try #require(Proof.reply(text: text, answer: answer, words: Proof.words(words))["issues"] as? [[String: Any]])
        #expect(issues.isEmpty)
        #expect(take(argo_core_proof_reply(#"{"id":1,"message":{"type":"lint","text":"Argonauts sail."}}"#, answer, words, 0))
            .hasPrefix("no suggestions\n"))
    }

    @Test func aFailedEngineAStaleParagraphAndALearnAnswerToo() {
        #expect(take(argo_core_proof_reply(paragraph, nil, nil, 0))
            == "unavailable\nargoProofBridge.answer(7, {\"error\":\"The local grammar engine is unavailable.\"})")
        #expect(take(argo_core_proof_reply(paragraph, engine, nil, 1)) == "stale\nargoProofBridge.answer(7, {\"stale\":true})")
        let learn = #"{"id":4,"message":{"type":"learn","word":"Argonaut"}}"#
        #expect(take(argo_core_proof_reply(learn, nil, nil, 2)) == "learned a word\nargoProofBridge.answer(4, {\"saved\":true})")
        #expect(take(argo_core_proof_reply(learn, nil, nil, 3)) == "a word wasn't saved\nargoProofBridge.answer(4, {\"saved\":false})")
        #expect(take(argo_core_proof_reply("{}", engine, nil, 0)) == "")
    }

    @Test func commandsAreTheMacWorkersAndOnlyThose() {
        #expect(take(argo_core_proof_command("focusProof")) == #"argoProofBridge.command("focusProof")"#)
        #expect(take(argo_core_proof_command("rewriteSelection")) == #"argoProofBridge.command("rewriteSelection")"#)
        #expect(take(argo_core_proof_command("endProof")) == #"argoProofBridge.command("endProof")"#)
        #expect(take(argo_core_proof_command("alert(1)")) == "")
        #expect(take(argo_core_proof_command(nil)) == "")
    }

    @Test func aNoticeOnlyWhenThereIsSomethingToSay() {
        #expect(take(argo_core_proof_notice("focusProof", #"{"message":"Checking this paragraph."}"#)) == "")
        #expect(take(argo_core_proof_notice("focusProof", #"{"message":"Click into a draft to check it."}"#)) == "Click into a draft to check it")
        #expect(take(argo_core_proof_notice("rewriteSelection", #"{"message":"Review the selected text on the page.","opened":true}"#)) == "")
        #expect(take(argo_core_proof_notice("rewriteSelection", #"{"message":"Select editable text in a draft first.","opened":false}"#))
            == "Select editable text in a draft first")
        #expect(take(argo_core_proof_notice("focusProof", nil)) == "Argo Proof is unavailable on this page")
        #expect(take(argo_core_proof_notice("endProof", nil)) == "")
    }

    @Test func theBarHasProofsCommands() {
        let ids = CommandBar.commands.map(\.id)
        for id in ["proofCheck", "proofRewrite", "proofSite", "proofSettings"] { #expect(ids.contains(id)) }
        for c in CommandBar.commands where c.id.hasPrefix("proof") { #expect(!c.name.lowercased().contains("argo")) }
    }
}
