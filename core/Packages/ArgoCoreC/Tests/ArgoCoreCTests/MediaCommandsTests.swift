import ArgoCore
import Foundation
import Testing

@testable import ArgoCoreC

struct MediaCommandsTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    @Test func pictureInPictureAsksAsTheMacDoesInChromium() {
        let script = take(argo_core_picture_in_picture_script())
        #expect(script == PictureInPictureRequest.script(engine: .chromium, automatic: false, request: true))
        // A Chromium page's opted-out video is never asked, and the user's ask takes a muted one too.
        #expect(script.contains("(false || !v.disablePictureInPicture)"))
        #expect(script.hasSuffix("})(false, true)"))
    }

    @Test func pictureInPictureNotes() {
        #expect(take(argo_core_picture_in_picture_note("ok")) == "")
        #expect(take(argo_core_picture_in_picture_note("none")) == "has no video for Picture in Picture")
        #expect(take(argo_core_picture_in_picture_note(nil)) == "did not answer the Picture in Picture request")
        #expect(take(argo_core_picture_in_picture_note("NotAllowedError: no")) == "refuses Picture in Picture: NotAllowedError: no")
    }

    @Test func pauseScriptPausesAndCounts() {
        let script = take(argo_core_pause_media_script())
        #expect(script.contains("el.pause()"))
        #expect(!script.contains(".play("))
        #expect(script.contains("return [paused, resisted]"))
    }

    @Test func toastsAsTheMac() {
        #expect(take(argo_core_pause_media_toast("")) == "Nothing Is Playing")
        #expect(take(argo_core_pause_media_toast("0\t0\n-\n")) == "Nothing Is Playing")
        #expect(take(argo_core_pause_media_toast("1\t0")) == "Paused 1 Tab")
        #expect(take(argo_core_pause_media_toast("2\t0\n0\t0\n3\t0")) == "Paused 2 Tabs")
        #expect(take(argo_core_pause_media_toast("0\t1")) == "1 Tab Kept Playing")
        #expect(take(argo_core_pause_media_toast("1\t0\n1\t1")) == "Paused 1 Tab, 1 Kept Playing")
    }

    @Test func theBarHasThem() {
        for (typed, id) in [("picture in", "pictureInPicture"), ("pip", "pictureInPicture"), ("pause all", "pauseAllMedia"),
                            ("pause", "pauseAllMedia")] {
            let r = CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google)
            #expect(r.rows.contains { $0.kind == .command && $0.url == id }, "\(typed)")
        }
        let r = CommandBar.rows(for: "pause all media", tabs: [], shown: nil, history: [], engine: .google)
        #expect(r.rows.first?.url == "pauseAllMedia")
    }
}
