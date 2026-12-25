import ArgoCore
import Foundation

/// Links clicked with Ctrl and Alt, or with the middle button in a split (the Mac's LinkSplitClick and LittleWindowTrigger),
/// and how long a Little Window stays unused.
public enum LinkKeys {
    /// The engine's own disposition for the split view click (cef_window_open_disposition_t).
    static let splitView: Int32 = 12
    static let backgroundTab: Int32 = 4

    /// "split" (a new pane), "little" (a Little Window) or "" (as LinkClick says). `ctrlAlt`: both are held. `panes`: in the
    /// page's split, 1 outside one. `middleAge`: seconds since the middle button was let go with no key held, -1 for never.
    static func place(_ url: String, disposition: Int32, ctrlAlt: Bool, panes: Int, middleAge: Double, settings: AppSettings) -> String {
        let keys = disposition == splitView || (disposition == backgroundTab && ctrlAlt)
        // ⌥⌘ in the Mac's words, whose rule also refuses what isn't a page.
        let modifiers = KeyChord.Modifiers([.option, .command]).rawValue
        if keys, LinkSplitClick.opensSplit(url, modifiers: modifiers) {
            return LittleWindowTrigger.opens(url, clickModifiers: modifiers, clickAge: 0, enabled: settings.littleWindowOnOptionCommandClick)
                ? "little" : "split"
        }
        guard disposition == backgroundTab,
              LinkSplitClick.middleClickAddsPane(url, enabled: settings.splitMiddleClickAddsPane, panes: panes,
                                                 limit: SplitPaneLimit.maximum(morePanes: settings.splitMorePanes),
                                                 clickAge: middleAge) else { return "" }
        return "split"
    }
}

@_cdecl("argo_core_link_place")
public func argo_core_link_place(_ settings: UnsafePointer<CChar>?, _ url: UnsafePointer<CChar>?, _ disposition: Int32,
                                 _ ctrlAlt: Int32, _ panes: Int32, _ middleAge: Double) -> UnsafeMutablePointer<CChar> {
    returned(LinkKeys.place(string(url), disposition: disposition, ctrlAlt: ctrlAlt != 0, panes: Int(panes), middleAge: middleAge,
                            settings: settingsLoaded(settings.map { String(cString: $0) }).settings))
}

/// Whether a Little Window unused for `idle` seconds, not the one in front, closes (Settings ▸ Little Window).
@_cdecl("argo_core_little_window_expired")
public func argo_core_little_window_expired(_ settings: UnsafePointer<CChar>?, _ idle: Double) -> Int32 {
    let rule = settingsLoaded(settings.map { String(cString: $0) }).settings.littleWindowArchiveAfter
    let now = Date()
    return rule.expired(lastUsed: now.addingTimeInterval(-idle), now: now, isKey: false) ? 1 : 0
}
