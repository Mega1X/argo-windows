@testable import ArgoCoreC
import Foundation
import Testing

/// The menu of a right click on a page, where a click with a key held opens a link, and a site's icon file.
struct PageMenuTests {
    func ids(_ change: (inout PageMenu.Place) -> Void) -> [String] {
        var place = PageMenu.Place()
        place.page = "https://example.com/"
        change(&place)
        return PageMenu.items(place, engine: .google).map(\.id)
    }

    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    @Test func aPlainPage() {
        #expect(ids { _ in } == ["back", "forward", "reload", "", "savePageAs", "print", "viewSource", "", "inspect"])
        #expect(ids { $0.page = "data:text/html,x" } == ["back", "forward", "reload", "", "savePageAs", "print", "", "inspect"])
    }

    @Test func theTabOnScreenIsKeptFromItsPage() {
        let base = ["back", "forward", "reload", "", "savePageAs", "print", "viewSource", ""]
        let more = [">", "share", "copyURLMarkdown", "capturePage", "captureFullPage", "capturePortrait", "pictureInPicture", "pageLens"]
        #expect(ids { $0.shownTab = true; $0.pins = true }
            == base + ["pinTab", "favoriteTab"] + more + ["", "argoAskPage", "argoSummarizePage", "newBoost", "<", "", "inspect"])
        #expect(ids { $0.shownTab = true; $0.isPrivate = true } == base + more + ["<", "", "inspect"])
        #expect(!ids { $0.shownTab = true; $0.pins = true; $0.link = "https://a.example/" }.contains("pinTab"))
        let lines = take(argo_core_page_menu("google", "https://example.com/", "", "", 0, "", 16 | 32 | 64)).components(separatedBy: "\n")
        #expect(lines.contains("pinTab\t1\tUnpin Tab") && lines.contains("favoriteTab\t1\tAdd to Favorites"))
        #expect(take(argo_core_page_menu("google", "https://example.com/", "", "", 0, "", 16 | 32 | 128)).contains("Remove from Favorites"))
    }

    @Test func aLink() {
        #expect(ids { $0.link = "https://a.example/" }
            == ["linkTab", "linkSplit", "linkLittle", "linkIncognito", "", "linkSave", "linkCopy", "", "inspect"])
        // A private window opens nothing in the person's own profile.
        #expect(ids { $0.link = "https://a.example/"; $0.isPrivate = true } == ["linkTab", "", "linkSave", "linkCopy", "", "inspect"])
        #expect(ids { $0.link = "javascript:void(0)" } == ["linkCopy", "", "inspect"])
        #expect(ids { $0.link = "mailto:a@example.com" } == ["linkCopy", "", "inspect"])
    }

    @Test func picturesAndVideos() {
        #expect(ids { $0.media = .image; $0.source = "https://a.example/i.png" }
            == ["sourceTab", "sourceSave", "imageCopy", "sourceCopy", "", "inspect"])
        #expect(ids { $0.media = .image; $0.source = "data:image/png;base64,x" } == ["imageCopy", "", "inspect"])
        #expect(ids { $0.media = .video; $0.source = "blob:https://a.example/1" }.first == "back")
    }

    @Test func aSelection() {
        #expect(ids { $0.selection = "marsh birds" } == ["copy", "search", "", "inspect"])
        #expect(ids { $0.selection = "marsh"; $0.editable = true } == ["search", "", "inspect"])
        #expect(ids { $0.editable = true } == ["inspect"])
        #expect(ids { $0.selection = " \n " }.first == "back")
        var place = PageMenu.Place()
        place.selection = "one\n two\tthree " + String(repeating: "x", count: 60)
        let title = PageMenu.items(place, engine: .duckduckgo)[1].title
        #expect(title.hasPrefix("Search DuckDuckGo for “one two three xxx") && title.hasSuffix("x…”"))
    }

    @Test func throughTheCFunction() {
        let lines = take(argo_core_page_menu("google", "https://example.com/", "", "", 0, "", 2)).components(separatedBy: "\n")
        #expect(lines[0] == "back\t1\tBack" && lines[1] == "forward\t0\tForward" && lines[3] == "")
    }

    @Test func clicksWithAKeyHeld() {
        func click(_ disposition: Int32, _ gesture: Int32 = 1, _ isPrivate: Int32 = 0) -> String {
            take(argo_core_link_click(disposition, gesture, isPrivate))
        }
        #expect(click(1) == "page" && click(0) == "page" && click(9) == "page")
        #expect(click(4) == "behind")
        #expect(click(3) == "front")
        #expect(click(6) == "little" && click(6, 1, 1) == "front")
        #expect(click(7) == "save")
        #expect(click(4, 0) == "nothing")
    }

    @Test func aSitesIconFile() {
        #expect(take(argo_core_site_icon_file("https://WWW.Example.com/a?b")) == "www.example.com.png")
        #expect(take(argo_core_site_icon_file("http://127.0.0.1:8080/")) == "127.0.0.1.png")
        #expect(take(argo_core_site_icon_file("data:text/html,x")) == "")
        #expect(take(argo_core_site_icon_file("")) == "")
    }

    @Test func openLinkInNewTabFollowsItsSetting() {
        #expect(privacySwitches(nil).contains("linksInFront=0"))
        #expect(privacySwitches("{\"openLinksInForeground\": true}").contains("linksInFront=1"))
        let turned = SettingsPage.setting("openLinksInForeground", to: "1", in: nil)
        #expect(turned?.contains("openLinksInForeground") == true)
        #expect(SettingsPage.rows(turned).first { $0.key == "openLinksInForeground" }?.value == "1")
    }
}
