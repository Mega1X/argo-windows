import ArgoCore
import Foundation
import Testing

@testable import ArgoCoreC

struct WindowCommandsTests {
    @Test func theBarOpensAndClosesWindows() {
        for (typed, id) in [("new window", "newWindow"), ("window", "newWindow"), ("close window", "closeWindow")] {
            let r = CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google)
            #expect(r.rows.first?.kind == .command && r.rows.first?.url == id, "\(typed)")
        }
    }

    @Test func newTabStillComesFirstForNew() {
        let r = CommandBar.rows(for: "new tab", tabs: [], shown: nil, history: [], engine: .google)
        #expect(r.rows.first?.url == "newTab")
    }
}
