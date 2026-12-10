import ArgoCore
import Foundation
import Testing

@testable import ArgoCoreC

struct DuplicateRevealTests {
    func top(_ typed: String) -> CommandBar.Row? {
        CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google).rows.first
    }

    @Test func theBarHasDuplicateTab() {
        for typed in ["duplicate", "duplicate tab"] {
            #expect(top(typed)?.kind == .command && top(typed)?.url == "duplicateTab", "\(typed)")
        }
    }

    @Test func theBarHasRevealTabWithTheMacsTriggers() {
        for typed in ["reveal", "reveal tab", "find tab", "reveal tab in sidebar"] {
            #expect(top(typed)?.kind == .command && top(typed)?.url == "revealTab", "\(typed)")
        }
    }

    @Test func anIncognitoWindowRunsBoth() {
        #expect(IncognitoWindow.allows(command: "duplicateTab"))
        #expect(IncognitoWindow.allows(command: "revealTab"))
    }
}
