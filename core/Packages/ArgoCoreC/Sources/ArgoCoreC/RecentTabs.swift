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
