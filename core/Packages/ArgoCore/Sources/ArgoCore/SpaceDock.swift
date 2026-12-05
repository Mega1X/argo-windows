#if canImport(CoreGraphics)
import CoreGraphics
#else
import Foundation
#endif
import Foundation

/// Geometry for the sidebar's space strip. Visual marks fit the existing pointer and drag cells.
public enum SpaceDock {
    public static let cellWidth: CGFloat = 34
    public static let openCellWidth: CGFloat = 22

    /// Every space's even share of `room`, in half points and at most `cellWidth`.
    static func evenWidth(count: Int, room: CGFloat) -> CGFloat {
        min(cellWidth, floor(max(0, room) / CGFloat(count) * 2) / 2)
    }

    /// Whether `count` spaces in `room` points squeeze the dock.
    public static func isSqueezed(count: Int, room: CGFloat) -> Bool {
        count > 1 && evenWidth(count: count, room: room) < openCellWidth
    }

    /// In a crowded dock the hovered cell keeps the larger pointer target.
    public static func wide<ID: Equatable>(open: ID?, hovered: ID?) -> ID? {
        hovered ?? open
    }

    /// The cells' widths in order; `open` is the index of the space in the wide cell (`wide`), if
    /// it is in the dock.
    public static func widths(count: Int, open: Int?, room: CGFloat) -> [CGFloat] {
        guard count > 0 else { return [] }
        let even = evenWidth(count: count, room: room)
        guard isSqueezed(count: count, room: room) else { return Array(repeating: even, count: count) }
        let rest = max(4, floor((max(0, room) - openCellWidth) / CGFloat(count - 1) * 2) / 2)
        return (0..<count).map { $0 == open ? openCellWidth : rest }
    }

    /// The unselected mark brightens under the pointer without taking focus away from the selected space.
    public static func indicatorOpacity(selected: Bool, emphasized: Bool, increaseContrast: Bool) -> CGFloat {
        if selected { return increaseContrast ? 1 : 0.92 }
        return emphasized || increaseContrast ? 0.68 : 0.42
    }

    /// Only the focused space is elongated. In a densely packed strip the mark stays inside its own cell.
    public static func indicatorSize(selected: Bool, squeezed: Bool, availableWidth: CGFloat) -> CGSize {
        let diameter: CGFloat = squeezed ? 4 : 6
        let idealWidth: CGFloat = selected ? (squeezed ? 12 : 16) : diameter
        let width = min(idealWidth, max(0, availableWidth - 1))
        return CGSize(width: width, height: min(diameter, selected ? width / 2 : width))
    }
}
