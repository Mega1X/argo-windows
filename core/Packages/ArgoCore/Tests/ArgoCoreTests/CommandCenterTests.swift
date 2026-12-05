#if canImport(CoreGraphics)
import CoreGraphics
#else
import Foundation
#endif
@testable import ArgoCore
import Testing

struct CommandCenterTests {
    @Test func destinationAvailability() {
        typealias Destination = CommandCenterDestination
        func destinations(page: Bool = true, current: Bool = true, capacity: Bool = true,
                          sameSpace: Bool = true, alreadyShown: Bool = false) -> [Destination] {
            Destination.available(hasPage: page, hasCurrentPage: current, canAddPane: capacity,
                                  tabInSameSpace: sameSpace, isCurrentOrExistingPane: alreadyShown)
        }
        #expect(destinations() == [.background, .alongside])
        #expect(destinations(page: false).isEmpty)
        #expect(destinations(current: false) == [.background])
        #expect(destinations(capacity: false) == [.background])
        #expect(destinations(sameSpace: false) == [.background])
        #expect(destinations(alreadyShown: true) == [.background])
    }

    @Test func retainedAndRemovedSelections() {
        #expect(CommandCenterSelection.refreshed(indexOfPrevious: 3, explicit: true) == 3)
        #expect(CommandCenterSelection.refreshed(indexOfPrevious: nil, explicit: false) == 0)
        let missing = CommandCenterSelection.refreshed(indexOfPrevious: nil, explicit: true)
        #expect(missing == -1)
        #expect(CommandCenterSelection.moved(from: missing, by: 1, count: 5) == 0)
        #expect(CommandCenterSelection.moved(from: missing, by: -1, count: 5) == 4)
        #expect(CommandCenterSelection.moved(from: 4, by: 1, count: 5) == 0)
        #expect(CommandCenterSelection.moved(from: 0, by: -1, count: 5) == 4)
        #expect(CommandCenterSelection.moved(from: 0, by: 1, count: 0) == -1)
    }

    @Test func preparedScoreMatchesStringReference() {
        let keys = [
            CommandBarScore.Key(title: "react hooks guide", url: "docs.example/hooks", host: "docs.example"),
            CommandBarScore.Key(title: "café crème", url: "exemple.fr", host: "exemple.fr"),
            CommandBarScore.Key(title: "東京 cafés", url: "tokyo.example", host: "tokyo.example"),
        ]
        for text in ["react", "hooks guide", "react -", "rhg", "crè", "café", "東京", "docs.ex", "nonexistent"] {
            let query = CommandBarScore.Query(text)
            for key in keys {
                #expect(CommandBarScore.score(query, key) == CommandBarScore.stringScore(text, key))
            }
        }
    }

    @Test func commandCenterWindowPlacement() {
        for window in [CGRect(x: -730, y: 0, width: 640, height: 420),
                       CGRect(x: 87, y: 103, width: 1150, height: 900)] {
            let full = CommandCenterLayout.frame(in: window, rows: CommandBarRowWindow.visibleRows)
            #expect(full.width <= 600)
            // The quiet bar: a 52 pt field, five 40 pt rows that touch, 6 pt above and below them, no footer.
            #expect(full.height == 264)
            #expect(full.midX == window.midX)
            #expect(window.contains(full))
            #expect(full.maxY > window.midY)
            for count in 0...CommandBarRowWindow.visibleRows {
                let panel = CommandCenterLayout.frame(in: window, rows: count)
                #expect(panel.maxY == full.maxY)
                #expect(panel.width == full.width)
                #expect(panel.height == CommandCenterLayout.height(rows: count))
                #expect(window.contains(panel))
            }
        }
        let narrow = CGRect(x: 0, y: 0, width: 300, height: 420)
        let panel = CommandCenterLayout.frame(in: narrow, rows: 3)
        #expect(panel.minX >= 16)
        #expect(panel.midX == narrow.midX)
    }
}
