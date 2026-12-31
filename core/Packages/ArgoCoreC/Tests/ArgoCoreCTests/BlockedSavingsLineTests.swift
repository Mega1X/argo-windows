import ArgoCore
import ArgoCoreC
import Foundation
import Testing

/// What the blocker kept from loading, in Settings and in blocking-savings.json.
@Suite struct BlockedSavingsLineTests {
    let now = Date(timeIntervalSince1970: 1_798_700_000)

    @Test func countsAddUpAcrossLaunches() throws {
        let first = BlockedSavingsLine.adding("8=2 16=1", to: nil, now: now)
        #expect(first.line.hasPrefix("3 requests kept from loading since "))
        #expect(first.line.hasSuffix(", about 45 KB and a second."))
        let kept = try #require(first.json)
        let next = BlockedSavingsLine.adding("256=1", to: kept, now: now.addingTimeInterval(86_400 * 40))
        #expect(next.line.hasPrefix("4 requests"))
        // The date stays the first one.
        #expect(next.line.contains(try #require(first.line.components(separatedBy: "since ").last?.components(separatedBy: ", about").first)))
    }

    @Test func nothingBlockedSaysAndWritesNothing() {
        let none = BlockedSavingsLine.adding("", to: nil, now: now)
        #expect(none.line == "" && none.json == nil)
        let kept = BlockedSavingsLine.adding("8=1", to: nil, now: now).json
        let same = BlockedSavingsLine.adding("8=0", to: kept, now: now)
        #expect(same.json == nil && same.line.hasPrefix("1 request kept"))
        // A file that can't be read starts over.
        #expect(BlockedSavingsLine.adding("8=1", to: "{", now: now).line.hasPrefix("1 request kept"))
    }
}
