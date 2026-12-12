import ArgoCore
import Foundation

/// The Mac's View ▸ Privacy Snapshot (ArgoPrivacySnapshot): what protects the page shown, at the moment it is asked.
/// Windows leaves out what it doesn't have yet: fingerprinting protection, and Global Privacy Control and site
/// warnings, which come from the Mac's own extensions.
public enum PrivacySnapshot {
    static let notOnWindows: Set<String> = ["Fingerprinting protection", "Global Privacy Control"]

    /// The host on the first line, then a line for each row: "d\t<label>\t<value>" (the page) or
    /// "p\t<label>\t<value>" (privacy preferences).
    public static func lines(address: String, isPrivate: Bool, settings json: String?) -> String {
        let snapshot = ArgoPrivacySnapshot(address: address, engine: .chromium, isPrivate: isPrivate,
                                           settings: settingsLoaded(json).settings, gpc: .unknown)
        var lines = [snapshot.host]
        lines += snapshot.details.map { "d\t\($0.label)\t\($0.value)" }
        lines += snapshot.preferences.filter { !notOnWindows.contains($0.label) }.map { "p\t\($0.label)\t\($0.value)" }
        return lines.joined(separator: "\n")
    }
}

/// Privacy Snapshot (ABI 53): the rows for the page at `address` by `settings` (settings.json, null for none).
@_cdecl("argo_core_privacy_snapshot")
public func argo_core_privacy_snapshot(_ settings: UnsafePointer<CChar>?, _ address: UnsafePointer<CChar>?,
                                       _ isPrivate: Int32) -> UnsafeMutablePointer<CChar> {
    returned(PrivacySnapshot.lines(address: string(address), isPrivate: isPrivate != 0,
                                   settings: settings.map { String(cString: $0) }))
}
