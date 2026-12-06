import Foundation

/// Captured browser metadata only. The original address is discarded after extracting its host and scheme.
public struct ArgoPrivacySnapshot: Equatable, Sendable {
    public struct Row: Equatable, Sendable {
        public let label: String
        public let value: String
    }

    public enum ProfilePreference: String, Sendable {
        case enabled = "Enabled in profile"
        case disabled = "Off in profile"
        case privateDisabled = "Off in private windows"
        case unknown = "Unverified"
    }

    public let host: String
    public let details: [Row]
    public let preferences: [Row]

    public init(address: String, engine: PageEngine, isPrivate: Bool, settings: AppSettings, gpc: ProfilePreference) {
        let url = URLComponents(string: address)
        let scheme = url?.scheme?.lowercased()
        let isWeb = scheme == "https" || scheme == "http"
        let hostname = AppSettings.filterHost(address)
        self.host = hostname.flatMap { $0.isEmpty ? nil : $0 } ?? (scheme == "file" ? "Local file" : "Browser page")
        let transport: String
        switch scheme {
        case "https": transport = "HTTPS"
        case "http": transport = "HTTP"
        case "file": transport = "Local file"
        default: transport = "No web transport"
        }
        details = [
            Row(label: "Address scheme", value: transport),
            Row(label: "Page engine", value: engine == .chromium ? "Chromium" : "WebKit"),
            Row(label: "Browsing mode", value: isPrivate ? "Private" : "Standard")
        ]
        guard engine == .chromium, isWeb, let hostname else { preferences = []; return }
        let filter: String
        if settings.pausedFilterHosts?.contains(hostname) == true { filter = "Paused on this host" }
        else { filter = settings.hasActiveBlockFilters ? "Enabled" : "Off" }
        preferences = [
            Row(label: "Filter lists", value: filter),
            Row(label: "Prefer HTTPS", value: settings.httpsOnly ? "On" : "Off"),
            Row(label: "Fingerprinting protection", value: settings.fingerprintingProtection ? "On" : "Off"),
            Row(label: "Global Privacy Control", value: gpc.rawValue)
        ]
    }

    public static func siteWarningCoverage(engine: PageEngine, isPrivate: Bool, guardState: ProfilePreference) -> String {
        if engine == .webKit { return "WebKit checks listed domains for top-level navigation actions. Redirect coverage is limited." }
        if guardState == .enabled { return "Argo checks top-level Chromium network requests and redirects against bundled threat lists." }
        if isPrivate { return "Argo checks private navigation starts. To check network redirects here, allow Argo Site Warnings in Incognito under Extensions." }
        if guardState == .disabled { return "Argo Site Warnings is off in this profile." }
        return "Argo could not verify the site-warning extension in this profile."
    }

    // Chromium's live extension preferences. A packaged manifest alone cannot establish extension state.
    public static func profilePreference(record: [String: Any]?, isPrivate: Bool) -> ProfilePreference {
        guard let record else { return .unknown }
        let state = record["state"] as? Int
        let reasons = record["disable_reasons"] as? [Int]
        let reasonMask = record["disable_reasons"] as? Int
        if state == 0 || reasons?.contains(where: { $0 != 0 }) == true || (reasonMask ?? 0) != 0 { return .disabled }
        if isPrivate && (record["incognito"] as? Bool) != true { return .privateDisabled }
        guard state == 1 || reasons?.isEmpty == true || reasonMask == 0 else { return .unknown }
        return .enabled
    }
}
