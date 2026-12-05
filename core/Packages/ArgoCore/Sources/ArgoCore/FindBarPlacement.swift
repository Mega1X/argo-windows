#if canImport(CoreGraphics)
import CoreGraphics
#else
import Foundation
#endif

/// Where the find bar sits over the focused page, and Ask on Page's card, which takes its place.
///
/// Rects are in AppKit's coordinates (y grows upward), so the page's top edge is its `maxY`.
public enum FindBarPlacement {
    public static let actionSize: CGFloat = 24
    public static let padding: CGFloat = 6
    public static let fieldLineHeight: CGFloat = 28

    public static func wrapsActions(width: CGFloat) -> Bool { width < 164 }

    public static func actionColumns(width: CGFloat) -> Int {
        let space = max(0, width - 2 * padding)
        if space >= 3 * actionSize { return 3 }
        return space >= 2 * actionSize ? 2 : 1
    }

    /// The bar's frame, in the coordinates `page` is in: the page's top trailing corner, `inset`
    /// from both edges.
    ///
    /// - `visibleMaxX`: the window's trailing edge. Beside the Library a page keeps its width and
    ///   goes past it, and the corner is that of the part the window shows (#340).
    /// - `toolbarOverPage`: how much of the page's top the floating toolbar covers while it is out
    ///   (`ToolbarAutoHide`). The bar's window is above everything in Argo's own, the toolbar
    ///   included, so there it would cover the toolbar's right end (#405): it hangs under the
    ///   toolbar until that has gone.
    public static func frame(page: CGRect, visibleMaxX: CGFloat? = nil, size: CGSize, inset: CGFloat,
                             toolbarOverPage: CGFloat = 0) -> CGRect {
        let right = max(page.minX, min(page.maxX, visibleMaxX ?? page.maxX))
        let top = max(page.minY, page.maxY - max(0, toolbarOverPage))
        let dx = min(max(0, inset), (right - page.minX) / 2)
        let dy = min(max(0, inset), (top - page.minY) / 2)
        let width = min(max(0, size.width), max(0, right - page.minX - 2 * dx))
        var preferredHeight = max(0, size.height)
        if wrapsActions(width: width) {
            let columns = actionColumns(width: width)
            let rows = (3 + columns - 1) / columns
            preferredHeight = max(preferredHeight, fieldLineHeight + CGFloat(rows) * actionSize + 4)
        }
        let height = min(preferredHeight, max(0, top - page.minY - 2 * dy))
        return CGRect(x: right - dx - width, y: top - dy - height, width: width, height: height)
    }
}
