import ArgoCore
import Foundation

/// The quiet line under "Block ads and trackers" (the Mac's BlockingSavingsStore): what the blocker kept from loading,
/// kept as numbers in blocking-savings.json on this PC only. The shell counts what it stopped by type, never where it
/// was going, and hands over what is new since it last did.
public enum BlockedSavingsLine {
    struct File: Codable {
        var savings: BlockedSavings
    }

    /// blocking-savings.json's text with `counts` added (nil: nothing to write), and the line ("" until something was
    /// blocked). `counts` is "8=12 16=3": the Mac engine's type bits and how many of each.
    public static func adding(_ counts: String, to json: String?, now: Date) -> (json: String?, line: String) {
        let saved = json.flatMap { try? JSONDecoder().decode(File.self, from: Data($0.utf8)) }?.savings
        var new: [Int: Int] = [:]
        for part in counts.split(separator: " ") {
            let pair = part.split(separator: "=").compactMap { Int($0) }
            if pair.count == 2, pair[1] > 0 { new[pair[0], default: 0] += pair[1] }
        }
        guard !new.isEmpty else { return (nil, saved?.line() ?? "") }
        let next = (saved ?? BlockedSavings(since: now)).adding(new)
        let data = try? JSONEncoder().encode(File(savings: next))
        return (data.map { String(decoding: $0, as: UTF8.self) }, next.line() ?? "")
    }
}

/// ABI 112: the line, a newline, and blocking-savings.json's new text ("" when it stays as it is).
@_cdecl("argo_core_blocked_savings")
public func argo_core_blocked_savings(_ json: UnsafePointer<CChar>?, _ counts: UnsafePointer<CChar>?, _ now: Double)
    -> UnsafeMutablePointer<CChar> {
    let kept = BlockedSavingsLine.adding(string(counts), to: json.map { String(cString: $0) }, now: Date(timeIntervalSince1970: now))
    return returned(kept.line + "\n" + (kept.json ?? ""))
}
