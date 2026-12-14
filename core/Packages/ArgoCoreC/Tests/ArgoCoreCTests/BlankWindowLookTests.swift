import Foundation
import Testing

@testable import ArgoCoreC

/// Blank Window: its header and tint, and the bar's command.
struct BlankWindowLookTests {
    @Test func itSaysThisWindowInItsOwnTint() {
        let p = argo_core_blank_window_look()
        defer { argo_core_free(p) }
        let parts = String(cString: p).components(separatedBy: "\t")
        #expect(parts.count == 3)
        #expect(parts[0] == "This Window")
        #expect(parts[1].count == 7 && parts[1].hasPrefix("#"))
        #expect(parts[2].count == 7 && parts[2].hasPrefix("#"))
        #expect(parts[1] != parts[2])
    }

    @Test func theBarOpensOne() {
        #expect(CommandBar.rows(for: "blank window", tabs: [], shown: nil, history: [], engine: .google).rows.first?.url == "newBlankWindow")
        #expect(CommandBar.rows(for: "new blank", tabs: [], shown: nil, history: [], engine: .google).rows.first?.url == "newBlankWindow")
    }
}
