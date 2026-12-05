#if canImport(CoreGraphics)
import CoreGraphics
#else
import Foundation
#endif
import ArgoCore
import Foundation
import Testing

/// The sidebar space marks and their independent pointer targets.
struct SpaceDockTests {
    /// A 300 pt sidebar leaves 217 pt between the Library and + buttons.
    static let room: CGFloat = 217

    /// Arc's widths with 4, 12, 16 and 22 spaces (31 Oct 2026): 34 pt each until the share drops
    /// under 22, then the open space keeps 22 and the rest split what is left in half points.
    @Test func cellWidthsMatchArc() {
        #expect(SpaceDock.widths(count: 4, open: 1, room: Self.room) == [34, 34, 34, 34])
        #expect(SpaceDock.widths(count: 12, open: 0, room: Self.room) == [22] + Array(repeating: 17.5, count: 11))
        #expect(Set(SpaceDock.widths(count: 16, open: 3, room: Self.room)) == [22, 13])
        #expect(Set(SpaceDock.widths(count: 22, open: 21, room: Self.room)) == [22, 9])
        #expect(SpaceDock.widths(count: 1, open: 0, room: 10) == [10], "one space is never squeezed")
        #expect(SpaceDock.widths(count: 0, open: nil, room: Self.room).isEmpty)
    }

    @Test func squeezedOnlyBelowTheOpenCellsWidth() {
        #expect(!SpaceDock.isSqueezed(count: 9, room: Self.room), "9 spaces get 24 pt each")
        #expect(SpaceDock.isSqueezed(count: 10, room: Self.room), "10 spaces would get 21.5 pt")
        #expect(!SpaceDock.isSqueezed(count: 1, room: 5))
    }

    @Test(.bug(id: 252))
    func workspaceFocusElongatesOnlyTheSelectedMark() {
        #expect(SpaceDock.indicatorSize(selected: false, squeezed: false, availableWidth: 34) == CGSize(width: 6, height: 6))
        #expect(SpaceDock.indicatorSize(selected: true, squeezed: false, availableWidth: 34) == CGSize(width: 16, height: 6))
        #expect(SpaceDock.indicatorSize(selected: false, squeezed: true, availableWidth: 22) == CGSize(width: 4, height: 4))
        #expect(SpaceDock.indicatorSize(selected: true, squeezed: true, availableWidth: 17.5) == CGSize(width: 12, height: 4))
    }

    @Test(.bug(id: 252))
    func aHoveredSqueezedSpaceKeepsItsPointerTargetWhileFocusKeepsThePill() {
        let open = 0, hovered = 2
        #expect(SpaceDock.wide(open: open, hovered: nil) == open)
        let wide = SpaceDock.wide(open: open, hovered: hovered)
        #expect(wide == hovered)
        let widths = SpaceDock.widths(count: 12, open: wide, room: Self.room)
        #expect(widths == [17.5, 17.5, 22] + Array(repeating: 17.5, count: 9))
        let marks = widths.enumerated().map { SpaceDock.indicatorSize(selected: $0.offset == open, squeezed: true, availableWidth: $0.element) }
        #expect(marks.filter { $0.width > $0.height } == [CGSize(width: 12, height: 4)])
        #expect(marks[hovered] == CGSize(width: 4, height: 4))
    }

    @Test(.bug(id: 252))
    func selectedInkRemainsDistinctWhenAnotherSpaceIsHovered() {
        let idle = SpaceDock.indicatorOpacity(selected: false, emphasized: false, increaseContrast: false)
        let hovered = SpaceDock.indicatorOpacity(selected: false, emphasized: true, increaseContrast: false)
        let selected = SpaceDock.indicatorOpacity(selected: true, emphasized: false, increaseContrast: false)
        #expect(idle < hovered && hovered < selected)
        #expect(SpaceDock.indicatorOpacity(selected: true, emphasized: false, increaseContrast: true) == 1)
        #expect(SpaceDock.indicatorOpacity(selected: false, emphasized: false, increaseContrast: true) > idle)
    }

    @Test(.bug(id: 252))
    func evenTheNarrowestSelectionStaysInsideItsCell() {
        for width: CGFloat in [0, 1, 4, 5, 10] {
            let pill = SpaceDock.indicatorSize(selected: true, squeezed: true, availableWidth: width)
            let dot = SpaceDock.indicatorSize(selected: false, squeezed: true, availableWidth: width)
            #expect(dot.width == dot.height && dot.width <= width)
            #expect(pill.width <= width && pill.width >= 2 * pill.height)
        }
    }
}
