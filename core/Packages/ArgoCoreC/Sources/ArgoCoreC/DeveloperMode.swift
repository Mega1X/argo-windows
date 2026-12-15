import ArgoCore
import Foundation

/// Developer Mode for this Site (the Mac's AppSettings.isDeveloperMode and toggleDeveloperMode, with Arc's rules): a
/// site in it shows its host and port under its tabs' titles (TabData.sidebarSubtitle). localhost, 127.0.0.1 and any
/// *.localhost are in it by themselves until turned off. Windows' address field always shows the whole address and
/// its developer tools are always there, so the line under the title is what the mode changes.
public enum DeveloperMode {
    /// The line under a tab's title on `url`, nil when its site isn't in Developer Mode.
    public static func subtitle(_ url: String, settings: AppSettings) -> String? {
        guard settings.isDeveloperMode(url: url) else { return nil }
        return TabData(url: url).sidebarSubtitle(developerMode: true)
    }
}

/// Developer Mode (ABI 68): the line under a tab's title on `url` by settings.json's text (NULL: the defaults), "" for
/// a site not in Developer Mode.
@_cdecl("argo_core_developer_subtitle")
public func argo_core_developer_subtitle(_ settings: UnsafePointer<CChar>?, _ url: UnsafePointer<CChar>?)
    -> UnsafeMutablePointer<CChar> {
    returned(DeveloperMode.subtitle(string(url), settings: settingsLoaded(settings.map { String(cString: $0) }).settings)
        ?? "")
}
