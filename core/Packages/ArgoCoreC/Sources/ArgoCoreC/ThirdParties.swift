import ArgoCore
import Foundation

/// Third parties wait their turn on Windows (the Mac's Settings ▸ Privacy ▸ Speed ▸ "Load the page first", with
/// ArgoCore's ThirdPartyWait): an embed from another site (video, map, post, player) is held by the shell's request
/// filter and shows a quiet box from Argo's own world of the page; a click, or the page settling with the box on screen
/// or near it, lets it load. The box adds ThirdParties.releaseKey to the frame's address, which the filter takes
/// off again before the request leaves, as the Mac's engine does.
///
/// Windows doesn't yet hold other sites' async scripts until the first largest paint (the Mac's Blink patch).
public enum ThirdParties {
    /// Whether embeds wait on `page`: the switch on and the page's host not turned off.
    public static func on(settings: AppSettings, page: String) -> Bool {
        settings.thirdPartiesWait(on: page)
    }

    /// ThirdPartyWait.releaseKey with a random end, new each time Argo starts: a page can't write the key into its
    /// own embeds' addresses before the box has let one go. It keeps the Mac's name in front, which is all the request
    /// filter looks for before asking here.
    public static let releaseKey = ThirdPartyWait.releaseKey + "-" + String(UInt64.random(in: .min ... .max), radix: 16)

    /// The Mac's box, adding and looking for this run's key.
    public static func script() -> String {
        ThirdPartyWait.placeholderScript()
            .replacingOccurrences(of: "'\(ThirdPartyWait.releaseKey)'", with: "'\(releaseKey)'")
    }

    /// `address` without the release key, or nil when it has none.
    public static func released(_ address: String) -> String? {
        guard var parts = URLComponents(string: address), let items = parts.queryItems,
              items.contains(where: { $0.name == releaseKey }) else { return nil }
        let kept = items.filter { $0.name != releaseKey }
        parts.queryItems = kept.isEmpty ? nil : kept
        return parts.string
    }
}

/// Third parties wait (ABI 57): 1 when embeds wait on `page` by settings.json's text (NULL: the defaults), else 0.
@_cdecl("argo_core_third_parties_on")
public func argo_core_third_parties_on(_ settings: UnsafePointer<CChar>?, _ page: UnsafePointer<CChar>?) -> Int32 {
    ThirdParties.on(settings: settingsLoaded(settings.map { String(cString: $0) }).settings, page: string(page)) ? 1 : 0
}

/// The embed a frame at `address` is on `page` (its name, as the box shows it), or "" when it loads at once.
@_cdecl("argo_core_third_parties_held")
public func argo_core_third_parties_held(_ address: UnsafePointer<CChar>?, _ page: UnsafePointer<CChar>?)
    -> UnsafeMutablePointer<CChar> {
    returned(ThirdPartyWait.heldEmbed(string(address), on: string(page)) ?? "")
}

/// `address` without the box's release key, or "" when it has none.
@_cdecl("argo_core_third_parties_released")
public func argo_core_third_parties_released(_ address: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(ThirdParties.released(string(address)) ?? "")
}

/// The box's script, for Argo's own world of the page.
@_cdecl("argo_core_third_parties_script")
public func argo_core_third_parties_script() -> UnsafeMutablePointer<CChar> {
    returned(ThirdParties.script())
}
