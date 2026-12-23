@testable import ArgoCoreC
import Foundation
import Testing

/// What a page asks its browser for: the words of each question, and what is never asked or handed over.
struct PageAsksTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> [String] {
        defer { argo_core_free(p) }
        return String(cString: p).components(separatedBy: "\n")
    }

    @Test func permissionsAskInTheMacsWords() {
        #expect(take(argo_core_ask_permission("https://maps.example.com/", 1 << 8))
            == ["maps.example.com wants to use your location", "", "Allow", "Block"])
        #expect(take(argo_core_ask_permission("https://mail.example.com", 1 << 15))[0] == "mail.example.com wants to show notifications")
        #expect(take(argo_core_ask_permission("http://example.com", 1 << 4))[0]
            == "http://example.com wants to see text and images copied to the clipboard")
        // Every bit the engine has says what it gives; one it adds later says so.
        for bit in UInt32(0)...29 {
            #expect(!take(argo_core_ask_permission("https://example.com", 1 << bit))[0].contains("is asking for a browser permission"))
        }
        #expect(take(argo_core_ask_permission("https://example.com", 1 << 30))[0] == "example.com is asking for a browser permission")
    }

    @Test func theCameraMicrophoneAndScreen() {
        #expect(take(argo_core_ask_media("https://meet.example.com/", 3))[0] == "meet.example.com wants to use your camera and microphone")
        #expect(take(argo_core_ask_media("https://meet.example.com/", 1))[0] == "meet.example.com wants to use your microphone")
        let screen = take(argo_core_ask_media("https://meet.example.com/", 12))
        #expect(screen[0] == "meet.example.com wants to share your screen")
        #expect(screen[1].contains("everything on your screens and what this PC plays"))
        #expect(screen[2] == "Share Screen")
        #expect(take(argo_core_ask_media("https://meet.example.com/", 0)) == [""])
    }

    @Test func aLongNameKeepsItsEnd() {
        let long = "https://paypal.com." + String(repeating: "a", count: 80) + ".evil.example"
        let shown = take(argo_core_ask_permission(long, 1 << 8))[0]
        #expect(shown.hasPrefix("…") && shown.contains(".evil.example wants") && !shown.contains("paypal"))
        #expect(take(argo_core_ask_permission("https://a.example\nAllow", 1 << 8)).count == 4)
    }

    @Test func onlyThePagesOwnServerAsksForASignIn() {
        let own = take(argo_core_ask_sign_in("intranet.example", 443, 0, "https://intranet.example/reports", "https://intranet.example/"))
        #expect(own == ["intranet.example asks for a user name and password", "", "Sign In", "Cancel"])
        #expect(take(argo_core_ask_sign_in("127.0.0.1", 8080, 0, "http://127.0.0.1:8080/x", ""))[0..<2]
            == ["127.0.0.1:8080 asks for a user name and password", "Your connection to this site isn’t private."])
        // A picture from elsewhere asks nothing.
        #expect(take(argo_core_ask_sign_in("evil.example", 443, 0, "https://news.example/", "https://news.example/")) == [""])
        #expect(take(argo_core_ask_sign_in("proxy.example", 3128, 1, "https://news.example/", ""))[0].hasPrefix("The proxy proxy.example:3128"))
        #expect(take(argo_core_ask_sign_in("", 0, 0, "", "")) == [""])
    }

    @Test func linksToOtherApps() {
        #expect(take(argo_core_app_link("spotify:track:1")) == ["ask"])
        #expect(take(argo_core_app_link("mailto:a@example.com")) == ["open"])
        #expect(take(argo_core_app_link("https://example.com/")) == ["page"])
        for url in ["ms-msdt:/id", "search-ms:query=x", "shell:startup", "vbscript:x", "MS-Officecmd:{}", "argo:x"] {
            #expect(take(argo_core_app_link(url)) == ["refuse"])
            #expect(take(argo_core_app_link_handed(url)) == [""])
        }
        #expect(take(argo_core_ask_app("Spotify", "https://open.spotify.com/x"))
            == ["Open Spotify?", "open.spotify.com wants to open this application.", "Open", "Cancel"])
        #expect(take(argo_core_app_link_handed("zoommtg://join?a=1&b=2")) == ["zoommtg://join?a=1&b=2"])
        #expect(take(argo_core_app_link_handed("x-app:a\" --run 'b' \\c|d^e<f>`")) == ["x-app:a%22%20--run%20%27b%27%20%5Cc%7Cd%5Ee%3Cf%3E%60"])
        #expect(take(argo_core_app_link_handed("x-app:" + String(repeating: "a", count: 2100))) == [""])
    }

    @Test func fullScreenSaysHowToLeave() {
        #expect(take(argo_core_full_screen_notice("https://www.youtube.com/watch?v=1")) == ["www.youtube.com is full screen. Press Esc to leave"])
        #expect(take(argo_core_full_screen_notice("data:text/html,x")) == ["Press Esc to leave full screen"])
    }

    @Test func theBarHasFullScreen() {
        #expect(CommandBar.commands.contains { $0.id == "toggleFullScreen" })
        #expect(CommandBar.commands.contains { $0.id == "resetSitePermissions" })
    }
}
