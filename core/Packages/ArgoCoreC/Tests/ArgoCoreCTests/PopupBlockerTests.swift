import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// The pop-up blocker: what is held back, the menu the button opens and what opening leaves on the list.
struct PopupBlockerTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    @Test func aPopUpWithoutAClickIsHeldBack() {
        for disposition in [3, 4, 5, 6] {
            #expect(PopupBlocker.blocks(userGesture: false, disposition: disposition, allowed: false))
            #expect(argo_core_popup_blocks(0, Int32(disposition), 0) == 1)
        }
    }

    @Test func aClickOrAnAllowedSiteLetsItOpen() {
        #expect(!PopupBlocker.blocks(userGesture: true, disposition: 5, allowed: false))
        #expect(!PopupBlocker.blocks(userGesture: false, disposition: 5, allowed: true))
        #expect(argo_core_popup_blocks(1, 3, 0) == 0)
        #expect(argo_core_popup_blocks(0, 6, 1) == 0)
    }

    @Test func onlyANewTabOrWindowIsAPopUp() {
        // Unknown, the same tab, a singleton tab, a download, incognito, ignored, switch to tab, picture in picture.
        for disposition in [0, 1, 2, 7, 8, 9, 10, 11] {
            #expect(argo_core_popup_blocks(0, Int32(disposition), 0) == 0)
        }
    }

    @Test func theMenuListsEachAddressOnce() {
        let list = "4\thttps://www.ads.example/win/\n5\thttps://shop.example/deal\n6\thttps://www.ads.example/win/"
        #expect(take(argo_core_popups_menu(list, "https://www.example.com/page")) == """
            b\tPop-ups Blocked
            h\t2 Pop-ups Blocked on This Page
            p\t4\tads.example/win/
            p\t5\tshop.example/deal
            a\tOpen All 2 Pop-ups
            s\tAlways Allow Pop-ups from example.com
            """)
    }

    @Test func oneWaitingHasNoOpenAll() {
        #expect(take(argo_core_popups_menu("9\thttps://example.org/", "https://example.com/")) == """
            b\tPop-up Blocked
            h\t1 Pop-up Blocked on This Page
            p\t9\texample.org
            s\tAlways Allow Pop-ups from example.com
            """)
    }

    @Test func aPageWithoutASiteHasNoAllow() {
        let menu = take(argo_core_popups_menu("1\thttps://example.org/", "file:///C:/page.html"))
        #expect(menu.hasPrefix("b\tPop-up Blocked") && !menu.contains("s\t"))
    }

    @Test func nothingWaitingIsNoMenu() {
        #expect(take(argo_core_popups_menu("", "https://example.com/")) == "")
        #expect(take(argo_core_popups_menu(nil, nil)) == "")
        #expect(take(argo_core_popups_menu("x\thttps://a.example/\n2\t", "https://example.com/")) == "")
    }

    @Test func openingOneLeavesTheRest() {
        let list = "1\thttps://a.example/\n2\thttps://b.example/\n3\thttps://a.example/"
        // Its address the page asked for twice opens once and leaves the list.
        #expect(take(argo_core_popups_open(list, 1)) == "o\thttps://a.example/\nr\t2\thttps://b.example/")
        #expect(take(argo_core_popups_open(list, 2)) == """
            o\thttps://b.example/
            r\t1\thttps://a.example/
            r\t3\thttps://a.example/
            """)
    }

    @Test func openAllInThePagesOrder() {
        let list = "7\thttps://b.example/\n8\thttps://a.example/\n9\thttps://b.example/"
        #expect(take(argo_core_popups_open(list, -1)) == "o\thttps://b.example/\no\thttps://a.example/")
        #expect(take(argo_core_popups_open("", -1)) == "")
        #expect(take(argo_core_popups_open(list, 42)) == """
            r\t7\thttps://b.example/
            r\t8\thttps://a.example/
            r\t9\thttps://b.example/
            """)
    }

    @Test func aClickedLinkTakesItsPopUpOff() {
        let list = "1\thttps://a.example/\n2\thttps://b.example/\n3\thttps://a.example/"
        #expect(take(argo_core_popups_opened(list, "https://a.example/")) == "2\thttps://b.example/")
        #expect(take(argo_core_popups_opened(list, "https://c.example/")) == list)
    }

    @Test func alwaysAllowIsKeptInSettingsPerSite() {
        let on = take(argo_core_settings_set(#"{"searchEngine": "bing", "futureKey": 3}"#, "popupsSite", "https://www.example.com/a"))
        #expect(on.contains("\"popupsAllowedSites\" : [\n    \"example.com\"\n  ]") && on.contains("bing") && on.contains("futureKey"))
        #expect(argo_core_popups_allowed(on, "https://example.com/b") == 1)
        #expect(argo_core_popups_allowed(on, "https://other.example/") == 0)
        #expect(argo_core_popups_allowed(nil, "https://example.com/") == 0)
        // The Mac's settings still load from it.
        #expect(settingsLoaded(on).ok && settingsLoaded(on).settings.searchEngine == .bing)
        let off = take(argo_core_settings_set(on, "popupsSite", "https://example.com/"))
        #expect(!off.contains("popupsAllowedSites") && argo_core_popups_allowed(off, "https://example.com/") == 0)
        #expect(take(argo_core_settings_set(nil, "popupsSite", "file:///C:/a.html")) == "")
    }

    @Test func theBarHasThem() {
        for (typed, id) in [("popups", "openBlockedPopups"), ("open blocked pop-ups", "openBlockedPopups"),
                            ("allow pop-ups", "popupsSite"), ("allow popups", "popupsSite")] {
            let r = CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google)
            #expect(r.rows.first?.url == id, "\(typed)")
        }
        // Over the website check's own tab, whose title is Pop-up.
        let tabs = [CommandBar.Tab(title: "Pop-up", url: "http://127.0.0.1:4321/popup", age: 5)]
        for (typed, id) in [("open blocked pop-ups", "openBlockedPopups"), ("allow pop-ups", "popupsSite")] {
            let r = CommandBar.rows(for: typed, tabs: tabs, shown: 0, history: [], engine: .google)
            #expect(r.rows.first?.url == id, "\(typed)")
        }
        // Picture in Picture keeps its own words.
        let pip = CommandBar.rows(for: "pop out", tabs: [], shown: nil, history: [], engine: .google)
        #expect(pip.rows.first?.url == "pictureInPicture")
    }
}
