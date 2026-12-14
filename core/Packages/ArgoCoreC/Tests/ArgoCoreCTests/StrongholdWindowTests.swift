import Foundation
import Testing

@testable import ArgoCoreC

/// New Stronghold Window: every site shielded, its own look, the incognito window's commands.
struct StrongholdWindowTests {
    @Test func everySiteIsShielded() {
        for url in ["https://example.com/", "https://github.com/", "http://192.168.1.4/", "http://localhost:3000/"] {
            #expect(argo_core_stronghold_shields(url) == 1, "\(url)")
        }
        #expect(argo_core_stronghold_shields("argo://settings") == 0)
        #expect(argo_core_stronghold_shields("about:blank") == 0)
    }

    @Test func itLooksMidnight() {
        let p = argo_core_stronghold_look()
        defer { argo_core_free(p) }
        #expect(String(cString: p) == "Stronghold\t#1C2541\t#373F58\t#F4F4F6\t#A9ACB7\t#3C445C")
    }

    @Test func theBarOpensOne() {
        #expect(CommandBar.rows(for: "stronghold", tabs: [], shown: nil, history: [], engine: .google).rows.first?.url == "openStronghold")
    }
}
