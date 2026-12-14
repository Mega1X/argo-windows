import ArgoCore
import Foundation

/// File ▸ Blank Window (the Mac's ⌃⌘N; `BlankWindow` in ArgoCore): a window of the person's own profile whose sidebar
/// is its own. The Windows shell keeps its tabs nowhere and lists no other space in it; the bar's "Switch to" a space
/// moves its tabs there and closes it, as Arc's "Move to…" does.
public enum BlankWindowLook {
    /// "title\tsidebar\tshown": the header ("This Window") and the window's light tint, as the space colours are given.
    public static var line: String {
        let look = Spaces.style(BlankWindow.theme)
        return [BlankWindow.title, look.sidebar, look.shown].joined(separator: "\t")
    }
}

/// The Blank Window's header and colours (ABI 61): "title\tsidebar\tshown".
@_cdecl("argo_core_blank_window_look")
public func argo_core_blank_window_look() -> UnsafeMutablePointer<CChar> {
    returned(BlankWindowLook.line)
}
