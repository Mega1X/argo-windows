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

/// Automatic Picture in Picture: the setting, a site's own choice, and what a page left behind runs.
struct AutomaticPictureInPictureTests {
    func script(_ settings: String?, _ url: String) -> String {
        let p = argo_core_auto_picture_in_picture(settings, url)
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    @Test func onUnlessTurnedOff() throws {
        let page = "https://www.example.com/watch"
        #expect(script(nil, page).hasSuffix("(true, true)"))
        #expect(script(nil, page).contains("!v.muted"))
        let row = try #require(SettingsPage.rows(nil).first { $0.key == "autoPictureInPicture" })
        #expect(row.section == "Advanced" && row.value == "1")
        let off = try #require(SettingsPage.setting("autoPictureInPicture", to: "0", in: nil))
        #expect(script(off, page) == "")
        #expect(SettingsPage.setting("autoPictureInPicture", to: "maybe", in: nil) == nil)
    }

    @Test func aSiteHasItsOwnChoice() throws {
        let off = try #require(SettingsPage.setting("autoPictureInPictureSite", to: "https://example.com/a", in: nil))
        #expect(script(off, "https://example.com/b") == "")
        #expect(script(off, "https://other.org/") != "")
        let back = try #require(SettingsPage.setting("autoPictureInPictureSite", to: "https://example.com/", in: off))
        #expect(script(back, "https://example.com/b") != "")
        #expect(SettingsPage.setting("autoPictureInPictureSite", to: "data:text/html,x", in: nil) == nil)
        #expect(SiteControls.lines(address: "https://example.com/", settings: off, boosts: nil, shield: .none)
            .contains("row\tautoPictureInPictureSite\tAutomatic Picture in Picture\tOff\t0"))
    }
}
