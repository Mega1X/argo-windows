import Foundation
import ArgoCore
import Testing

/// A press on Picture in Picture's window with Argo in the background brings Argo forward, as Arc 1.173.1's does, so a
/// pinch after it reaches the window (#741: macOS gives a pinch only to the app in front, and Argo's non-activating
/// window left Argo behind on a click).
struct PictureInPictureFrontTests {
    @Test(.bug(id: 741))
    func aPressWithArgoBehindBringsItForward() {
        var front = PictureInPictureFront()
        #expect(front.pressed(argoActive: false) == .comeForward)
        #expect(front.inFrontForWindow)
    }

    /// Argo already in front: a press is only a press.
    @Test(.bug(id: 741))
    func aPressWithArgoInFrontChangesNothing() {
        var front = PictureInPictureFront()
        #expect(front.pressed(argoActive: true) == .none)
        #expect(!front.inFrontForWindow)
        #expect(front.browserKeyIsUse)
    }

    /// In front for the window only, a browser window AppKit gives the keyboard isn't the user in it: an automatic
    /// Picture in Picture's video stays out. Once the user uses Argo, or Argo goes behind, it counts again.
    @Test(.bug(id: 741))
    func theBrowserWindowCountsOnceArgoIsUsedOrLeft() {
        var front = PictureInPictureFront()
        _ = front.pressed(argoActive: false)
        #expect(!front.browserKeyIsUse)
        front.argoUsed()
        #expect(front.browserKeyIsUse)

        var left = PictureInPictureFront()
        _ = left.pressed(argoActive: false)
        left.argoLeft()
        #expect(left.browserKeyIsUse)
    }
}
