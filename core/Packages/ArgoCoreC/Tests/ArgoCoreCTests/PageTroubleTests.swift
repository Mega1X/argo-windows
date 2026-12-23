@testable import ArgoCoreC
import Foundation
import Testing

/// A page that stopped or doesn't answer, and the menu of Back and Forward.
struct PageTroubleTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> [String] {
        defer { argo_core_free(p) }
        return String(cString: p).components(separatedBy: "\n")
    }

    @Test func eachTroubleSaysWhatHappened() {
        #expect(take(argo_core_page_trouble("https://example.com/a?b", -1))
            == ["example.com isn’t responding", "Reloading it loses what you typed in the page.", "Reload", "Wait"])
        #expect(take(argo_core_page_trouble("https://example.com/", 2)) == ["example.com stopped working", "", "Reload", "Not Now"])
        #expect(take(argo_core_page_trouble("https://example.com/", 3))[0] == "example.com ran out of memory")
        #expect(take(argo_core_page_trouble("https://example.com/", 4))[0] == "example.com couldn’t start")
        // One a newer engine adds, and a page of Argo's own.
        #expect(take(argo_core_page_trouble("https://example.com/", 40))[0] == "example.com stopped working")
        #expect(take(argo_core_page_trouble("data:text/html,x", 2))[0] == "This page stopped working")
        #expect(take(argo_core_page_trouble(nil, 2))[0] == "This page stopped working")
    }

    let history = #"""
    {"currentIndex": 2, "entries": [{"id": 4, "url": "https://a.example/", "title": "First\n\tpage"},
     {"id": 5, "url": "https://b.example/x", "title": ""}, {"id": 6, "url": "https://c.example/", "title": "Here"},
     {"id": 7, "url": "https://d.example/", "title": "Next"}]}
    """#

    @Test func theNearestPageIsFirst() {
        #expect(take(argo_core_history_rows(history, 0, nil))
            == ["5\thttps://b.example/x\tb.example/x", "4\thttps://a.example/\tFirst page"])
        #expect(take(argo_core_history_rows(history, 1, "https://old.example/")) == ["7\thttps://d.example/\tNext"])
        #expect(take(argo_core_history_rows("no history", 0, nil)) == [""])
    }

    @Test func pagesFromBeforeASleepFollow() {
        let rows = take(argo_core_history_rows(history, 0, "https://old.example/\nhttps://newer.example/p"))
        #expect(rows.suffix(2) == ["-1\thttps://newer.example/p\tnewer.example/p", "-2\thttps://old.example/\told.example"])
        let many = (1...20).map { "https://\($0).example/" }.joined(separator: "\n")
        #expect(take(argo_core_history_rows(history, 0, many)).count == 12)
    }

    @Test func aLongTitleIsCut() {
        let long = #"{"currentIndex": 1, "entries": [{"id": 1, "url": "https://a.example/", "title": "\#(String(repeating: "a", count: 90))"}, {"id": 2, "url": "https://b.example/", "title": "b"}]}"#
        #expect(take(argo_core_history_rows(long, 0, nil))[0].hasSuffix("\t" + String(repeating: "a", count: 59) + "…"))
    }
}
