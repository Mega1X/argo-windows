import Foundation

/// The quiet line under "Block ads and trackers": how much the blocker kept from loading, kept on this Mac only.
/// The engine counts what it stopped by resource type (`ArgoEngineRuntime.blockedRequestCounts`, never the
/// addresses); the bytes and time are estimates at the low end of Argo's own measurement on the 30 bench sites
/// (scripts/perf/lookout_bench.py with blocking off and on, docs/speed.md "Next-gen batch"): pages loaded 90–460 KB
/// less and finished 20–240 ms sooner with 6–13 fewer requests, so roughly 14–35 KB and 2–20 ms a blocked request.
public struct BlockedSavings: Codable, Equatable, Sendable {
    /// Requests stopped since `since`.
    public private(set) var requests: Int = 0
    /// Estimated bytes that never came over the network.
    public private(set) var bytes: Double = 0
    /// Estimated seconds of page loading saved.
    public private(set) var seconds: Double = 0
    public private(set) var since: Date

    public init(since: Date) { self.since = since }

    /// The engine's resource types (cra_filter::Type bits), and the measured average a blocked one weighs.
    public enum Kind: Int, CaseIterable, Sendable {
        case subFrame = 2, stylesheet = 4, script = 8, image = 16, font = 32, object = 64, xhr = 128, ping = 256,
             media = 512, webSocket = 1024, other = 2048

        /// Bytes a request of this kind weighed on the bench sites with blocking off (median of the blocked ones).
        public var bytes: Double {
            switch self {
            case .script: return Self.measured.script
            case .subFrame: return Self.measured.frame
            case .image, .media, .object: return Self.measured.image
            case .stylesheet, .font: return Self.measured.style
            case .xhr, .ping, .webSocket, .other: return Self.measured.beacon
            }
        }

        /// Per kind, below the bench's 14–35 KB average a request (docs/speed.md); a change to the bench updates these.
        static let measured = (script: 21_000.0, frame: 14_000.0, image: 3_000.0, style: 8_000.0, beacon: 600.0)
    }

    /// Seconds of loading saved for each blocked request: the low end of the same bench's 2–20 ms.
    public static let secondsPerRequest = 0.004

    /// Adds what the engine counted since the last call. `counts` is by type bit; unknown types count as `other`.
    public func adding(_ counts: [Int: Int]) -> BlockedSavings {
        var next = self
        for (bit, count) in counts where count > 0 {
            let kind = Kind(rawValue: bit) ?? .other
            next.requests += count
            next.bytes += Double(count) * kind.bytes
            next.seconds += Double(count) * Self.secondsPerRequest
        }
        return next
    }

    /// The counts added since `before`, from the engine's totals since launch (which restart at 0 each launch).
    public static func delta(from before: [Int: Int], to now: [Int: Int]) -> [Int: Int] {
        var out: [Int: Int] = [:]
        for (bit, count) in now {
            let previous = before[bit] ?? 0
            out[bit] = count >= previous ? count - previous : count
        }
        return out
    }

    /// "1,204 requests kept from loading since 1 Dec, about 38 MB and 2 minutes." Nil until something was blocked.
    public func line(locale: Locale = .current, calendar: Calendar = .current) -> String? {
        guard requests > 0 else { return nil }
        let number = NumberFormatter()
        number.numberStyle = .decimal
        number.locale = locale
        let count = number.string(from: NSNumber(value: requests)) ?? String(requests)
        let dates = DateFormatter()
        dates.locale = locale
        dates.calendar = calendar
        dates.timeZone = calendar.timeZone
        dates.setLocalizedDateFormatFromTemplate("MMMd")
        let date = dates.string(from: since)
        let noun = requests == 1 ? "request" : "requests"
        return "\(count) \(noun) kept from loading since \(date), about \(Self.size(bytes)) and \(Self.duration(seconds))."
    }

    static func size(_ bytes: Double) -> String {
        if bytes >= 1e9 { return String(format: "%.1f GB", bytes / 1e9) }
        if bytes >= 1e6 { return "\(Int((bytes / 1e6).rounded())) MB" }
        return "\(max(1, Int((bytes / 1e3).rounded()))) KB"
    }

    static func duration(_ seconds: Double) -> String {
        if seconds >= 3_600 {
            let hours = seconds / 3_600
            return hours < 10 ? String(format: "%.1f hours", hours) : "\(Int(hours.rounded())) hours"
        }
        if seconds >= 90 { return "\(Int((seconds / 60).rounded())) minutes" }
        if seconds >= 1.5 { return "\(Int(seconds.rounded())) seconds" }
        return "a second"
    }
}
