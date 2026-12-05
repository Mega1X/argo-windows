import Foundation

/// Only folders created by the browser can enter the deferred cleanup queue.
public enum ArgoProfileFolder {
    /// A fixture shares the signed application identity, but gets its own persisted preferences.
    /// The Chromium application also keeps ordinary preferences apart from its WebKit predecessor.
    nonisolated(unsafe) public static let preferences: UserDefaults = {
        let id = Bundle.main.bundleIdentifier ?? ""
        let local = Bundle.main.object(forInfoDictionaryKey: "ArgoChromiumLocalBuild") as? Bool == true
        let outer = id == "com.argobrowser.Argo" && local
        let native = id == "com.argobrowser.Argo.Workspace" && local
        let development = ["com.argobrowser.Argo.BaseDevelopment", "com.argobrowser.Argo.BaseDevelopment.Workspace"].contains(id)
        guard outer || native || development else { return .standard }
        let domain = outer ? id + ".Chromium" : id
        if let name = ProcessInfo.processInfo.environment["ARGO_BASE_TEST_PROFILE"] {
            guard isFixtureName(name), let suite = UserDefaults(suiteName: domain + ".Fixture." + name) else { exit(EX_USAGE) }
            return suite
        }
        if outer {
            guard let suite = UserDefaults(suiteName: domain) else { exit(EX_CONFIG) }
            return suite
        }
        return .standard
    }()

    public static func isFixtureName(_ name: String) -> Bool {
        (1...64).contains(name.utf8.count) && name.utf8.allSatisfy {
            (65...90).contains($0) || (97...122).contains($0) || (48...57).contains($0) || $0 == 45 || $0 == 95
        }
    }

    /// The packaged Chromium bridge forwards process arguments to Chrome. The local browser
    /// accepts documents, web links and its two named helper modes. External debugging
    /// switches never reach the engine on an ordinary launch.
    public static func acceptsLocalLaunch(_ arguments: [String], fixture: Bool, filterOrigin: String, mcpSocket: String) -> Bool {
        if arguments.first == filterOrigin { return true } // The host reads only its validated filter directory.
        if arguments.first == "--mcp" { return arguments == ["--mcp", mcpSocket] }
        var remaining = arguments[...]
        if fixture, remaining.starts(with: ["-ApplePersistenceIgnoreState", "YES"]) { remaining = remaining.dropFirst(2) }
        let fixtureFlags: Set<String> = [
            "--disable-backgrounding-occluded-windows", "--disable-background-networking", "--disable-component-update",
            "--disable-sync", "--mute-audio", "--host-resolver-rules=MAP * ~NOTFOUND, EXCLUDE 127.0.0.1"
        ]
        return remaining.allSatisfy { value in
            if fixture && fixtureFlags.contains(value) { return true }
            if value.hasPrefix("-psn_") { return value.dropFirst(5).allSatisfy { $0.isNumber || $0 == "_" } }
            if value.hasPrefix("/") { return true }
            guard let url = URL(string: value), let scheme = url.scheme?.lowercased() else { return false }
            return ["http", "https", "file"].contains(scheme)
        }
    }

    public static func isRemovable(_ name: String) -> Bool {
        let prefix = "Profile "
        guard name.hasPrefix(prefix) else { return false }
        let identifier = String(name.dropFirst(prefix.count))
        if let id = UUID(uuidString: identifier) {
            return id.uuidString.caseInsensitiveCompare(identifier) == .orderedSame
        }
        // Older Chromium archives use numbered profiles.
        return (1...12).contains(identifier.utf8.count) && identifier.utf8.allSatisfy { (48...57).contains($0) }
    }
}
