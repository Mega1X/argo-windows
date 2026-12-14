import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// Developer Mode for this Site: Arc's default hosts, the bar's switch and the line under a tab's title.
struct DeveloperModeTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    @Test func localhostIsInItByItself() {
        #expect(take(argo_core_developer_subtitle(nil, "http://localhost:3000/app")) == "localhost:3000")
        #expect(take(argo_core_developer_subtitle(nil, "http://127.0.0.1/")) == "127.0.0.1")
        #expect(take(argo_core_developer_subtitle(nil, "http://shop.localhost:8080/")) == "shop.localhost:8080")
        #expect(take(argo_core_developer_subtitle(nil, "https://example.com/")) == "")
    }

    @Test func theBarsSwitchTurnsASiteOnAndOff() {
        let page = "https://www.example.com:8443/a"
        let on = take(argo_core_settings_set(#"{"searchEngine": "bing"}"#, "developerSite", page))
        #expect(on.contains("developerHosts") && on.contains("bing"))
        #expect(take(argo_core_developer_subtitle(on, "https://example.com:8443/b")) == "example.com:8443")
        let off = take(argo_core_settings_set(on, "developerSite", page))
        #expect(take(argo_core_developer_subtitle(off, page)) == "")
        // localhost turned off stays off, and on again.
        let localOff = take(argo_core_settings_set(nil, "developerSite", "http://localhost:3000/"))
        #expect(take(argo_core_developer_subtitle(localOff, "http://localhost:3000/")) == "")
        let localOn = take(argo_core_settings_set(localOff, "developerSite", "http://localhost:3000/"))
        #expect(take(argo_core_developer_subtitle(localOn, "http://localhost:3000/")) == "localhost:3000")
        // Not a website.
        #expect(take(argo_core_settings_set(nil, "developerSite", "file:///C:/a.html")).isEmpty)
    }

    @Test func theBarHasIt() {
        let r = CommandBar.rows(for: "developer mode", tabs: [], shown: nil, history: [], engine: .google)
        #expect(r.rows.first?.url == "toggleDeveloperMode")
    }
}
