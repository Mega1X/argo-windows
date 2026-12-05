import Foundation

/// Matches hostnames only. The private navigation path never stores the page address.
public struct ArgoThreatCatalog: Decodable {
    public struct Source: Decodable {
        public let category: String
        public let source: String
        public let reportURL: URL
        public let domains: Set<String>
    }
    public struct Match {
        public let hostname: String
        public let category: String
        public let source: String
        public let reportURL: URL?
        public let selfTest: Bool
    }
    private let sources: [Source]
    private let selfTests: [String:String]

    public func match(_ address: String) -> Match? {
        guard let url = URL(string: address), ["http","https"].contains(url.scheme?.lowercased() ?? ""),
              var host = url.host?.lowercased() else { return nil }
        if host.hasSuffix(".") { host.removeLast() }
        guard !host.isEmpty, host.utf8.count <= 253 else { return nil }
        var candidate = host[...]
        while candidate.contains(".") {
            if let check = selfTests.first(where: { $0.value == candidate }) {
                return Match(hostname: host, category: check.key, source: "Argo local warning check", reportURL: nil, selfTest: true)
            }
            if let source = sources.first(where: { $0.domains.contains(String(candidate)) }) {
                let report = source.reportURL
                let safeReport = report.scheme == "https" && report.host != nil && report.user == nil && report.password == nil
                return Match(hostname: host, category: source.category, source: source.source, reportURL: safeReport ? report : nil, selfTest: false)
            }
            candidate = candidate.drop { $0 != "." }.dropFirst()
        }
        return nil
    }
}
