@testable import ArgoCoreC
import Foundation
import Testing

/// Argo Proof's writing desk and Type or speak an instruction: their pages from the Mac's files, what the desk may
/// ask, and that only a style leaves the instruction window.
struct ProofDeskTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    /// resources/proof's own files, which the shell reads beside argo.exe.
    func file(_ name: String) throws -> String {
        var folder = URL(fileURLWithPath: #filePath)
        for _ in 0..<6 { folder.deleteLastPathComponent() }
        return try String(contentsOf: folder.appendingPathComponent("resources/proof/" + name), encoding: .utf8)
    }

    @Test func theDeskIsTheMacsPageInOneAddress() throws {
        let page = take(argo_core_proof_desk(try file("desk.html"), try file("desk.css"), try file("desk.js"), try file("bridge.js")))
        #expect(page.contains("<h1>Writing desk</h1>"))
        #expect(page.contains("Check an English draft on this PC."))
        #expect(!page.contains("this Mac"))
        #expect(page.contains("default-src 'none'"))
        #expect(!page.contains("href=\"desk.css\"") && !page.contains("src=\"desk.js\""))
        #expect(page.contains("deskLint") && page.contains("argoProofBridge"))
        #expect(page.components(separatedBy: "</script>").count == 2)
        #expect(take(argo_core_proof_desk(nil, "a", "b", "c")) == "")
        #expect(take(argo_core_proof_desk("<p>another page</p>", "a", "b", "c")) == "")
    }

    @Test func theDeskAsksOnlyForACheck() {
        let lint = #"{"id":3,"message":{"type":"deskLint","text":"This is an test.","language":"en-US"}}"#
        #expect(Proof.request(take(argo_core_proof_desk_message(lint))) == .lint(id: 3, text: "This is an test.", language: "en-US"))
        // A page's own messages aren't the desk's, and the desk's isn't a page's.
        #expect(take(argo_core_proof_desk_message(#"{"id":3,"message":{"type":"learn","word":"Argo"}}"#)) == "")
        #expect(take(argo_core_proof_desk_message(#"{"id":3,"message":{"type":"lint","text":"x"}}"#)) == "")
        #expect(Proof.request(lint) == nil)
        let long = String(repeating: "a", count: 8193)
        #expect(take(argo_core_proof_desk_message("{\"id\":3,\"message\":{\"type\":\"deskLint\",\"text\":\"\(long)\"}}")) == "")
        #expect(take(argo_core_proof_desk_message(nil)) == "")
    }

    @Test func onlyAStyleLeavesTheInstructionWindow() throws {
        #expect(take(argo_core_proof_instruction_script("t-1", "warmer")) == #"argoProofBridge.instructed("t-1", "warmer")"#)
        #expect(take(argo_core_proof_instruction_script("t-1", "make it rhyme")) == "")
        #expect(take(argo_core_proof_instruction_script("", "warmer")) == "")
        // The three styles are the ones the Mac's rules give and its rewriter has.
        let rules = try file("instruction.js"), rewrite = try file("rewrite.js")
        for style in ProofInstruction.styles {
            #expect(rules.contains("[\"\(style)\", /"))
            #expect(rewrite.contains("{id:\"\(style)\""))
        }
    }

    @Test func theEditorHoldsTheSelectionByToken() {
        #expect(take(argo_core_proof_command("instruct")) == "argoProofBridge.instruct()")
        #expect(take(argo_core_proof_instruction_token(#"{"ready":true,"token":"abc"}"#)) == "abc")
        #expect(take(argo_core_proof_instruction_token(#"{"token":"abc"}"#)) == "")
        #expect(take(argo_core_proof_instruction_token(#"{"error":"Select text"}"#)) == "")
        #expect(take(argo_core_proof_notice("instruct", #"{"ready":true,"token":"abc"}"#)) == "")
        #expect(take(argo_core_proof_notice("instruct", #"{"error":"Select editable English text within one paragraph first."}"#))
            == "Select editable English text within one paragraph first")
        #expect(take(argo_core_proof_notice("instructed", #"{"opened":true,"message":"Review"}"#)) == "")
        #expect(take(argo_core_proof_notice("instructed", #"{"opened":false,"message":"The selection changed. Select the text again."}"#))
            == "The selection changed. Select the text again")
        #expect(take(argo_core_proof_request(#"{"id":4,"message":{"type":"instructionEnded"}}"#)) == "instructionEnded\t4\t")
        #expect(take(argo_core_proof_reply(#"{"id":4,"message":{"type":"instructionEnded"}}"#, nil, nil, 0)) == "")
    }

    @Test func theWindowSaysWhatSpeechCanDo() {
        #expect(ProofInstruction.speech(state: "ready", detail: "")["speak"] as? Bool == true)
        #expect(ProofInstruction.speech(state: "listening", detail: "")["label"] as? String == "Stop")
        #expect(ProofInstruction.speech(state: "thinking", detail: "")["speak"] as? Bool == false)
        #expect(ProofInstruction.speech(state: "missing", detail: "")["install"] as? String == "Download English model (78 MB)")
        #expect((ProofInstruction.speech(state: "downloading", detail: "0.426")["status"] as? String)?.contains("42%") == true)
        #expect((ProofInstruction.speech(state: "downloading", detail: "nan")["status"] as? String)?.contains("0%") == true)
        let long = String(repeating: "a", count: 300)
        #expect((ProofInstruction.speech(state: "heard", detail: " " + long)["words"] as? String)?.count == 160)
        #expect(take(argo_core_proof_instruction_speech("error", "No speech")).hasPrefix("argoInstruction.speech(JSON.parse("))
    }

    @Test func theWindowsPageNeverSaysTheInstruction() throws {
        let page = take(argo_core_proof_instruction_page(try file("instruction.js"), try file("popup.css"), "m4rk'); x("))
        #expect(page.contains("console.log('m4rkx ' + text)"))
        #expect(page.contains("say('preview ' + style)") && !page.contains("say(words"))
        #expect(page.contains("default-src 'none'"))
        #expect(take(argo_core_proof_instruction_page(nil, "css", "m")) == "")
        #expect(take(argo_core_proof_instruction_page("rules", "css", "';")) == "")
    }

    @Test func theBarHasBoth() {
        let ids = CommandBar.commands.map(\.id)
        #expect(ids.contains("proofDesk") && ids.contains("proofInstruct"))
    }
}
