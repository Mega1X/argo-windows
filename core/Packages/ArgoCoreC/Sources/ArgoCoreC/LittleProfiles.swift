import ArgoCore
import Foundation

/// The profile picked for each site in a Little Window (the Mac's SiteProfiles), in windows.json's `siteProfiles` as the
/// Mac keeps it: a later link to the site from another app opens in a space on that profile.
enum LittleProfiles {
    private static func object(_ json: String?) -> [String: Any] {
        (json.flatMap { try? JSONSerialization.jsonObject(with: Data($0.utf8)) } as? [String: Any]) ?? [:]
    }

    static func kept(_ windows: String?) -> SiteProfiles {
        guard let picks = object(windows)["siteProfiles"], JSONSerialization.isValidJSONObject(picks),
              let data = try? JSONSerialization.data(withJSONObject: picks) else { return SiteProfiles() }
        return (try? JSONDecoder().decode(SiteProfiles.self, from: data)) ?? SiteProfiles()
    }

    /// windows.json's text with `profile` (nil: Default) picked for `url`'s site, every other key kept; nil when nothing
    /// changes, or when what is there can't be read.
    static func remembering(_ profile: UUID?, for url: String, in windows: String?) -> String? {
        var root = object(windows)
        if root.isEmpty, let windows, !windows.isEmpty, windows != "{}" { return nil }
        let before = kept(windows)
        var picks = before
        picks.remember(profile, for: url)
        guard picks != before, let data = try? JSONEncoder().encode(picks) else { return nil }
        root["siteProfiles"] = try? JSONSerialization.jsonObject(with: data)
        return (try? JSONSerialization.data(withJSONObject: root, options: [.prettyPrinted, .sortedKeys])).map { String(decoding: $0, as: UTF8.self) }
    }
}

/// The space a link to `url` from another app opens a Little Window for (ABI 111): one on the profile picked for its site,
/// "" for `lastUsed`, the space used last.
@_cdecl("argo_core_little_space")
public func argo_core_little_space(_ sidebar: UnsafePointer<CChar>?, _ windows: UnsafePointer<CChar>?, _ url: UnsafePointer<CChar>?,
                                   _ lastUsed: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    guard let last = UUID(uuidString: string(lastUsed)) else { return returned("") }
    let picks = LittleProfiles.kept(windows.map { String(cString: $0) })
    return returned(picks.space(for: string(url), lastUsed: last, in: document(sidebar).spaces)?.uuidString ?? "")
}

/// windows.json's text with the profile (its id, "" for Default) picked for `url`'s site, "" when nothing changes.
@_cdecl("argo_core_little_remember")
public func argo_core_little_remember(_ windows: UnsafePointer<CChar>?, _ url: UnsafePointer<CChar>?, _ profile: UnsafePointer<CChar>?)
    -> UnsafeMutablePointer<CChar> {
    returned(LittleProfiles.remembering(UUID(uuidString: string(profile)), for: string(url), in: windows.map { String(cString: $0) }) ?? "")
}

/// The address a Little Window loads again in another profile: the one it opened, until the page has gone on from it.
@_cdecl("argo_core_little_reload")
public func argo_core_little_reload(_ opened: UnsafePointer<CChar>?, _ shown: UnsafePointer<CChar>?, _ wentOn: Int32) -> UnsafeMutablePointer<CChar> {
    returned(LittleProfileChange.address(opened: opened.map { String(cString: $0) }, shown: string(shown), wentOn: wentOn != 0))
}
