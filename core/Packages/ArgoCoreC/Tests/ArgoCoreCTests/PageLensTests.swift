import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// Page Lens: where the lens goes, what the engine is asked to capture for it and the lens's own page.
struct PageLensTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    @Test func onlyWebsitesOutsidePrivateWindows() {
        #expect(argo_core_page_lens_allows("https://example.com/", 0) == 1)
        #expect(argo_core_page_lens_allows("http://127.0.0.1:8080/", 0) == 1)
        #expect(argo_core_page_lens_allows("https://example.com/", 1) == 0)
        #expect(argo_core_page_lens_allows("data:text/html,x", 0) == 0)
        #expect(argo_core_page_lens_allows("file:///C:/a.html", 0) == 0)
        #expect(argo_core_page_lens_allows(nil, 0) == 0)
    }

    @Test func theLensSitsAroundItsCenterInsideThePage() {
        #expect(take(argo_core_page_lens_place(400, 300, 800, 600)) == "288.00\t248.00\t224.00\t104.00")
        #expect(take(argo_core_page_lens_place(-50, 900, 800, 600)) == "0.00\t496.00\t224.00\t104.00")
    }

    @Test func arrowKeysMoveItTwelveOrFortyEight() {
        let lens = "288.00\t248.00\t224.00\t104.00"
        #expect(take(argo_core_page_lens_key(lens, "ArrowLeft", 0, 800, 600)) == "276.00\t248.00\t224.00\t104.00")
        #expect(take(argo_core_page_lens_key(lens, "ArrowDown", 1, 800, 600)) == "288.00\t296.00\t224.00\t104.00")
        #expect(take(argo_core_page_lens_key("0.00\t0.00\t224.00\t104.00", "ArrowUp", 1, 800, 600)) == "0.00\t0.00\t224.00\t104.00")
        #expect(take(argo_core_page_lens_key(lens, "Enter", 0, 800, 600)) == "")
        #expect(take(argo_core_page_lens_key("x", "ArrowLeft", 0, 800, 600)) == "")
    }

    @Test func theCaptureIsTheSampleInDocumentPixels() {
        // The page scrolled 200 down, at 100% on a 150% screen.
        let answer = take(argo_core_page_lens_capture("288\t248\t224\t104", 800, 600, "[0,200,800,600,1.5]", 1.5))
        #expect(answer == "256.00\t216.00\t288.00\t168.00\t256.0000\t416.0000\t288.0000\t168.0000\t1.7500")
        // Zoomed to 200%: half the CSS pixels, captured at twice the scale.
        let zoomed = take(argo_core_page_lens_capture("288\t248\t224\t104", 800, 600, "[0,0,400,300,3]", 1.5))
        #expect(zoomed.hasPrefix("256.00\t216.00\t288.00\t168.00\t128.0000\t108.0000\t144.0000\t84.0000\t"))
    }

    @Test func aDeclinedPageIsNoCapture() {
        #expect(take(argo_core_page_lens_capture("288\t248\t224\t104", 800, 600, "null", 1)) == "")
        #expect(take(argo_core_page_lens_capture("288\t248\t224\t104", 800, 600, "[0,0,0,0,1]", 1)) == "")
        #expect(take(argo_core_page_lens_capture(nil, 800, 600, "[0,0,800,600,1]", 1)) == "")
    }

    @Test func theMetricsScriptReadsNoFields() {
        let script = take(argo_core_page_lens_metrics_script())
        #expect(script.contains("input[type=\"password\" i]") && script.contains("visualViewport"))
        #expect(!script.contains(".value") && !script.contains("innerText") && !script.contains("textContent"))
    }

    @Test func theLensPage() {
        let page = take(argo_core_page_lens_page(224, 104, "lens<x>9"))
        #expect(page.hasPrefix("<!doctype html>") && page.contains("border-radius:52px"))
        #expect(page.contains("const M = 'lensx9'") && page.contains("window.argoLens"))
        #expect(page.contains("aria-label=\"Close Page Lens\"") && page.contains("say('close')"))
    }

    @Test func theBarHasIt() {
        for typed in ["page lens", "magnifier", "loupe"] {
            let r = CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google)
            #expect(r.rows.first?.url == "pageLens", "\(typed)")
        }
    }
}
