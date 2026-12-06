import ArgoCore
import Foundation
import Testing

struct BlockedSavingsTests {
    private let start = Date(timeIntervalSince1970: 1_764_547_200) // 1 Dec 2025, 00:00 UTC
    private var utc: Calendar { var c = Calendar(identifier: .gregorian); c.timeZone = TimeZone(identifier: "UTC")!; return c }

    @Test func nothingBlockedShowsNoLine() {
        #expect(BlockedSavings(since: start).line() == nil)
    }

    @Test func countsAddUpByType() {
        let s = BlockedSavings(since: start).adding([8: 10, 16: 5, 256: 0])
        #expect(s.requests == 15)
        #expect(s.bytes == 10 * BlockedSavings.Kind.script.bytes + 5 * BlockedSavings.Kind.image.bytes)
        #expect(abs(s.seconds - 15 * BlockedSavings.secondsPerRequest) < 1e-9)
    }

    @Test func anUnknownTypeCountsAsOther() {
        let s = BlockedSavings(since: start).adding([1 << 20: 2])
        #expect(s.requests == 2 && s.bytes == 2 * BlockedSavings.Kind.other.bytes)
    }

    @Test func deltasSurviveARelaunch() {
        #expect(BlockedSavings.delta(from: [8: 10], to: [8: 14, 16: 3]) == [8: 4, 16: 3])
        // The engine's counts restart at launch: what it has now is all new.
        #expect(BlockedSavings.delta(from: [8: 10], to: [8: 2]) == [8: 2])
    }

    @Test func theLineIsShortAndCalm() throws {
        let s = BlockedSavings(since: start).adding([8: 1_204])
        let line = try #require(s.line(locale: Locale(identifier: "en_US"), calendar: utc))
        #expect(line.hasPrefix("1,204 requests kept from loading since Dec 1"))
        #expect(line.contains("MB") && line.contains("seconds") && !line.contains("!"))
        let one = try #require(BlockedSavings(since: start).adding([256: 1]).line(locale: Locale(identifier: "en_US"), calendar: utc))
        #expect(one.hasPrefix("1 request kept"))
    }

    @Test func roundTrips() throws {
        let s = BlockedSavings(since: start).adding([8: 3])
        #expect(try JSONDecoder().decode(BlockedSavings.self, from: JSONEncoder().encode(s)) == s)
    }
}
