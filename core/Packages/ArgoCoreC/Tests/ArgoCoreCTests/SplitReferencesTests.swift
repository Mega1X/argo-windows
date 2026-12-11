import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// Copy Split as Markdown, as the Mac's StoreTests.splitReferenceClipboard pins it.
struct SplitReferencesTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    @Test func theMacsFixture() throws {
        let copied = try #require(SplitReferences.copy([
            (name: "", title: "Chapter", url: "https://books.example.org/chapter"),
            (name: "", title: "Secret", url: "https://sample:password@example.com/private"),
            (name: "", title: "A [draft]\n*bold* <tag> &amp;", url: "https://example.com/research_(draft)?id=42&utm_source=mail"),
        ]))
        #expect(copied.text == "- [Chapter](<https://books.example.org/chapter>)\n- [A \\[draft\\] \\*bold\\* \\<tag\\> \\&amp;](<https://example.com/research_(draft)?id=42>)")
        #expect(copied.notice == "Copied 2 of 3 split links")
    }

    @Test func internalCredentialAndSignedAddressesAreLeftOut() {
        for url in ["https://test:pass@tools.example.org/", "chrome://settings", "file:///local",
                    "http://localhost/admin", "http://192.168.1.1/admin", "http://0x7f.0.0.1/",
                    "https://login.example.org/?AcCeSs_Token=secret", "https://cloud.example.org/p?X-Amz-Signature=secret",
                    "https://example.com/reset/abcdef123456", "https://example.com/sso?SAMLResponse=opaque",
                    "https://example.com/redirect?next=https%3A%2F%2Fuser%3Apass%40example.com", "about:blank"] {
            #expect(SplitReferences.line(name: "", title: "Secret", url: url) == nil, "\(url)")
        }
        let raw = "https://example.com/ref#secret"
        #expect(SplitReferences.line(name: "", title: raw, url: raw) == nil)
    }

    @Test func aTabsOwnNameAndTheCFunction() {
        #expect(SplitReferences.line(name: "Docs", title: "Example Domain", url: "https://example.com/")
                == "- [Docs](<https://example.com/>)")
        #expect(take(argo_core_split_references("\tExample Domain\thttps://example.com/\n\tExample Domain\thttps://example.org/"))
                == "Copied 2 split links\n- [Example Domain](<https://example.com/>)\n- [Example Domain](<https://example.org/>)")
        #expect(take(argo_core_split_references("\tBlank\tabout:blank\n\tSettings\tchrome://settings")) == "")
        #expect(take(argo_core_split_references("\tOne\thttps://example.com/")) == "")
        #expect(CommandBar.rows(for: "copy split", tabs: [], shown: nil, history: [], engine: .google).rows.first?.url
                == "copySplitReferences")
    }
}
