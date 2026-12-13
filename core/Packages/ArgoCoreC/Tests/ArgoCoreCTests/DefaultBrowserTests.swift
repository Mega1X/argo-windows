import Foundation
import Testing

@testable import ArgoCoreC

/// Set as Default Browser: what Windows lets Argo do, by whether it's installed and already the default.
struct DefaultBrowserTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> [String] {
        defer { argo_core_free(p) }
        return String(cString: p).components(separatedBy: "\t")
    }

    @Test func installedArgoOpensWindowsDefaultAppsOnItself() {
        #expect(take(argo_core_default_browser(1, 0)) ==
                ["choose", "Choose Argo for web links in Windows Settings", "ms-settings:defaultapps?registeredAppUser=Argo"])
    }

    @Test func aCopyRunFromAFolderAsksToBeInstalled() {
        #expect(take(argo_core_default_browser(0, 0)) == ["install", "Install Argo to make it your default browser", ""])
    }

    @Test func theDefaultAlreadySaysSo() {
        #expect(take(argo_core_default_browser(1, 1)) == ["already", "Argo is your default browser", ""])
        #expect(DefaultBrowser.step(registered: false, isDefault: true) == .already)
    }

    @Test func theBarHasTheMacsCommand() {
        #expect(CommandBar.rows(for: "default browser", tabs: [], shown: nil, history: [], engine: .google).rows.first?.url == "setDefaultBrowser")
    }
}
