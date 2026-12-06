#if canImport(CoreGraphics)
import CoreGraphics
#else
import Foundation
#endif

/// Which destinations the selected result can open in its owning browser window.
public enum CommandCenterDestination: String, CaseIterable {
    case background = "Open in Background Tab"
    case alongside = "Open Alongside in Split View"

    public static func available(hasPage: Bool, hasCurrentPage: Bool, canAddPane: Bool,
                                 tabInSameSpace: Bool, isCurrentOrExistingPane: Bool) -> [Self] {
        guard hasPage else { return [] }
        guard hasCurrentPage, canAddPane, tabInSameSpace, !isCurrentOrExistingPane else { return [.background] }
        return [.background, .alongside]
    }
}

public enum CommandCenterSelection {
    /// Keep an explicitly chosen row by identity through asynchronous refreshes. If it vanished, suspend
    /// Return until another deliberate choice or edit, so it cannot silently activate a different result.
    public static func refreshed(indexOfPrevious: Int?, explicit: Bool) -> Int {
        indexOfPrevious ?? (explicit ? -1 : 0)
    }

    public static func moved(from index: Int, by delta: Int, count: Int) -> Int {
        guard count > 0 else { return -1 }
        if index < 0 { return delta < 0 ? count - 1 : 0 }
        return ((index + delta) % count + count) % count
    }
}

/// Point geometry for the standalone Command Center. The field's top edge stays put as results change.
public enum CommandCenterLayout {
    // The quiet floating bar (29 Nov), Argo's own command bar: 600 pt, a 46 pt field inside
    // a 6 pt margin, 40 pt rows that touch, and no footer under them.
    public static let width: CGFloat = 600
    public static let fieldHeight: CGFloat = 52
    public static let guideHeight: CGFloat = 0
    public static let rowHeight: CGFloat = 40
    public static let rowSpacing: CGFloat = 0
    public static let listInset: CGFloat = 6

    public static func height(rows: Int) -> CGFloat {
        let count = max(0, rows)
        let list = count == 0 ? 0 : CGFloat(count) * rowHeight + CGFloat(count - 1) * rowSpacing + 2 * listInset
        return fieldHeight + list + guideHeight
    }

    public static func frame(in window: CGRect, rows: Int) -> CGRect {
        let gutter = min(28, window.width * 0.06)
        let panelWidth = min(width, max(0, window.width - 2 * gutter))
        let panelHeight = height(rows: rows)
        let fullHeight = max(panelHeight, height(rows: CommandBarRowWindow.visibleRows))
        let topInset = min((window.height * 0.18).rounded(), max(0, window.height - fullHeight - 12))
        return CGRect(x: window.midX - panelWidth / 2, y: window.maxY - topInset - panelHeight,
                      width: panelWidth, height: panelHeight)
    }
}
