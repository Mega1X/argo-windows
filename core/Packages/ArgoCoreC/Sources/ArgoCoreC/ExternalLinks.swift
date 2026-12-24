import ArgoCore
import Foundation

/// Where a link from another app opens (AppSettings.destination(forExternalURL:), the Mac's Settings ▸ Links): the
/// first Air Traffic Control route that matches, else the default destination, a Little Window in the space in use
/// unless settings.json says otherwise. On Windows a link from another app is a second launch of Argo with a page.
public enum ExternalLinks {
    /// "little\t<space or empty>", "space\t<id>" or "recent".
    public static func destination(_ url: String, settings json: String?) -> String {
        switch settingsLoaded(json).settings.destination(forExternalURL: url) {
        case .mostRecentSpace: return "recent"
        case .space(let id): return "space\t\(id.uuidString)"
        case .littleWindow(let space): return "little\t\(space?.uuidString ?? "")"
        }
    }
}

/// A link from another app (ABI 52): where `url` opens, by `settings` (settings.json, null for none).
@_cdecl("argo_core_link_destination")
public func argo_core_link_destination(_ settings: UnsafePointer<CChar>?, _ url: UnsafePointer<CChar>?)
    -> UnsafeMutablePointer<CChar> {
    returned(ExternalLinks.destination(string(url), settings: settings.map { String(cString: $0) }))
}

/// An address typed for a new tab (ABI 96): the space Air Traffic Control sends it to, by settings.json's and
/// sidebar.json's text (either NULL: none); empty to stay in the space in use.
@_cdecl("argo_core_typed_space")
public func argo_core_typed_space(_ settings: UnsafePointer<CChar>?, _ sidebar: UnsafePointer<CChar>?, _ url: UnsafePointer<CChar>?)
    -> UnsafeMutablePointer<CChar> {
    let space = settingsLoaded(settings.map { String(cString: $0) }).settings.space(forTypedURL: string(url))
    // A route to a space that is gone keeps the address where it was typed.
    return returned(Spaces.ordered(document(sidebar)).contains { $0.id == space } ? space?.uuidString ?? "" : "")
}
