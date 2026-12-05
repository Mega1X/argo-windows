import Foundation

/// The rules file the engine's own matcher reads (`Sources/ArgoEngine/ArgoNetworkFilter.h`), so filter
/// lists are matched in Chromium's request path itself: a blocked request never leaves the Mac, and there is
/// no 30,000-rule limit. One rule a line, tab-separated:
///
///     action priority types party flags request-domains excluded-request-domains initiator-domains
///     excluded-initiator-domains resource url-filter
///
/// action `b` block, `a` allow, `A` allowAllRequests, `r` redirect, `R` redirect only what another rule
/// blocks; types a decimal mask in the header's order; party 0 any, 1 first, 3 third; flags `c` for
/// case-sensitive or `-`; lists comma-separated or `-`.
public enum NetworkFilterFile {
    public static let header = "! argo-network-rules 1"

    /// Resource types in the engine's bit order (cra_filter::Type).
    static let typeBits = ["main_frame", "sub_frame", "stylesheet", "script", "image", "font", "object",
                           "xmlhttprequest", "ping", "media", "websocket", "other"]
    static let allTypes = (1 << typeBits.count) - 1

    /// The stand-ins Argo ships (cra_filter::FindResource), and the names lists use for them.
    public static let resources: [String: String] = [
        "noop.js": "noop.js", "noopjs": "noop.js", "abp-resource:blank-js": "noop.js", "blank-js": "noop.js",
        "noop.txt": "noop.txt", "nooptext": "noop.txt", "blank-text": "noop.txt",
        "noop.html": "noop.html", "noopframe": "noop.html", "blank-html": "noop.html",
        "noop.css": "noop.css", "blank-css": "noop.css",
        "noop.json": "noop.json", "noopjson": "noop.json",
        "1x1.gif": "1x1.gif", "1x1-transparent.gif": "1x1.gif", "2x2.png": "1x1.gif", "3x2.png": "1x1.gif",
        "32x32.png": "1x1.gif", "1x1-transparent-gif": "1x1.gif",
        "google-analytics_analytics.js": "google-analytics.js", "google-analytics.com/analytics.js": "google-analytics.js",
        "googletagmanager_gtm.js": "googletagmanager.js", "googletagmanager.com/gtm.js": "googletagmanager.js",
        "googletagservices_gpt.js": "googletag.js", "googletagservices.com/gpt.js": "googletag.js",
    ]

    public static func resourceName(_ listName: String) -> String? { resources[listName.lowercased()] }

    static func mask(_ c: DesktopNetworkRules.Condition) -> Int {
        func bits(_ names: [String]) -> Int {
            names.reduce(0) { $0 | (typeBits.firstIndex(of: $1).map { 1 << $0 } ?? 0) }
        }
        if let only = c.resourceTypes { return bits(only) }
        if let excluded = c.excludedResourceTypes { return allTypes & ~bits(excluded) }
        return allTypes & ~1 // as Chromium: everything but the page itself
    }

    static func line(_ rule: DesktopNetworkRules.Rule) -> String? {
        let action: String
        switch rule.action.type {
        case "block": action = "b"
        case "allow": action = "a"
        case "allowAllRequests": action = "A"
        case "redirect": action = "r"
        case "redirectIfBlocked": action = "R"
        default: return nil
        }
        let c = rule.condition
        func list(_ names: [String]?) -> String {
            guard let names, !names.isEmpty else { return "-" }
            return names.joined(separator: ",")
        }
        let party = c.domainType == "thirdParty" ? "3" : c.domainType == "firstParty" ? "1" : "0"
        let filter = c.urlFilter ?? ""
        guard !filter.contains("\t"), !filter.contains("\n") else { return nil }
        return [action, String(rule.priority), String(mask(c)), party, c.isUrlFilterCaseSensitive == true ? "c" : "-",
                list(c.requestDomains), "-", list(c.initiatorDomains), list(c.excludedInitiatorDomains),
                rule.resource ?? "-", filter].joined(separator: "\t")
    }

    /// The whole file: the list rules, then the per-site pauses (allowAllRequests at the top priority).
    public static func text(rules: [DesktopNetworkRules.Rule], siteExceptions: [DesktopNetworkRules.Rule]) -> String {
        ([header] + (rules + siteExceptions).compactMap(line)).joined(separator: "\n") + "\n"
    }
}
