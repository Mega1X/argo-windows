import ArgoCore
import Foundation

/// Peek, the Mac's Settings ▸ Links: a page over the tab its link was clicked in (PeekTrigger, PeekLayout).
public enum Peek {
    /// How a link was clicked, as the window knows it.
    public struct Click: OptionSet, Sendable {
        public let rawValue: Int32
        public init(rawValue: Int32) { self.rawValue = rawValue }
        /// Shift was held.
        public static let shift = Click(rawValue: 1)
        /// The page asked for a new tab (target=_blank).
        public static let newTab = Click(rawValue: 2)
        /// In a pinned tab or favorite.
        public static let pinned = Click(rawValue: 4)
        /// Inside a Peek: "opens" then says it leaves the Peek for a tab.
        public static let inPeek = Click(rawValue: 8)
    }

    public static func opens(_ url: String, from page: String, _ click: Click, settings: AppSettings) -> Bool {
        if click.contains(.inPeek) {
            return PeekTrigger.leavesPeek(url, shiftClick: click.contains(.shift), newTab: click.contains(.newTab))
        }
        guard url.hasPrefix("http://") || url.hasPrefix("https://") else { return false }
        return PeekTrigger.opens(url, from: page, shiftClick: click.contains(.shift), newTab: click.contains(.newTab),
                                 fromPinned: click.contains(.pinned), settings: settings)
    }

    /// The card over an area `width` by `height`, from its top left: 80 % of the width, 12 points in at the top and
    /// bottom.
    public static func card(width: Int, height: Int) -> (x: Int, y: Int, width: Int, height: Int) {
        let card = PeekLayout.card(in: CGRect(x: 0, y: 0, width: max(0, width), height: max(0, height)))
        return (Int(card.minX), Int(card.minY), Int(card.width), Int(card.height))
    }
}

/// 1 when the click opens a Peek (or, inside one, leaves it for a tab); `click` is Peek.Click's bits (ABI 89).
@_cdecl("argo_core_peek_opens")
public func argo_core_peek_opens(_ settings: UnsafePointer<CChar>?, _ url: UnsafePointer<CChar>?, _ page: UnsafePointer<CChar>?,
                                 _ click: Int32) -> Int32 {
    Peek.opens(string(url), from: string(page), Peek.Click(rawValue: click),
               settings: settingsLoaded(settings.map { String(cString: $0) }).settings) ? 1 : 0
}

/// "x\ty\twidth\theight" of the card in an area of that size.
@_cdecl("argo_core_peek_card")
public func argo_core_peek_card(_ width: Int32, _ height: Int32) -> UnsafeMutablePointer<CChar> {
    let c = Peek.card(width: Int(width), height: Int(height))
    return returned("\(c.x)\t\(c.y)\t\(c.width)\t\(c.height)")
}
