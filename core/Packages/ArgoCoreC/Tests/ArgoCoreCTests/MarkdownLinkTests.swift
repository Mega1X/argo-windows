import ArgoCore
import Foundation
import Testing

@testable import ArgoCoreC

struct MarkdownLinkTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    @Test func titleAndAddressWithoutTrackers() {
        #expect(MarkdownLink.text(name: "", title: "Example Domain", url: "https://example.com/a?utm_source=x&id=4")
            == "[Example Domain](https://example.com/a?id=4)")
    }

    @Test func aRenamedTabUsesItsName() {
        #expect(MarkdownLink.text(name: "Docs", title: "Example Domain", url: "https://example.com/")
            == "[Docs](https://example.com/)")
    }

    @Test func withoutATitleTheHost() {
        #expect(MarkdownLink.text(name: "", title: "", url: "https://www.example.com/page") == "[www.example.com](https://www.example.com/page)")
    }

    @Test func throughTheLibrary() {
        #expect(take(argo_core_markdown_link("", "Example Domain", "https://example.com/")) == "[Example Domain](https://example.com/)")
        #expect(take(argo_core_markdown_link(nil, nil, "https://example.com/")) == "[example.com](https://example.com/)")
    }

    @Test func theBarHasIt() {
        for typed in ["markdown", "copy url as", "copy url as markdown"] {
            let r = CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google)
            #expect(r.rows.first?.kind == .command && r.rows.first?.url == "copyURLMarkdown", "\(typed)")
        }
    }
}
