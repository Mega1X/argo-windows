import ArgoCore
import Foundation
import Testing

@testable import ArgoCoreC

struct IncognitoWindowTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    @Test func leavesOutWhatTouchesSpacesOrTheSidebar() {
        for id in ["newSpace", "editSpace", "deleteSpace", "newProfile", "spaceEngine:google", "spaceEngine:", "pinTab",
                   "favoriteTab", "newFolder", "addSplitView", "reopenClosedTab", "importBookmarks", "shareFavorites"] {
            #expect(!IncognitoWindow.allows(command: id), "\(id)")
            #expect(argo_core_incognito_allows(id) == 0, "\(id)")
        }
    }

    @Test func runsTheRest() {
        for id in ["newTab", "newWindow", "newIncognitoWindow", "closeTab", "closeWindow", "find", "zoomIn", "reload",
                   "copyURL", "pasteAndGo", "muteTab", "renameTab", "settings", "pictureInPicture", "pauseAllMedia",
                   "savePageAs", "print", "devTools", "clearCookies", "viewDownloads", "quit"] {
            #expect(IncognitoWindow.allows(command: id), "\(id)")
            #expect(argo_core_incognito_allows(id) == 1, "\(id)")
        }
    }

    @Test func everyLeftOutCommandIsABarCommand() {
        let ids = Set(CommandBar.commands.map(\.id))
        for id in IncognitoWindow.leftOut { #expect(ids.contains(id), "\(id)") }
    }

    /// WCAG's contrast ratio of two "#RRGGBB" colours.
    func contrast(_ a: String, _ b: String) -> Double {
        func luminance(_ hex: String) -> Double {
            let c = HexColor.components(hex) ?? (0, 0, 0)
            func lin(_ v: Double) -> Double { v <= 0.03928 ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4) }
            return 0.2126 * lin(c.r) + 0.7152 * lin(c.g) + 0.0722 * lin(c.b)
        }
        let (x, y) = (luminance(a), luminance(b))
        return (max(x, y) + 0.05) / (min(x, y) + 0.05)
    }

    @Test func isDarkAsTheMacsIncognitoTheme() {
        let look = take(argo_core_incognito_look()).split(separator: "\t").map(String.init)
        #expect(look.count == 6)
        #expect(look[0] == "Incognito")
        let own = IncognitoWindow.look
        #expect(look[1...] == [own.sidebar, own.shown, own.ink, own.secondary, own.divider][...])
        for hex in look[1...] { #expect(hex.hasPrefix("#") && hex.count == 7, "\(hex)") }
        // Dark: the sidebar and the shown row are near the theme's own colours (#141318, #2B2638), far from white.
        #expect(contrast(own.sidebar, "#FFFFFF") > 15)
        #expect(contrast(own.shown, "#FFFFFF") > 10)
        #expect(own.sidebar == "#1B1922" && own.shown == "#3C3748")
        // The C++ stand-ins (src/core/incognito.h) say the same.
        #expect(own.ink == "#F2F2F3" && own.secondary == "#A8A7AB" && own.divider == "#36343C")
        // Text reads over both, the secondary text too (WCAG AA, 4.5:1).
        for back in [own.sidebar, own.shown] {
            #expect(contrast(own.ink, back) >= 7, "\(back)")
            #expect(contrast(own.secondary, back) >= 4.5, "\(back)")
        }
        // The shown row and the hairline stand out from the sidebar.
        #expect(contrast(own.shown, own.sidebar) > 1.3)
        #expect(contrast(own.divider, own.sidebar) > 1.15)
        // Not the look of any colour the space editor offers, so it never passes for a space.
        let swatches = take(argo_core_space_swatches()).split(separator: "\n").map(String.init)
        for swatch in swatches { #expect(!swatch.contains(own.sidebar), "\(swatch)") }
    }

    @Test func theBarHasIt() {
        for typed in ["incognito", "private", "new incog"] {
            let r = CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google)
            #expect(r.rows.first?.kind == .command && r.rows.first?.url == "newIncognitoWindow", "\(typed)")
        }
    }
}
