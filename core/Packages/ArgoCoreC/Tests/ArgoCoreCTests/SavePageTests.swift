import ArgoCore
import Foundation
import Testing

@testable import ArgoCoreC

struct SavePageTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    @Test func theTitleAsAnMHTMLFile() {
        #expect(SavePage.fileName(title: "Example Domain") == "Example Domain.mhtml")
        #expect(SavePage.fileName(title: "") == "Page.mhtml")
        #expect(SavePage.fileName(title: "   ") == "Page.mhtml")
    }

    @Test func withoutWhatWindowsNamesCantHold() {
        #expect(SavePage.fileName(title: "a/b:c") == "a-b-c.mhtml")  // as the Mac
        #expect(SavePage.fileName(title: "What? \"Yes\" <no> a|b *c\\d") == "What- -Yes- -no- a-b -c-d.mhtml")
        #expect(SavePage.fileName(title: "Tab\tname") == "Tab-name.mhtml")
        #expect(SavePage.fileName(title: "Wait...") == "Wait.mhtml")
        #expect(SavePage.fileName(title: String(repeating: "x", count: 300)) == String(repeating: "x", count: 120) + ".mhtml")
    }

    @Test func htmlNamesSaveTheHTMLOnly() {
        #expect(SavePage.singleFile(path: "C:\\Users\\a\\Downloads\\Example.mhtml"))
        #expect(SavePage.singleFile(path: "Example.mht"))
        #expect(!SavePage.singleFile(path: "Example.HTML"))
        #expect(!SavePage.singleFile(path: "Example.htm"))
    }

    @Test func throughTheLibrary() {
        #expect(take(argo_core_save_page_name("Example Domain")) == "Example Domain.mhtml")
        #expect(take(argo_core_save_page_name(nil)) == "Page.mhtml")
        #expect(argo_core_save_page_single_file("a.mhtml") == 1)
        #expect(argo_core_save_page_single_file("a.html") == 0)
    }

    @Test func theBarHasIt() {
        for typed in ["save page", "save page as", "download page"] {
            let r = CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google)
            #expect(r.rows.first?.kind == .command && r.rows.first?.url == "savePageAs", "\(typed)")
        }
    }
}
