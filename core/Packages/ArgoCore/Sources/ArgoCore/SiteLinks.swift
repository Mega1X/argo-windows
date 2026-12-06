import Foundation

/// Links the app opens to argobrowser.com, tagged with the button that opened them.
///
/// A tab Argo opens by itself sends no referrer, so the site's analytics (Phantom) counted
/// these visits as "Direct / None", the same as a typed address. `utm_source=argo-app` plus a
/// campaign that names the button lets the site's stats tell the "Argo updated!" card's
/// What's new from Help → Release Notes. The tag names the button and nothing else: nothing
/// about the person or the Mac goes in it. The site removes it from the address bar once the
/// page view is counted (argo-website `CampaignTagCleanup`).
public enum SiteLinks {
    public static let source = "argo-app"

    /// The button a link was opened from: the `utm_campaign` value.
    public enum Origin: String, CaseIterable, Sendable {
        /// What's new on the "Argo updated!" card.
        case whatsNew = "whats-new"
        /// The Help menu's links.
        case helpMenu = "help-menu"
        /// "Learn more" on the site control center's protected-media card.
        case protectedMedia = "protected-media"
        /// "Learn more" under onboarding's sharing row and in Settings ▸ Privacy.
        case privacy
        /// "here" on the command bar's search-suggestions banner (#314).
        case commandBarNotice = "command-bar-notice"
        /// "What’s sent" on the sidebar's "Help improve Argo" card.
        case sharingCard = "sharing-card"
        /// The link a user sends from Settings' first tab ▸ Share Argo with a Friend.
        case share
    }

    /// `url` with Argo's tag when it points at argobrowser.com; any other URL (GitHub, a typo)
    /// comes back unchanged. A tag already on the URL is replaced, other parameters and the
    /// fragment are kept.
    public static func tagged(_ url: String, from origin: Origin) -> String {
        guard var parts = URLComponents(string: url), parts.scheme == "https",
              let host = parts.host?.lowercased(), host == "argobrowser.com" || host == "www.argobrowser.com"
        else { return url }
        let kept = (parts.queryItems ?? []).filter { $0.name != "utm_source" && $0.name != "utm_campaign" }
        parts.queryItems = kept + [URLQueryItem(name: "utm_source", value: source), URLQueryItem(name: "utm_campaign", value: origin.rawValue)]
        return parts.string ?? url
    }
}

public enum BrowserHelpTopic: CaseIterable {
    case searchSuggestions, protectedMedia

    public enum Destination: Equatable {
        case local(title: String, message: String)
        case website(String)
    }

    public func destination(isArgoBase: Bool) -> Destination {
        switch self {
        case .searchSuggestions:
            if isArgoBase {
                return .local(title: "Search suggestions in Argo",
                              message: "When search suggestions are on, Argo sends the words you type in the address bar to your selected search engine so it can suggest completions. You can turn suggestions off in Settings → Profiles.")
            }
            return .website("https://argobrowser.com/privacy")
        case .protectedMedia:
            if isArgoBase {
                return .local(title: "Playing protected media",
                              message: "Some streaming sites require copy protection for playback. Argo can open those pages with WebKit, the engine Safari uses, so they can use Apple’s FairPlay. To change the engine for this site, open the site controls in its address bar.")
            }
            return .website("https://argobrowser.com/")
        }
    }
}
