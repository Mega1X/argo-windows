import ArgoCore
import Foundation
import Testing
@testable import ArgoCoreC

/// Change Icon…: a tab's own icon, kept where the Mac keeps it.
@Suite struct TabIconsTests {
    private func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    @Test func aPickGetsItsOwnKey() throws {
        #expect(TabIcons.emoji(" \u{1F3A8} paint") == "\u{1F3A8}")
        #expect(TabIcons.emoji("\u{1F468}\u{200D}\u{1F4BB}x") == "\u{1F468}\u{200D}\u{1F4BB}")
        #expect(TabIcons.emoji("  ") == nil)
        let emoji = TabIcons.key(picture: false)
        #expect(emoji.hasPrefix("custom-emoji-") && emoji != TabIcons.key(picture: false))
        #expect(!TabCustomIcon.followsTheme(key: emoji))
        #expect(TabIcons.file(for: emoji) == emoji + ".png")
        let picture = TabIcons.key(picture: true)
        #expect(picture.hasPrefix("custom-") && !picture.hasPrefix("custom-emoji-"))
        #expect(TabIcons.file(for: picture) == picture + ".png")
    }

    @Test func onlyACustomIconsKeyNamesAFile() {
        #expect(TabIcons.file(for: "custom-symbol-\(UUID().uuidString.lowercased())") != nil)
        for key in ["", "example.com", "custom-", "custom-site.com", "custom-emoji-../../settings", "../custom-\(UUID().uuidString)"] {
            #expect(TabIcons.file(for: key) == nil)
        }
    }

    @Test func theKeyStaysWithTheTab() throws {
        let key = TabIcons.key(picture: false)
        var tabs = [SidebarTabs.Tab(section: .pinned, id: nil, url: "https://a.example/", title: "A"),
                    SidebarTabs.Tab(section: .today, id: nil, url: "https://b.example/", title: "B")]
        tabs[0].icon = key
        let made = SidebarTabs.write(tabs, into: SidebarDocument.fresh())
        #expect(made.items.first { $0.tab?.url == "https://a.example/" }?.tab?.customIconKey == key)
        #expect(made.items.first { $0.tab?.url == "https://b.example/" }?.tab?.customIconKey == nil)
        // Through the lines the shell reads and writes.
        var read = SidebarTabs.parse(SidebarTabs.lines(SidebarTabs.read(made)))
        #expect(read.map(\.icon) == [key, nil])
        #expect(SidebarTabs.write(read, into: made) == made)
        read[0].icon = nil
        #expect(SidebarTabs.write(read, into: made).items.allSatisfy { $0.tab?.customIconKey == nil })
    }

    @Test func theBoundaryCarriesAPick() {
        let pick = take(argo_core_tab_icon_pick("\u{1F525}", 0)).split(separator: "\t", omittingEmptySubsequences: false)
        #expect(pick.count == 2 && pick[1] == "\u{1F525}")
        #expect(take(argo_core_tab_icon_file(String(pick[0]))) == pick[0] + ".png")
        #expect(take(argo_core_tab_icon_pick("", 1)).hasSuffix("\t"))
        #expect(take(argo_core_tab_icon_pick(" ", 0)).isEmpty)
        #expect(take(argo_core_tab_icon_file("example.com")).isEmpty)
    }

    @Test func theBarFindsIt() {
        #expect(CommandBar.commands.contains { $0.id == "changeTabIcon" && $0.name == "Change Icon…" })
        #expect(CommandBar.commands.contains { $0.id == "useSiteIcon" && $0.name == "Use Site Icon" })
    }
}
