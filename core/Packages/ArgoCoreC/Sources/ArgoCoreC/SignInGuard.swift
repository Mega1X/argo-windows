import ArgoCore
import Foundation

/// The lookalike sign-in guard on Windows (the Mac's SignInGuard with ArgoCore's LookalikeGuard): on a page whose
/// site isn't one the person uses but looks like one (letters that look alike, a typo, a known name borrowed), a
/// password field taking focus brings a calm sheet pointing to the real site. The sites the person uses are the
/// ones in the history held (History) and their pinned tabs and favorites (SiteShieldLog.pinned), as the Mac's are
/// its history and pins. Decided on this PC; nothing is looked up anywhere.
///
/// Windows doesn't yet check passwords for reuse (PasswordReuse), so its watch asks the page only for the focus,
/// never for what is typed.
public enum SignInGuard {
    /// The registrable domains of the history held and of every pinned tab and favorite.
    static func knownSites() -> Set<String> {
        var sites = Set<String>()
        for address in History.entries.values.map(\.url) + Array(SiteShieldLog.pinned) {
            if let host = URL(string: address)?.host?.lowercased() { sites.insert(SiteKey.site(ofHost: host)) }
        }
        return sites
    }

    /// "" for a site the person uses or one that looks like none; else the real site, then the sheet's title,
    /// words, go button and stay button, tab-separated.
    public static func lookalike(host: String, knownSites: Set<String>) -> String {
        guard let real = LookalikeGuard.verdict(host: host.lowercased(), knownSites: knownSites).realSite else { return "" }
        let message = LookalikeGuard.lookalikeMessage(host: host.lowercased(), realSite: real)
        return [real, message.title, message.detail, message.go, message.stay].joined(separator: "\t")
    }

    /// The expression left waiting in Argo's own world of the page: it settles once, with "focus", when a password
    /// field takes focus (LookalikeGuard.passwordWatchExpression's focus half).
    public static let focusWatchExpression = """
        new Promise(resolve => {
          const onFocus = e => {
            if (e.target instanceof HTMLInputElement && e.target.type === 'password') {
              removeEventListener('focusin', onFocus, true);
              resolve('focus');
            }
          };
          addEventListener('focusin', onFocus, true);
        })
        """
}

/// The sign-in guard (ABI 54): what `host` looks like, as SignInGuard.lookalike says, by the sites in the history
/// and pins held.
@_cdecl("argo_core_signin_lookalike")
public func argo_core_signin_lookalike(_ host: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(SignInGuard.lookalike(host: string(host), knownSites: SignInGuard.knownSites()))
}

/// The watch for a password field's focus, for Argo's own world of a lookalike page.
@_cdecl("argo_core_signin_watch")
public func argo_core_signin_watch() -> UnsafeMutablePointer<CChar> {
    returned(SignInGuard.focusWatchExpression)
}
