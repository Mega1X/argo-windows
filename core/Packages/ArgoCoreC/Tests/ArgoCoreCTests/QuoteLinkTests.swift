import ArgoCore
import Foundation
import Testing

@testable import ArgoCoreC

struct QuoteLinkTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    @Test func theSelectionInQuotesWithALinkToIt() {
        #expect(QuoteLink.text(selection: "Calm private browsing", url: "https://example.com/a?utm_source=x&id=4#top")
            == "“Calm private browsing”\nhttps://example.com/a?id=4#:~:text=Calm%20private%20browsing")
    }

    @Test func itsSpacesAndLinesAsOneSpace() {
        #expect(QuoteLink.text(selection: "  one,\n two -  three\t", url: "https://example.com/")
            == "“one, two - three”\nhttps://example.com/#:~:text=one%2C%20two%20%2D%20three")
    }

    @Test func aLongSelectionLinksByItsFirstAndLastFiveWords() {
        let words = (1...12).map { "w\($0)" }.joined(separator: " ")
        #expect(QuoteLink.text(selection: words, url: "https://example.com/")
            == "“\(words)”\nhttps://example.com/#:~:text=w1%20w2%20w3%20w4%20w5,w8%20w9%20w10%20w11%20w12")
    }

    @Test func nothingSelectedIsNothing() {
        #expect(QuoteLink.text(selection: " \n ", url: "https://example.com/") == nil)
        #expect(take(argo_core_quote_link("", "https://example.com/")) == "")
        #expect(take(argo_core_quote_link(nil, nil)) == "")
    }

    @Test func throughTheLibrary() {
        #expect(take(argo_core_quote_link("Example Domain", "https://example.com/")) == "“Example Domain”\nhttps://example.com/#:~:text=Example%20Domain")
    }

    @Test func theBarHasIt() {
        for typed in ["quote", "copy url as quote", "highlight"] {
            let r = CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google)
            #expect(r.rows.first?.kind == .command && r.rows.first?.url == "copyURLQuote", "\(typed)")
        }
    }
}
