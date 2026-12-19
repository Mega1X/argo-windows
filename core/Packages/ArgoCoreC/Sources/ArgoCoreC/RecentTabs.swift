import ArgoCore
import Foundation

/// Next Recent Tab and Previous Recent Tab, the Mac's ⌃Tab and ⌃⇧Tab (Ctrl+Tab and Ctrl+Shift+Tab on Windows): the tabs
/// in the order the Mac's switcher lists them (RecentTabOrder), the tab on screen first, then the others by when each
/// was last on screen. Windows has no switcher to hold open, so a press is the Mac's single tap: Next goes to the
/// tab shown before this one, so a second press comes back, and Previous to the one shown longest ago.
public enum RecentTabs {
    public struct Tab: Equatable, Sendable {
        /// Seconds since the tab was last on screen, nil for never.
        public var age: Double?
        /// The split it is a pane of, 0 for none.
        public var split: Int
        public var pinned: Bool
        /// Its page is loaded (a pinned tab or favorite counts only then, as the Mac's listsPane).
        public var loaded: Bool

        public init(age: Double?, split: Int = 0, pinned: Bool = false, loaded: Bool = true) {
            self.age = age
            self.split = split
            self.pinned = pinned
            self.loaded = loaded
        }
    }

    /// The tab to show from `tabs` (in sidebar order) with the one at `current` on screen: `step` 1 for Next
    /// Recent Tab, -1 for Previous. nil when there's no other tab to go to.
    public static func target(_ tabs: [Tab], current: Int, step: Int, now: Date = Date()) -> Int? {
        guard tabs.indices.contains(current) else { return nil }
        let ids = tabs.indices.map { _ in UUID() }
        var splits: [Int: UUID] = [:]
        var entries: [RecentTabOrder.Entry] = []
        for (i, tab) in tabs.enumerated() {
            let selected = i == current
            guard RecentTabOrder.listsPane(selected: selected, pinned: tab.pinned, loaded: tab.loaded, closedWithCmdW: false)
            else { continue }
            let split = tab.split == 0 ? nil : splits[tab.split, default: UUID()]
            if let split { splits[tab.split] = split }
            // The tab on screen is the newest.
            let at = selected ? now : tab.age.map { now.addingTimeInterval(-$0) }
            entries.append(.init(id: ids[i], lastActive: at, split: split))
        }
        let ordered = RecentTabOrder.ordered(entries, current: ids[current])
        guard ordered.count > 1, let next = step < 0 ? ordered.last : ordered.dropFirst().first else { return nil }
        return ids.firstIndex(of: next)
    }
}

/// Next Recent Tab (ABI 43): `tabs` is one line per tab in sidebar order, "age\tsplit\tpinned\tloaded" (age in
/// milliseconds since it was last shown, -1 for never; pinned and loaded 0 or 1); `current` the tab on screen; `step` 1
/// for Next, -1 for Previous. The tab to show, from 0, or -1 for none.
@_cdecl("argo_core_recent_tab")
public func argo_core_recent_tab(_ tabs: UnsafePointer<CChar>?, _ current: Int, _ step: Int32) -> Int {
    let rows = string(tabs).split(separator: "\n", omittingEmptySubsequences: false).map { line -> RecentTabs.Tab in
        let f = line.split(separator: "\t", omittingEmptySubsequences: false).map(String.init)
        let age = f.first.flatMap(Double.init).flatMap { $0 < 0 ? nil : $0 / 1000 }
        return RecentTabs.Tab(age: age, split: f.count > 1 ? Int(f[1]) ?? 0 : 0, pinned: f.count > 2 && f[2] == "1",
                              loaded: f.count > 3 ? f[3] == "1" : true)
    }
    return RecentTabs.target(string(tabs).isEmpty ? [] : rows, current: current, step: Int(step)) ?? -1
}

/// The Mac's tab switcher (TabSwitcher, ⌃Tab held): up to five cards, the space's tabs in RecentTabOrder, the tab on
/// screen first. A first press lands on the next card (Ctrl+Shift+Tab: the last); while Ctrl is held Tab and Shift+Tab,
/// the arrows and ` move, wrapping; letting go of Ctrl, Enter or a click switches, Escape cancels. Arc waits 0.15 s
/// before the panel shows, so a quick tap switches without it.
public enum WindowsTabSwitcher {
    public static let maxCards = 5
    public static let showDelayMs = 150

    public enum Key: Equatable, Sendable {
        case move(Int)
        case commit
        case cancel
    }

    /// The tabs' places (in `tabs`) in card order, at most `limit`; empty when the tab on screen isn't among them.
    public static func cards(_ tabs: [RecentTabs.Tab], current: Int, limit: Int = maxCards, now: Date = Date()) -> [Int] {
        guard tabs.indices.contains(current) else { return [] }
        let ids = tabs.indices.map { _ in UUID() }
        var splits: [Int: UUID] = [:]
        var entries: [RecentTabOrder.Entry] = []
        for (i, tab) in tabs.enumerated() {
            let selected = i == current
            guard RecentTabOrder.listsPane(selected: selected, pinned: tab.pinned, loaded: tab.loaded, closedWithCmdW: false)
            else { continue }
            let split = tab.split == 0 ? nil : splits[tab.split, default: UUID()]
            if let split { splits[tab.split] = split }
            let at = selected ? now : tab.age.map { now.addingTimeInterval(-$0) }
            entries.append(.init(id: ids[i], lastActive: at, split: split))
        }
        return RecentTabOrder.ordered(entries, current: ids[current]).prefix(limit).compactMap { ids.firstIndex(of: $0) }
    }

    /// The card a first press lands on among `count`: the next (`step` 1) or the last (-1); the only one for one.
    public static func firstCard(count: Int, step: Int) -> Int {
        count <= 1 ? 0 : step < 0 ? count - 1 : 1
    }

    /// The card after moving `delta` from `index` among `count`, wrapping.
    public static func moved(_ index: Int, by delta: Int, count: Int) -> Int {
        guard count > 0 else { return 0 }
        return ((index + delta) % count + count) % count
    }

    /// What a key does while the switcher is open (TabSwitcherKeys with Windows' virtual-key codes); nil for others.
    public static func key(_ code: Int, shift: Bool) -> Key? {
        switch code {
        case 0x09: .move(shift ? -1 : 1)      // Tab
        case 0xC0: .move(shift ? 1 : -1)      // ` (VK_OEM_3, above Tab), back as on the Mac
        case 0x27: .move(1)                   // →
        case 0x25: .move(-1)                  // ←
        case 0x1B: .cancel                    // Esc
        case 0x0D: .commit                    // Enter
        default: nil
        }
    }
}

/// The tab switcher (ABI 80): `tabs` as argo_core_recent_tab's; the cards' tab places joined by ",", "" for none.
@_cdecl("argo_core_switcher_cards")
public func argo_core_switcher_cards(_ tabs: UnsafePointer<CChar>?, _ current: Int) -> UnsafeMutablePointer<CChar> {
    let rows = string(tabs).split(separator: "\n", omittingEmptySubsequences: false).map { line -> RecentTabs.Tab in
        let f = line.split(separator: "\t", omittingEmptySubsequences: false).map(String.init)
        let age = f.first.flatMap(Double.init).flatMap { $0 < 0 ? nil : $0 / 1000 }
        return RecentTabs.Tab(age: age, split: f.count > 1 ? Int(f[1]) ?? 0 : 0, pinned: f.count > 2 && f[2] == "1",
                              loaded: f.count > 3 ? f[3] == "1" : true)
    }
    let cards = WindowsTabSwitcher.cards(string(tabs).isEmpty ? [] : rows, current: current)
    return returned(cards.map(String.init).joined(separator: ","))
}

/// A key while the switcher is open: 1 or -1 to move, 2 to switch, 3 to cancel, 0 for a key it doesn't take.
@_cdecl("argo_core_switcher_key")
public func argo_core_switcher_key(_ code: Int32, _ shift: Int32) -> Int32 {
    switch WindowsTabSwitcher.key(Int(code), shift: shift != 0) {
    case .move(let d): return Int32(d)
    case .commit: return 2
    case .cancel: return 3
    case nil: return 0
    }
}
