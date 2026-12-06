import Foundation

/// How wide the sidebar is while the Library is in it: one width whatever the tab sidebar's,
/// so a narrow tab sidebar never leaves the list too narrow to read (#302).
public enum LibraryWidth {
    /// The Library column beside the page.
    public static let standard: Double = 360
    /// The Library has no side rail (its pages are picked in the bar across its top).
    public static let rail: Double = 0
    /// The slice of the page that shows beside the Spaces page, whatever the window's width.
    /// The page itself keeps its width and goes on past the window's edge (`page`).
    public static let pageRoom: Double = 56
    /// The narrowest slice of the page beside the Library.
    public static let pageMinimum: Double = 509
    /// The narrowest the Library gets in a narrow window.
    public static let minimum: Double = 320

    /// The sidebar's width with the Library open. The Spaces page widens to fit `spacesCards`
    /// (the width its cards need) while the window leaves the page `pageRoom`;
    /// its cards scroll sideways when they don't fit.
    ///
    /// The other pages are `standard` wide. In a narrow window (Argo's goes down to 640 pt) the
    /// Library gives way so the page keeps `pageMinimum`, down to `minimum`, where the two share
    /// what is left (#302).
    public static func sidebar(spacesCards: Double? = nil, window: Double) -> Double {
        guard let spacesCards else { return min(standard, max(minimum, window - pageMinimum)) }
        return max(standard, min(spacesCards, window - pageRoom))
    }

    /// The page's width while the Library is in the sidebar: what it had beside the tab sidebar
    /// (`tabSidebar` wide), or the whole card's when the Library brought out a hidden sidebar
    /// (`nil`), less the card's `inset` on the window's edges. The page moves with
    /// the Library's right edge and Argo lets the window cut off what goes past its own, so the site
    /// is never laid out again in a narrow column (#340). A Library narrower than the tab sidebar
    /// leaves no gap: the page fills what it leaves.
    public static func page(window: Double, library: Double, tabSidebar: Double?, inset: Double) -> Double {
        max(window - (tabSidebar ?? inset) - inset, window - library - inset)
    }
}
