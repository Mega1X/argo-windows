import ArgoCore
import Foundation

/// New Stronghold Window (the Mac's File ▸ New Stronghold Window, which opens Stronghold in its own isolated
/// identity). On Windows it is a window with a profile of its own, kept in memory and apart from the incognito
/// windows' and every space's, where Stronghold's protections hold and never get weaker:
/// - every site is shielded (`SiteShield.decide(stronghold: true)` with no pins or allowed sites): no JavaScript JIT,
///   WebAssembly, WebGPU or device access;
/// - pages always load over HTTPS, whatever Settings says;
/// - nothing loads before a click (Lookout), and nothing is kept: no history, tabs, downloads list or archive;
/// - it runs only the commands an incognito window runs.
public enum StrongholdWindow {
    public static let title = "Stronghold"

    /// The window's look: Midnight (#1C2541), Argo's deepest accent, with light text, so it never passes for a space
    /// or for an incognito window.
    public static var look: IncognitoWindow.Look {
        let midnight = RGB(0x1C / 255.0, 0x25 / 255.0, 0x41 / 255.0)
        return IncognitoWindow.Look(
            sidebar: Spaces.hex(midnight), shown: Spaces.hex(midnight.mixed(with: .white, 0.12)),
            ink: Spaces.hex(RGB.white.mixed(with: midnight, 0.05)), secondary: Spaces.hex(RGB.white.mixed(with: midnight, 0.38)),
            divider: Spaces.hex(midnight.mixed(with: .white, 0.14)))
    }

    /// Whether Stronghold shields the address: every http(s) site, local ones too, as nothing in it is familiar.
    public static func shields(_ url: String) -> Bool {
        switch SiteShield.decide(url: url, visits: SiteShield.Visits(), pinnedSites: [], siteOff: [], globalOn: true,
                                 stronghold: true) {
        case .shielded: return true
        case .open(let reason): return reason == .local
        }
    }
}

/// New Stronghold Window (ABI 63): "title\tsidebar\tshown\tink\tsecondary\tdivider", as argo_core_incognito_look.
@_cdecl("argo_core_stronghold_look")
public func argo_core_stronghold_look() -> UnsafeMutablePointer<CChar> {
    let look = StrongholdWindow.look
    return returned([StrongholdWindow.title, look.sidebar, look.shown, look.ink, look.secondary, look.divider].joined(separator: "\t"))
}

/// 1 when Stronghold shields `url` (ABI 63): every http(s) site.
@_cdecl("argo_core_stronghold_shields")
public func argo_core_stronghold_shields(_ url: UnsafePointer<CChar>?) -> Int32 {
    StrongholdWindow.shields(string(url)) ? 1 : 0
}
