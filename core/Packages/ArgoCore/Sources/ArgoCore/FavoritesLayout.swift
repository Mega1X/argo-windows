#if canImport(CoreGraphics)
import CoreGraphics
#else
import Foundation
#endif

/// Where a space's favorite tiles go in a grid `width` points wide (the sidebar less 8 pt each side).
///
/// At most as many columns (up to four) as keep a tile at least as wide as it is tall (47 pt),
/// then the fewest that need no more rows: one favorite fills the row, five go 3 + 2, nine 3 × 3,
/// four at 200 pt 2 × 2 (#29). A short last row keeps the tile width, from the left.
public struct FavoritesLayout: Equatable {
    public static let tileHeight: CGFloat = 47
    public static let gap: CGFloat = 8

    public enum Density { case standard, compact }
    public let count: Int
    public let width: CGFloat
    public let rowHeight: CGFloat
    public let spacing: CGFloat

    public init(count: Int, width: CGFloat, density: Density = .standard) {
        self.count = count
        self.width = width
        rowHeight = density == .compact ? 44 : Self.tileHeight
        spacing = density == .compact ? 6 : Self.gap
    }

    public var columns: Int {
        // Spelled out: Swift 6.3 on Windows times out type-checking the one-line closure.
        let widest = (1...4).last { (n: Int) -> Bool in
            let tile: CGFloat = (width - CGFloat(n - 1) * spacing) / CGFloat(n)
            return tile >= rowHeight
        } ?? 1
        guard count > 0 else { return widest }
        let rows = (count + widest - 1) / widest
        return (count + rows - 1) / rows
    }

    public var rows: Int { (count + columns - 1) / columns }

    public var tileWidth: CGFloat { (width - CGFloat(columns - 1) * spacing) / CGFloat(columns) }

    /// The tiles' height, 0 with no favorites.
    public var gridHeight: CGFloat {
        rows == 0 ? 0 : CGFloat(rows) * rowHeight + CGFloat(rows - 1) * spacing
    }

    public func frame(at index: Int) -> CGRect {
        let n = columns, cw = tileWidth
        let r = index / n, c = index % n
        // Each tile on a half point (84.75 → 85 at 347 pt).
        let x = (CGFloat(c) * (cw + spacing) * 2).rounded() / 2
        return CGRect(x: x, y: CGFloat(r) * (rowHeight + spacing), width: cw, height: rowHeight)
    }

    /// The slot a tile dragged over the grid would land in: the one under `point`, a gap going to
    /// the nearer side, a point past the last tile to the last slot (#176). This grid counts the
    /// open slot among its tiles.
    public func slot(at point: CGPoint) -> Int {
        guard count > 0 else { return 0 }
        let row = min(max(Int(((point.y + spacing / 2) / (rowHeight + spacing)).rounded(.down)), 0), rows - 1)
        let column = min(max(Int(((point.x + spacing / 2) / (tileWidth + spacing)).rounded(.down)), 0), columns - 1)
        return min(row * columns + column, count - 1)
    }

    /// Where the tile at `index` goes while slot `open` is held for a drop: the tiles from the
    /// open slot on move one slot along, so the grid reads as if the dragged tile were in it.
    public static func slot(ofTile index: Int, opening open: Int?) -> Int {
        guard let open, index >= open else { return index }
        return index + 1
    }
}
