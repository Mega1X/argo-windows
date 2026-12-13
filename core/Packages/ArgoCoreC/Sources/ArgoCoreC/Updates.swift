import ArgoCore
import Foundation

/// Check for Updates on Windows (the Mac's App ▸ Check for Updates…). Each release publishes `argo-update.json` beside
/// ArgoSetup.exe: `{"version": "0.1.2", "setup": "<address of ArgoSetup.exe>", "sha256": "<its SHA-256>"}`. Argo reads
/// the feed, downloads a newer installer from the feed's own host, keeps it only when its SHA-256 matches, and runs it
/// when Argo quits (or at once, for Restart to Update). Nothing but the feed and the installer is fetched, with no
/// cookies or credentials.
public enum WindowsUpdate {
    public struct Release: Equatable, Sendable {
        public var version: String
        public var setup: String
        public var sha256: String
    }

    public enum Step: String, Sendable {
        /// A newer release: its installer downloads.
        case newer
        /// This copy is the newest (or newer than the feed's).
        case current
        /// A build from source (version "dev"): it doesn't update.
        case source
        /// The feed couldn't be fetched or read, or names an installer Argo won't fetch.
        case unreadable
    }

    /// A day between the checks Argo makes on its own.
    public static let interval: Int64 = 24 * 3600 * 1000

    /// The release a feed names, when everything about it is as it must be: a numbered version, a 64-digit SHA-256 and
    /// an installer on the feed's own host over HTTPS (plain HTTP only on this PC's loopback, for the build's check).
    public static func release(feed json: String, feedAddress: String) -> Release? {
        guard let data = json.data(using: .utf8),
              let object = try? JSONSerialization.jsonObject(with: data) as? [String: Any],
              let version = object["version"] as? String, parts(version) != nil,
              let setup = object["setup"] as? String,
              let sha = (object["sha256"] as? String)?.lowercased(), sha.count == 64,
              sha.allSatisfy({ $0.isHexDigit && ($0.isNumber || ("a"..."f").contains($0)) }),
              fetchable(setup, from: feedAddress) else { return nil }
        return Release(version: trimmed(version), setup: setup, sha256: sha)
    }

    /// Whether Argo fetches `address` for a feed at `feed`: the feed itself over HTTPS (or loopback HTTP), and an
    /// installer only from the feed's own scheme and host.
    public static func fetchable(_ address: String, from feed: String) -> Bool {
        guard let feedURL = URLComponents(string: feed), let url = URLComponents(string: address),
              secure(feedURL), secure(url) else { return false }
        return url.scheme?.lowercased() == feedURL.scheme?.lowercased() &&
            url.host?.lowercased() == feedURL.host?.lowercased()
    }

    static func secure(_ url: URLComponents) -> Bool {
        guard url.user == nil, url.password == nil, let host = url.host?.lowercased(), !host.isEmpty else { return false }
        switch url.scheme?.lowercased() {
        case "https": return true
        case "http": return host == "127.0.0.1" || host == "localhost" || host == "[::1]" || host == "::1"
        default: return false
        }
    }

    public static func step(release: Release?, current: String) -> Step {
        guard let mine = parts(current) else { return .source }
        guard let release, let theirs = parts(release.version) else { return .unreadable }
        return newer(theirs, than: mine) ? .newer : .current
    }

    /// "0.1.2" or "v0.1.2" as its numbers; nil for anything else ("dev").
    static func parts(_ version: String) -> [Int]? {
        let pieces = trimmed(version).split(separator: ".", omittingEmptySubsequences: false)
        guard !pieces.isEmpty, pieces.count <= 4 else { return nil }
        var numbers: [Int] = []
        for piece in pieces {
            guard !piece.isEmpty, piece.allSatisfy(\.isASCII), piece.allSatisfy(\.isNumber), let n = Int(piece) else { return nil }
            numbers.append(n)
        }
        return numbers
    }

    static func trimmed(_ version: String) -> String {
        let v = version.trimmingCharacters(in: .whitespaces)
        return v.hasPrefix("v") ? String(v.dropFirst()) : v
    }

    static func newer(_ a: [Int], than b: [Int]) -> Bool {
        for i in 0..<max(a.count, b.count) {
            let x = i < a.count ? a[i] : 0, y = i < b.count ? b[i] : 0
            if x != y { return x > y }
        }
        return false
    }

    /// What the window says after a check. A check Argo makes on its own says only "ready" (`downloaded`).
    public static func notice(_ step: Step, version: String) -> String {
        switch step {
        case .newer: return "Downloading Argo \(version)"
        case .current: return "Argo is up to date"
        case .source: return "This copy of Argo was built from source and doesn\u{2019}t update"
        case .unreadable: return "Couldn\u{2019}t check for updates"
        }
    }

    public enum Downloaded: String, Sendable {
        /// Kept: it installs when Argo quits, or at once with Restart to Update.
        case ready
        /// Its SHA-256 isn't the feed's: thrown away.
        case mismatch
        /// It didn't download.
        case failed
    }

    public static func downloaded(expected: String, actual: String) -> Downloaded {
        if actual.isEmpty { return .failed }
        return actual.lowercased() == expected.lowercased() ? .ready : .mismatch
    }

    public static func notice(_ downloaded: Downloaded, version: String) -> String {
        switch downloaded {
        case .ready: return "Argo \(version) is ready. It installs when you quit, or use Restart to Update"
        case .mismatch, .failed: return "The update didn\u{2019}t download. Try again later"
        }
    }

    /// Whether Argo checks on its own now: a day after the last check, or when the clock went back past it.
    public static func due(lastChecked: Int64, now: Int64) -> Bool {
        lastChecked <= 0 || now < lastChecked || now - lastChecked >= interval
    }
}

/// Check for Updates (ABI 60): "step\tversion\tsetup\tsha256\tnotice" for the feed's text (empty when it couldn't be
/// fetched), the feed's address and this copy's version. Version, setup and sha256 only for a readable release.
@_cdecl("argo_core_update_check")
public func argo_core_update_check(_ feed: UnsafePointer<CChar>?, _ feedAddress: UnsafePointer<CChar>?,
                                   _ current: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let release = WindowsUpdate.release(feed: string(feed), feedAddress: string(feedAddress))
    let step = WindowsUpdate.step(release: release, current: string(current))
    let version = release?.version ?? ""
    return returned([step.rawValue, version, release?.setup ?? "", release?.sha256 ?? "",
                     WindowsUpdate.notice(step, version: version)].joined(separator: "\t"))
}

/// The installer downloaded (ABI 60): "step\tnotice" (ready, mismatch or failed) for the feed's SHA-256 and the
/// file's ("" when it didn't download).
@_cdecl("argo_core_update_downloaded")
public func argo_core_update_downloaded(_ version: UnsafePointer<CChar>?, _ expected: UnsafePointer<CChar>?,
                                        _ actual: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let step = WindowsUpdate.downloaded(expected: string(expected), actual: string(actual))
    return returned(step.rawValue + "\t" + WindowsUpdate.notice(step, version: string(version)))
}

/// 1 when Argo checks for updates on its own now (ABI 60), by the last check's time and now, in ms since 1970.
@_cdecl("argo_core_update_due")
public func argo_core_update_due(_ lastChecked: Int64, _ now: Int64) -> Int32 {
    WindowsUpdate.due(lastChecked: lastChecked, now: now) ? 1 : 0
}
