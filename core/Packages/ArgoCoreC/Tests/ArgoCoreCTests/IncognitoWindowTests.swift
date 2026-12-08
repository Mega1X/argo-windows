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

    @Test func looksLikeTheMacsIncognitoThemeInItsLightTint() {
        let look = take(argo_core_incognito_look()).split(separator: "\t").map(String.init)
        #expect(look.count == 3)
        #expect(look[0] == "Incognito")
        let style = Spaces.style(SpaceTheme.incognito)
        #expect(look[1] == style.sidebar && look[2] == style.shown)
        #expect(look[1].hasPrefix("#") && look[1].count == 7)
        // Not the look of any colour the space editor offers, so it never passes for a space.
        let swatches = take(argo_core_space_swatches()).split(separator: "\n").map(String.init)
        for swatch in swatches { #expect(!swatch.contains(look[1]), "\(swatch)") }
    }

    @Test func theBarHasIt() {
        for typed in ["incognito", "private", "new incog"] {
            let r = CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google)
            #expect(r.rows.first?.kind == .command && r.rows.first?.url == "newIncognitoWindow", "\(typed)")
        }
    }
}
