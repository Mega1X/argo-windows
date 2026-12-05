import Testing
@testable import ArgoCore

/// Chromium's video PiP window under Arc's controls takes no input and never becomes key, so
/// Chrome's own controls can't show under Argo's (GitHub #460).
@Suite struct PictureInPictureInputTests {
    @Test(.bug(id: 460))
    func chromiumWindowTakesNoInput() {
        // Each of these makes VideoOverlayWindowViews show its controls, or starts a drag or a
        // resize of its own; Argo's overlay handles them all.
        for kind in [PictureInPictureInput.Kind.mouseMove, .mouseButton, .trackingArea, .cursorUpdate, .scroll, .key, .gesture] {
            #expect(!PictureInPictureInput.chromiumTakes(kind), "\(kind)")
        }
    }

    @Test(.bug(id: 460))
    func systemEventsStillReachIt() {
        // AppKit's own (screen and Space changes, window moves) keep Chromium's window working.
        #expect(PictureInPictureInput.chromiumTakes(.system))
        #expect(PictureInPictureInput.Kind.allCases.filter(PictureInPictureInput.chromiumTakes) == [.system])
    }

    @Test(.bug(id: 460))
    func chromiumWindowNeverBecomesKey() {
        #expect(!PictureInPictureInput.chromiumCanBecomeKey)
    }
}
