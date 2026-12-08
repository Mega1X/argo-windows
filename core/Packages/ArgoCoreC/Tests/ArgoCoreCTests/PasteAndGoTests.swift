import ArgoCore
import Foundation
import Testing

@testable import ArgoCoreC

struct PasteAndGoTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    @Test func aCopiedLinkOpensAndOtherTextSearches() {
        #expect(PasteAndGoOutcome.line(typing: false, clipboard: "example.com") == "address\texample.com")
        #expect(PasteAndGoOutcome.line(typing: false, clipboard: "  https://example.com/a?b=1\n") == "address\thttps://example.com/a?b=1")
        #expect(PasteAndGoOutcome.line(typing: false, clipboard: "calm\nbrowsers\t2026") == "search\tcalm browsers 2026")
        #expect(PasteAndGoOutcome.line(typing: false, clipboard: "3.14") == "search\t3.14")
    }

    @Test func inATextFieldItPastes() {
        #expect(PasteAndGoOutcome.line(typing: true, clipboard: "example.com") == "paste")
        #expect(PasteAndGoOutcome.line(typing: true, clipboard: nil) == "paste")
    }

    @Test func nothingToOpen() {
        #expect(PasteAndGoOutcome.line(typing: false, clipboard: nil) == "nothing")
        #expect(PasteAndGoOutcome.line(typing: false, clipboard: " \n\t") == "nothing")
        #expect(PasteAndGoOutcome.line(typing: false, clipboard: String(repeating: "a", count: 2049)) == "nothing")
    }

    @Test func throughTheLibrary() {
        #expect(take(argo_core_paste_and_go(0, "example.com")) == "address\texample.com")
        #expect(take(argo_core_paste_and_go(1, "example.com")) == "paste")
        #expect(take(argo_core_paste_and_go(0, nil)) == "nothing")
    }

    @Test func theBarHasIt() {
        for typed in ["paste and go", "paste", "open clipboard"] {
            let r = CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google)
            #expect(r.rows.first?.kind == .command && r.rows.first?.url == "pasteAndGo", "\(typed)")
        }
    }
}
