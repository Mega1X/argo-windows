#if canImport(CoreGraphics)
import CoreGraphics
#else
import Foundation
#endif
import Foundation

/// The actions available after selecting a region of a page to capture.
public enum CaptureMenuLayout {
    public enum Item: Equatable, Sendable {
        case copy, save, message, retake
    }

    public struct Row: Equatable, Sendable {
        public var item: Item
        public var title: String
        public init(_ item: Item, _ title: String) { (self.item, self.title) = (item, title) }
    }

    // Measured: 273 pt wide; the field 12 pt down, 30 pt tall, 10 pt in from both sides; the first
    // row 7.5 pt under it; 40 pt rows; sections 9 pt apart; 5.5 pt under the last row.
    public static let width: CGFloat = 273
    public static let fieldTop: CGFloat = 12
    public static let fieldHeight: CGFloat = 30
    public static let fieldInset: CGFloat = 10
    public static let fieldGap: CGFloat = 7.5
    public static let rowHeight: CGFloat = 40
    public static let sectionGap: CGFloat = 9
    public static let bottom: CGFloat = 5.5
    public static var header: CGFloat { fieldTop + fieldHeight + fieldGap }

    public static func sections(filter: String = "") -> [[Row]] {
        let groups = [
            [Row(.copy, "Copy"), Row(.save, "Save..."), Row(.message, "Send via iMessage...")],
            [Row(.retake, "Retake")],
        ]
        let needle = filter.trimmingCharacters(in: .whitespaces)
        guard !needle.isEmpty else { return groups }
        return groups.map { $0.filter { $0.title.localizedCaseInsensitiveContains(needle) } }
            .filter { !$0.isEmpty }
    }

    /// Whether the action filter, holding the keyboard, keeps a ⌘ key for its text (select all,
    /// paste, cut, undo and ⇧⌘Z redo) rather than the key ending the capture as other ⌘ keys do.
    public static func fieldKeeps(commandKey: String) -> Bool {
        ["a", "v", "x", "z"].contains(commandKey.lowercased())
    }

    public static func height(_ sections: [[Row]]) -> CGFloat {
        let rows = sections.reduce(0) { $0 + $1.count }
        return header + CGFloat(rows) * rowHeight + CGFloat(max(0, sections.count - 1)) * sectionGap + bottom
    }

    /// The row Return runs when none is picked: the first one shown, once something is typed.
    public static func defaultRow(_ sections: [[Row]], filter: String) -> Row? {
        filter.trimmingCharacters(in: .whitespaces).isEmpty ? nil : sections.first?.first
    }
}
