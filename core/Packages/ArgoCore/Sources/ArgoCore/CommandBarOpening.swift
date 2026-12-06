/// What the command bar does with its pick.
public enum CommandBarMode: Equatable, Sendable {
    /// ⌘T: commit creates a new tab in the current space.
    case newTab
    /// ⌘L: commit navigates the current tab.
    case editURL
}

/// Which command bar ⌘T and ⌘L open from the window in front, and in which mode.
public struct CommandBarOpening: Equatable, Sendable {
    /// The window the keys came to.
    public enum Window: Equatable, Sendable {
        case browser
        /// A Little Window (Arc's Little Arc).
        case littleWindow
        /// A Peek over a browser window's tab.
        case peek
    }

    /// Whose bar opens: the window's own, or the browser window under a Peek.
    public enum Owner: Equatable, Sendable {
        case ownWindow
        case browserWindow
    }

    public let owner: Owner
    public let mode: CommandBarMode

    public init(owner: Owner, mode: CommandBarMode) {
        self.owner = owner
        self.mode = mode
    }

    /// Only an explicit New Tab creates a tab. Address editing and Command Center remain overlays.
    public static func createsNewTab(mode: CommandBarMode, commandCenter: Bool, sidebarAddress: Bool) -> Bool {
        mode == .newTab && !commandCenter && !sidebarAddress
    }

    /// `shortcut` is .newTab for ⌘T and .editURL for ⌘L; `hasPage` whether a Little Window or Peek
    /// shows a page (an empty Little Window has nothing to edit).
    public static func of(_ shortcut: CommandBarMode, in window: Window, hasPage: Bool) -> CommandBarOpening {
        switch window {
        case .browser:
            return CommandBarOpening(owner: .ownWindow, mode: shortcut)
        case .littleWindow, .peek:
            // Only workspace windows own tabs. The address shortcut still belongs to the focused page.
            if shortcut == .newTab { return CommandBarOpening(owner: .browserWindow, mode: .newTab) }
            return CommandBarOpening(owner: .ownWindow, mode: hasPage ? .editURL : .newTab)
        }
    }
}
