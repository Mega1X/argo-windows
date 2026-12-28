import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// The sidebar with the mouse: its rows' menus, where a drag lands, and the edge's drag.
struct SidebarMouseTests {
    func ids(_ json: String) -> [String] { SidebarMenu.lines(json).split(separator: "\n").map { String($0.prefix { $0 != "\t" }) } }

    @Test func aTodayTabsMenuIsTheMacs() {
        let json = #"{"kind":"tab","web":true,"open":true,"others":true,"space":"A","spaces":[["A","One"],["B","Two"]]}"#
        #expect(ids(json) == ["copyLink", "-", "changeIcon", "rename", "mute", "customize", "-", "addSplit", "duplicate", ">", "moveTo:A",
                              "moveTo:B", "-", "moveToNew", "<", "-", "archive", "archiveOthers", "archiveBelow"])
        let lines = SidebarMenu.lines(json).split(separator: "\n")
        #expect(lines.contains("moveTo:A\tOne\tc") && lines.contains("moveTo:B\tTwo\t"))
        #expect(lines.contains("archiveOthers\tArchive Other Tabs\t") && lines.contains("archiveBelow\tArchive Tabs Below\td"))
    }

    @Test func whatItHasChangesTheRows() {
        #expect(ids(#"{"kind":"pinned","web":true,"named":true,"customIcon":true,"muted":true}"#)
            == ["copyLink", "-", "changeIcon", "siteIcon", "rename", "pageTitle", "mute", "-", "duplicate", "-", "archive"])
        #expect(SidebarMenu.lines(#"{"kind":"pinned","muted":true}"#).contains("mute\tUnmute"))
        #expect(SidebarMenu.lines(#"{"kind":"split","vertical":true}"#).contains("Convert to Horizontal Split View"))
        // A private window's tabs are kept nowhere: nothing to name, move or archive.
        #expect(ids(#"{"kind":"tab","web":true,"open":true,"isPrivate":true,"spaces":[["A",""],["B",""]]}"#)
            == ["copyLink", "-", "mute", "-", "duplicate", "-", "archive", "archiveOthers", "archiveBelow"])
        #expect(ids(#"{"kind":"space","isPrivate":true}"#) == ["newTab"])
        #expect(ids(#"{"kind":"nothing"}"#).isEmpty && ids("").isEmpty)
    }

    @Test func aPinnedTabsPageCanChange() {
        #expect(ids(#"{"kind":"pinned","web":true,"home":true,"away":true}"#)
            == ["copyLink", "-", "changeIcon", "rename", "editPinnedURL", "replacePinnedURL", "mute", "-", "duplicate", "-", "archive"])
        #expect(SidebarMenu.lines(#"{"kind":"favorite","home":true}"#).contains("replacePinnedURL\tReplace Pinned URL with Current\td"))
    }

    /// Pinning had to be typed in the bar.
    @Test func aTabIsPinnedFromItsMenu() {
        let folders = #""folders":[["F","Recipes"],["G",""]]"#
        #expect(ids(#"{"kind":"tab","web":true,"pins":true}"#).prefix(8)
            == ["copyLink", "-", "pin", "favorite", ">", "toNewFolder", "<", "-"])
        let today = SidebarMenu.lines(#"{"kind":"tab","web":true,"pins":true,\#(folders)}"#).split(separator: "\n")
        #expect(today.contains("pin\tPin Tab\t") && today.contains("favorite\tAdd to Favorites\t"))
        #expect(today.contains("toFolder:F\tRecipes\t") && today.contains("toFolder:G\tUntitled\t"))
        let pinned = SidebarMenu.lines(#"{"kind":"pinned","web":true,"pins":true,"home":true,"away":true,"folder":"F",\#(folders)}"#)
            .split(separator: "\n")
        #expect(pinned.contains("pin\tUnpin Tab\t") && pinned.contains("reset\tReset Pinned Tab\t"))
        #expect(pinned.contains("toFolder:F\tRecipes\tc") && pinned.last == "archive\tArchive Tab\t")
        #expect(SidebarMenu.lines(#"{"kind":"pinned","pins":true,"home":true}"#).contains("reset\tReset Pinned Tab\td"))
        let favorite = SidebarMenu.lines(#"{"kind":"favorite","pins":true}"#)
        #expect(favorite.contains("pin\tPin Tab\t") && favorite.contains("favorite\tRemove from Favorites\t"))
        // Never in a private window; a pane can be pinned out of its split.
        #expect(!ids(#"{"kind":"tab","pins":true,"isPrivate":true}"#).contains("pin"))
        #expect(ids(#"{"kind":"pane","pins":true,"open":true}"#).prefix(5) == ["separate", "expandPane", "-", "pin", "favorite"])
        #expect(SidebarMenu.lines(#"{"kind":"picked","count":2,"pins":true}"#).contains("pin\tPin Tabs\t"))
        #expect(SidebarMenu.lines(#"{"kind":"picked","count":2,"pins":true,"pinned":true}"#).contains("pin\tUnpin Tabs\t"))
        #expect(ids(#"{"kind":"split","open":true}"#).contains("copySplit") && !ids(#"{"kind":"split"}"#).contains("copySplit"))
    }

    @Test func theSpacesMenuHasItsCommands() {
        let plain = ids(#"{"kind":"space","spaces":[["A","One"]]}"#)
        #expect(plain == ["editSpace", "editTheme", ">", "spaceEngine:", "spaceEngine:google", "spaceEngine:duckduckgo", "spaceEngine:bing",
                          "spaceEngine:kagi", "<", "-", "newTab", "newFolder", "newLiveFolder", "-", "clearToday", "-", "newSpace",
                          "manageSpaces", "deleteSpace", "-", "toggleToolbar"])
        let full = SidebarMenu.lines(#"{"kind":"space","pinned":true,"collapsed":true,"engine":"bing","folders":[["F","R"]],"spaces":[["A",""],["B",""]]}"#)
            .split(separator: "\n")
        #expect(full.contains("collapsePinned\tExpand Pinned Tabs\t") && full.contains("resetSpaceTabs\tReset All Pinned Tabs\t"))
        #expect(full.contains("collapseAllFolders\tCollapse All Folders\t") && full.contains("spaceEngine:bing\tBing\tc"))
        #expect(full.contains("deleteSpace\tDelete Space…\t") && !plain.contains("collapsePinned"))
    }

    @Test func theToolbarHidesFromItsMenu() {
        #expect(SidebarMenu.lines(#"{"kind":"toolbar"}"#) == "copyURL\tCopy URL\td\n-\t\t\ntoggleToolbar\tShow Toolbar Above the Page\t")
        #expect(SidebarMenu.lines(#"{"kind":"toolbar","web":true,"open":true,"hides":true}"#)
            == "copyURL\tCopy URL\t\n-\t\t\nautoHideToolbar\tAutomatically Hide Toolbar\tc\ntoggleToolbar\tHide Toolbar\t")
        // On the address it edits the address too, and the space's menu has the switch for whoever looks there.
        #expect(ids(#"{"kind":"toolbar","field":true}"#)
            == ["fieldCut", "fieldCopy", "fieldPaste", "pasteAndGo", "-", "copyURL", "-", "toggleToolbar"])
        #expect(SidebarMenu.lines(#"{"kind":"toolbar","field":true}"#).contains("fieldCut\tCut\td"))
        #expect(SidebarMenu.lines(#"{"kind":"toolbar","field":true,"selected":true}"#).contains("fieldCut\tCut\t\n"))
        #expect(SidebarMenu.lines(#"{"kind":"space","toolbar":true}"#).hasSuffix("toggleToolbar\tHide Toolbar\t"))
        // A split's never hides by itself.
        #expect(!ids(#"{"kind":"toolbar","open":true,"hides":true,"inSplit":true}"#).contains("autoHideToolbar"))
    }

    @Test func severalPickedTabsHaveOneMenu() {
        let json = #"{"kind":"picked","count":3,"web":true,"panes":4,"space":"A","spaces":[["A","One"]]}"#
        #expect(ids(json) == ["copyLinks", "-", "mute", "-", "openInSplitView", "duplicate", ">", "moveTo:A", "-", "moveToNew", "<",
                              "newFolder", "-", "archive"])
        #expect(SidebarMenu.lines(json).contains("newFolder\tNew Folder with 3 Items\t"))
        // More than a split holds dims it; a pane among them takes it away.
        #expect(SidebarMenu.lines(#"{"kind":"picked","count":5,"panes":4}"#).contains("openInSplitView\tOpen in Split View\td"))
        #expect(!ids(#"{"kind":"picked","count":2,"inSplit":true}"#).contains("openInSplitView"))
        #expect(ids(#"{"kind":"picked","count":2,"web":true,"isPrivate":true,"spaces":[["A",""]]}"#)
            == ["copyLinks", "-", "mute", "-", "duplicate", "-", "archive"])
    }

    @Test func clicksPickTabs() {
        let rows = ["1", "2", "3", "4", "5"]
        func pick(_ id: String, _ range: Bool = false, _ picked: [String] = [], open: String = "2", anchor: String = "") -> [String] {
            SidebarPicks.picking(id, range: range, rows: rows, picked: picked, open: open, anchor: anchor)
        }
        // The open tab comes along; a second click lets one go.
        #expect(pick("4") == ["2", "4"])
        #expect(pick("4", false, ["2", "4"]) == ["2"])
        #expect(pick("2") == [])
        // Shift adds the run from the last one clicked, else from the open tab.
        #expect(pick("5", true) == ["2", "3", "4", "5"])
        #expect(pick("3", true, ["1", "5"], anchor: "5") == ["1", "3", "4", "5"])
        #expect(pick("1", true, open: "9") == ["1"])
        // A tab that went, or one that isn't listed, is left out.
        #expect(pick("4", false, ["2", "8"]) == ["2", "4"])
        #expect(pick("8", false, ["2"]) == ["2"])
        let c = argo_core_sidebar_pick("3", 1, "1\n2\n3", "", "1", "")
        defer { argo_core_free(c) }
        #expect(String(cString: c) == "1\n2\n3")
    }

    /// Favorite; pinned folder F (open, one tab), pinned tab; line; Today: a, group G (b, c), split S (d, e), f.
    let rows = SidebarRowDrop.rows("""
    t1\tt\tfavorite\t\t\t0\t0\t0\t30
    fF\tf\tpinned\t\t\t0\t1\t30\t30
    t2\tt\tpinned\tF\t\t1\t0\t60\t30
    t3\tt\tpinned\t\t\t0\t0\t90\t30
    d\td\t\t\t\t0\t0\t120\t10
    t4\tt\ttoday\t\t\t0\t0\t130\t30
    gG\tg\ttoday\tt5\tG\t0\t1\t160\t30
    t5\tt\ttoday\t\tG\t1\t0\t190\t30
    t6\tt\ttoday\t\tG\t1\t0\t220\t30
    sS\ts\ttoday\tt7\t\t0\t1\t250\t30
    t7\tp\ttoday\t\t\t1\t0\t280\t30
    t8\tp\ttoday\t\t\t1\t0\t310\t30
    t9\tt\ttoday\t\t\t0\t0\t340\t30
    """)

    func land(_ key: String, _ y: Double) -> SidebarRowDrop.Landing? { SidebarRowDrop.landing(key, y: y, rows: rows) }

    @Test func aDragLandsBetweenRows() {
        #expect(rows.count == 13)
        #expect(land("t9", 135) == .init(section: "today", before: "t4", line: 130, depth: 0))
        // Between Today's first tab and the group below it.
        #expect(land("t9", 155) == .init(section: "today", before: "t5", line: 160, depth: 0))
        #expect(land("t9", 185) == .init(section: "today", group: "G", before: "t5", line: 190, depth: 1))
        #expect(land("t9", 215) == .init(section: "today", group: "G", before: "t6", line: 220, depth: 1))
        // The group's end, before the split.
        #expect(land("t4", 245) == .init(section: "today", group: "G", before: "t7", line: 250, depth: 1))
        // Above and below a split, never in it.
        #expect(land("t4", 285) == .init(section: "today", before: "t7", line: 250, depth: 0))
        #expect(land("t4", 325) == .init(section: "today", before: "t9", line: 340, depth: 0))
        // Past the last row.
        #expect(land("t4", 900) == .init(section: "today", before: "", line: 370, depth: 0))
    }

    @Test func aDragPinsAndFiles() {
        #expect(land("t4", 45) == .init(section: "pinned", folder: "F", line: 60, depth: 1))
        #expect(land("t4", 58) == .init(section: "pinned", folder: "F", before: "t2", line: 60, depth: 1))
        #expect(land("t4", 85) == .init(section: "pinned", folder: "F", line: 90, depth: 1))
        #expect(land("t4", 95) == .init(section: "pinned", before: "t3", line: 90, depth: 0))
        #expect(land("t4", 124) == .init(section: "pinned", line: 120, depth: 0))
        #expect(land("t4", 5) == .init(section: "favorite", before: "t1", line: 0, depth: 0))
        #expect(land("t2", 118) == .init(section: "pinned", line: 120, depth: 0))
    }

    @Test func aDropThatChangesNothingIsNone() {
        #expect(land("t4", 140) == nil)
        #expect(land("t3", 85) != nil)
        #expect(land("t3", 124) == nil)
        #expect(land("t2", 45) == nil && land("t2", 58) == nil)
        #expect(land("t9", 900) == nil && land("t9", 335) == nil)
        // A folder stays out of itself and of Today; panes, groups and splits aren't dragged.
        #expect(land("fF", 75) == nil && land("fF", 140) == nil)
        #expect(land("fF", 118) == .init(section: "pinned", line: 120, depth: 0))
        #expect(land("t7", 140) == nil && land("gG", 340) == nil && land("missing", 5) == nil)
    }

    @Test func aLiveFolderFillsItself() {
        let live = SidebarRowDrop.rows("fL\tl\tpinned\t\t\t0\t1\t0\t30\nt1\tx\tpinned\tL\t\t1\t0\t30\t30\nt2\tt\tpinned\t\t\t0\t0\t60\t30")
        #expect(SidebarRowDrop.landing("t1", y: 80, rows: live) == nil)
        #expect(SidebarRowDrop.landing("t2", y: 40, rows: live) == nil)
        #expect(SidebarRowDrop.landing("t2", y: 5, rows: live) == .init(section: "pinned", before: "fL", line: 0, depth: 0))
    }

    @Test func theEdgeIsTheMacs() {
        argo_core_sidebar_resize_begin(248)
        #expect(argo_core_sidebar_resize_move(40, 400) == 288)
        #expect(argo_core_sidebar_resize_move(-15, 10) == 228)
        #expect(argo_core_sidebar_resize_move(-100, 400) == 164)
        #expect(argo_core_sidebar_resize_move(-200, 400) == 0)
        #expect(argo_core_sidebar_resize_move(900, 400) == 500)
    }

    @Test func theWidthIsKept() {
        #expect(KeptSidebarWidth.read(nil) == 0 && KeptSidebarWidth.read(#"{"sidebarWidth":240}"#) == 0)
        let kept = KeptSidebarWidth.setting(300, in: #"{"windows":[],"other":1}"#)
        #expect(KeptSidebarWidth.read(kept) == 300 && kept.contains("\"other\""))
        #expect(KeptSidebarWidth.read(KeptSidebarWidth.setting(240, in: nil)) == 241)
        #expect(KeptSidebarWidth.read(KeptSidebarWidth.setting(9000, in: nil)) == 500)
    }

    @Test func archivingIsTheProfiles() throws {
        let work = UUID(), folder = "Profile \(work.uuidString)"
        func after(_ json: String?, _ profile: String) -> String? {
            SettingsPage.rows(json, profile: profile).first { $0.key == "autoArchive" }?.value
        }
        #expect(after(nil, "") == "twelveHours")
        let never = try #require(SettingsPage.setting("autoArchive", to: "|never|\(folder)", in: nil))
        #expect(after(never, "") == "never" && after(never, folder) == "twelveHours")
        let week = try #require(SettingsPage.setting("autoArchive", to: "\(folder)|sevenDays|", in: never))
        #expect(after(week, folder) == "sevenDays" && after(week, "") == "never")
        #expect(SettingsPage.setting("autoArchive", to: "|soon|", in: nil) == nil)
        #expect(SettingsPage.setting("autoArchive", to: "never", in: nil) == nil)
        #expect(settingsLoaded(SettingsPage.setting("splitMorePanes", to: "1", in: nil)).settings.splitMorePanes)
    }
}
