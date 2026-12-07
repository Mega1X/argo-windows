import ArgoCore
import Foundation

/// The Mac's numbered and stepping shortcuts, for the window's own list of rows. Go to Tab 1–8 counts the space's
/// tabs as the sidebar draws them, favorites, then pinned tabs, then Today, the tabs inside a folder (open or closed)
/// where the folder sits; Go to Last Tab (9) is the last of them (ItemTable.numberedTab, which Windows has no splits
/// for). Go to Space N is the Nth space. Next and Previous Space step through the spaces and wrap
/// (WheelSpaceSwitch.menuTarget; Windows has no Library to slide to).
public enum Shortcuts {
    /// The place among `count` tabs that shortcut `number` shows, nil for none.
    public static func numberedTab(_ number: Int, count: Int) -> Int? {
        guard (1...9).contains(number), count > 0 else { return nil }
        if number == 9 { return count - 1 }
        return number <= count ? number - 1 : nil
    }

    /// The space Go to Space `number` shows, among `count`.
    public static func numberedSpace(_ number: Int, count: Int) -> Int? {
        (1...9).contains(number) && number <= count ? number - 1 : nil
    }

    /// The space Next Space (`step` 1) or Previous Space (-1) shows from the one at `index`, nil for none.
    public static func steppedSpace(_ step: Int, from index: Int, count: Int) -> Int? {
        guard count > 0, (0..<count).contains(index),
              case .space(let target)? = WheelSpaceSwitch.menuTarget(step: step, index: index, count: count,
                                                                     inLibrary: false, libraryAllowed: false)
        else { return nil }
        return target
    }
}

/// kind 0: Go to Tab `number` among `count` tabs; 1: Go to Space `number` among `count` spaces; 2: Next (number 1) or
/// Previous (-1) Space from the one at `index`. The place it shows, from 0, or -1 for none.
@_cdecl("argo_core_shortcut_target")
public func argo_core_shortcut_target(_ kind: Int32, _ number: Int, _ index: Int, _ count: Int) -> Int {
    switch kind {
    case 0: return Shortcuts.numberedTab(number, count: count) ?? -1
    case 1: return Shortcuts.numberedSpace(number, count: count) ?? -1
    case 2: return Shortcuts.steppedSpace(number, from: index, count: count) ?? -1
    default: return -1
    }
}
