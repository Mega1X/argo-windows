import ArgoCore
import Foundation
#if canImport(JavaScriptCore)
import JavaScriptCore
#endif
import Testing

struct VideoAdSkipperTests {
    @Test func onlyYouTubesOwnPages() {
        #expect(VideoAdSkipper.applies(to: "https://www.youtube.com/watch?v=1"))
        #expect(VideoAdSkipper.applies(to: "https://m.youtube.com/"))
        #expect(VideoAdSkipper.applies(to: "https://www.youtube-nocookie.com/embed/1"))
        #expect(!VideoAdSkipper.applies(to: "https://notyoutube.com/"))
        #expect(!VideoAdSkipper.applies(to: "https://youtube.com.example/"))
        #expect(!VideoAdSkipper.applies(to: "http://www.youtube.com/"))
    }

    /// It starts with the document, which has no root element yet, and a Skip button takes only a real press
    /// (0.4.5 left an ad's end card up). The website check `video-ad` runs it.
    @Test func itStartsWithTheDocumentAndAsksForARealPress() {
        let script = VideoAdSkipper.script()
        #expect(script.contains("observe(document,") && !script.contains("documentElement"))
        #expect(script.contains("globalThis.argoSkipMark") && script.contains("console.debug(mark"))
        #expect(script.contains("stopImmediatePropagation"))
    }

    #if canImport(JavaScriptCore) // runs page JavaScript; Windows checks it in the browser
    @Test func theScriptCompilesAndTouchesOnlyThePlayer() throws {
        let script = VideoAdSkipper.script()
        let context = try #require(JSContext())
        var failure: String?
        context.exceptionHandler = { _, e in failure = e?.toString() }
        let literal = String(decoding: try JSONSerialization.data(withJSONObject: [script]), as: UTF8.self).dropFirst().dropLast()
        context.evaluateScript("new Function(\(literal))")
        #expect(failure == nil, "\(failure ?? "")")
        #expect(!script.contains("fetch(") && !script.contains("XMLHttpRequest") && !script.contains("cookie"))
    }
    #endif
}
