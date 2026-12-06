#if canImport(Darwin) // apple-only file: see core/PORTING.md
import ArgoCore
import Foundation
import Testing

struct ArgoSpeakTests {
    @Test func shortcutOnlyStartsForAnUninterruptedHold() {
        var keys = SpeakKeyMachine()
        #expect(keys.handle(.holdKeyDown) == .wait)
        #expect(keys.handle(.otherKeyDown) == nil)
        #expect(keys.handle(.waitEnded) == nil)
        #expect(!keys.isListening)
        #expect(keys.handle(.holdKeyDown) == .wait)
        #expect(keys.handle(.waitEnded) == .start)
        #expect(keys.handle(.holdKeyUp) == .finish)
        #expect(keys.handle(.toggleKey) == .start)
        #expect(keys.handle(.escape) == .cancel)
    }

    @Test func sensitiveFieldsStayIneligibleAfterChangingTypeToText() {
        for name in ["one_time_code", "cc_num", "card-number", "cvv", "account_IBAN", "recover_password", "seed_phrase", "Recovery phrase", "Verification code"] {
            #expect(!SpeakFieldFilter.allows(tag: "input", type: "text", autocomplete: "", editable: false, readOnly: false, name: name))
        }
        #expect(!SpeakFieldFilter.allows(tag: "input", type: "text", autocomplete: "billing cc-number", editable: false, readOnly: false))
        #expect(SpeakFieldFilter.allows(tag: "textarea", type: "", autocomplete: "", editable: true, readOnly: false))
    }

    @Test func personalVocabularyKeepsTheFirstSpellingAndFitsTheRecognitionRequest() {
        let extras = (0..<80).map { "Term \($0)" }
        let source = (["  Argo ", "ARGO", "", "Toronto", "bad\tterm", String(repeating: "x", count: 65)] + extras).joined(separator: "\n")
        let terms = SpeakVocabulary.terms(from: source)
        #expect(terms.count == 50)
        #expect(Array(terms.prefix(3)) == ["Argo", "Toronto", "Term 0"])
        #expect(terms.last == "Term 47")
    }

    @Test func weekdayCorrectionsRequireAnExplicitPauseAndProtectAmbiguousSpeech() {
        let examples = [
            ("meet on Friday—actually Thursday", "Meet on Thursday."),
            ("Friday, actually, Thursday at 3", "Thursday at 3."),
            ("book Friday, actually Thursday and send 42 copies", "Book Thursday and send 42 copies."),
            ("not Friday, actually Thursday", "Not Friday, actually Thursday."),
            ("is Friday actually Thursday?", "Is Friday actually Thursday?"),
            ("Friday, actually Thursday?", "Friday, actually Thursday?"),
            ("the label says “Friday, actually Thursday”", "The label says “Friday, actually Thursday”."),
            ("Friday, actually Thursday's list", "Friday, actually Thursday's list."),
            ("keep Friday, actually next Thursday", "Keep Friday, actually next Thursday."),
            ("Friday, actually Thursday or Sunday", "Friday, actually Thursday or Sunday."),
            ("Meet on Friday, actually Thursday. We do not need your card.", "Meet on Thursday. We do not need your card."),
            ("Do not cancel lunch. Meet on Friday, actually Thursday.", "Do not cancel lunch. Meet on Thursday."),
            ("Meet Friday, actually Thursday? Please confirm.", "Meet Friday, actually Thursday? Please confirm."),
            ("Friday, actually Thursday", "Thursday.")
        ]
        for (spoken, expected) in examples {
            #expect(SpeakTidy.localCleanup(spoken, language: "en") == expected)
        }
        #expect(SpeakTidy.localCleanup("Friday, actually Thursday", language: "fr") == "Friday, actually Thursday.")
    }

    @Test func fillerCleanupPreservesQuantitiesAndNegations() {
        #expect(SpeakTidy.localCleanup("um please do not send 42", language: "en") == "Please do not send 42.")
        #expect(SpeakTidy.localCleanup("Umberto likes this", language: "en") == "Umberto likes this.")
    }
}
#endif
