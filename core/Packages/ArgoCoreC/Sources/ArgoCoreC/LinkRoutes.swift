import ArgoCore
import Foundation

/// Air Traffic Control on Windows (the Mac's Settings ▸ Links): where links from other apps open, by routes the person
/// writes, checked in order, with a default for the rest. ExternalLinks follows them; this is the page that edits
/// them. It keeps the whole list and sends it after each change, as hex of
/// `{"default": <place>, "routes": [{"id", "match", "text", "to": <place>}]}`, a place being "recent", "space:<id>",
/// "little" (in the space in use) or "little:<id>".
public enum LinkRoutes {
    struct Route: Codable {
        var id: String
        var match: String
        var text: String
        var to: String
    }

    struct Edited: Codable {
        var `default`: String
        var routes: [Route]
    }

    static func place(_ destination: LinkDestination) -> String {
        switch destination {
        case .mostRecentSpace: return "recent"
        case .space(let id): return "space:\(id.uuidString)"
        case .littleWindow(let id): return id.map { "little:\($0.uuidString)" } ?? "little"
        }
    }

    static func destination(_ place: String) -> LinkDestination? {
        if place == "recent" { return .mostRecentSpace }
        if place == "little" { return .littleWindowInUse }
        let parts = place.split(separator: ":", omittingEmptySubsequences: false).map(String.init)
        guard parts.count == 2, let id = UUID(uuidString: parts[1]) else { return nil }
        return parts[0] == "space" ? .space(id) : parts[0] == "little" ? .littleWindow(space: id) : nil
    }

    /// What the page shows, as JSON: the default, the routes and the spaces to choose from.
    public static func state(_ settings: AppSettings, spaces: [Space]) -> String {
        let state: [String: Any] = [
            "default": place(settings.defaultLinkDestination),
            "routes": settings.linkRoutes.map { ["id": $0.id.uuidString, "match": $0.match.rawValue, "text": $0.text, "to": place($0.destination)] },
            "matches": LinkMatchStyle.allCases.map { [$0.rawValue, $0.label] },
            "spaces": spaces.map { [$0.id.uuidString, $0.title] },
        ]
        guard let data = try? JSONSerialization.data(withJSONObject: state, options: [.sortedKeys]) else { return "{}" }
        return String(decoding: data, as: UTF8.self)
    }

    /// The most routes, and the longest a route's text, that are kept.
    static let most = 200
    static let longest = 500

    /// The settings with what the page sent; nil when any of it isn't the page's.
    static func saving(_ hex: String, in settings: AppSettings) -> AppSettings? {
        guard let json = WindowsBoosts.unhex(hex), let edited = try? JSONDecoder().decode(Edited.self, from: Data(json.utf8)),
              let fallback = destination(edited.default), edited.routes.count <= most else { return nil }
        var routes: [LinkRoute] = []
        for route in edited.routes {
            guard let match = LinkMatchStyle(rawValue: route.match), let to = destination(route.to), route.text.count <= longest
            else { return nil }
            routes.append(LinkRoute(id: UUID(uuidString: route.id) ?? UUID(), match: match, text: route.text, destination: to))
        }
        var settings = settings
        settings.defaultLinkDestination = fallback
        settings.linkRoutes = routes
        return settings
    }
}

/// Air Traffic Control's page's state, by settings.json's and sidebar.json's text (either NULL: none).
@_cdecl("argo_core_link_routes")
public func argo_core_link_routes(_ settings: UnsafePointer<CChar>?, _ sidebar: UnsafePointer<CChar>?)
    -> UnsafeMutablePointer<CChar> {
    returned(LinkRoutes.state(settingsLoaded(settings.map { String(cString: $0) }).settings, spaces: Spaces.ordered(document(sidebar))))
}
