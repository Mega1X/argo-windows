import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// Spaces in sidebar.json, and the command bar's commands, "Switch to" and "Move Tab to" rows.
struct SpacesTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    func twoSpaces() -> (document: SidebarDocument, first: UUID, second: UUID) {
        let fresh = SidebarDocument.fresh()
        let added = Spaces.adding(to: fresh)
        return (added.document, fresh.spaces[0].id, added.id)
    }

    @Test func aNewSpaceComesLastWithItsOwnContainers() throws {
        let (document, first, second) = twoSpaces()
        #expect(Spaces.ordered(document).map(\.id) == [first, second])
        let space = try #require(document.spaces.last)
        #expect(space.title == "Space 2")
        for id in [space.favoritesContainerID, space.pinnedContainerID, space.todayContainerID] {
            #expect(document.items.contains { $0.id == id })
        }
        #expect(Spaces.adding(to: document).document.spaces.last?.title == "Space 3")
        // The Mac reads it back.
        let data = try Store.encoder.encode(document)
        let read = try Store.decoder.decode(SidebarDocument.self, from: data)
        #expect(read.spaceOrder == [first, second])
    }

    @Test func eachSpaceKeepsItsOwnTodayTabs() {
        let (document, first, second) = twoSpaces()
        var d = TodayTabs.write([TodayTab(id: nil, url: "https://a.example/", title: "A")], into: document, space: first)
        d = TodayTabs.write([TodayTab(id: nil, url: "https://b.example/", title: "B")], into: d, space: second)
        #expect(TodayTabs.read(d, space: first).map(\.url) == ["https://a.example/"])
        #expect(TodayTabs.read(d, space: second).map(\.url) == ["https://b.example/"])
        #expect(TodayTabs.read(d).map(\.url) == ["https://a.example/"])  // nil: the first space
        #expect(TodayTabs.read(d, space: UUID()).map(\.url) == ["https://a.example/"])
    }

    @Test func aMovedTabGoesLastInTheOtherSpace() {
        let (document, _, second) = twoSpaces()
        var d = TodayTabs.write([TodayTab(id: nil, url: "https://b.example/", title: "B")], into: document, space: second)
        d = Spaces.addingTab(url: "https://m.example/", title: "M", to: second, in: d)
        #expect(TodayTabs.read(d, space: second).map(\.url) == ["https://b.example/", "https://m.example/"])
        #expect(Spaces.addingTab(url: "https://x.example/", title: "", to: UUID(), in: d) == d)
    }

    @Test func manageSpacesPutsASpaceInItsNewPlace() {
        let (document, first, second) = twoSpaces()
        #expect(Spaces.moving(second, to: 0, in: document).spaceOrder == [second, first])
        #expect(Spaces.moving(first, to: 9, in: document).spaceOrder == [second, first])
        #expect(Spaces.moving(first, to: -3, in: document).spaceOrder == [first, second])
        #expect(Spaces.moving(UUID(), to: 0, in: document).spaceOrder == document.spaceOrder)
        // A space the order left out joins it where it's shown, last, before it moves.
        var unordered = document
        unordered.spaceOrder = [second]
        #expect(Spaces.moving(second, to: 1, in: unordered).spaceOrder == [first, second])
        // Through the C function, on sidebar.json's text.
        let json = String(decoding: try! Store.encoder.encode(document), as: UTF8.self)
        let moved = argo_core_sidebar_move_space(json, second.uuidString, 0)
        defer { argo_core_free(moved) }
        let read = try! Store.decoder.decode(SidebarDocument.self, from: Data(String(cString: moved).utf8))
        #expect(read.spaceOrder == [second, first])
    }

    @Test func theEditorNamesASpace() {
        let (document, _, second) = twoSpaces()
        #expect(Spaces.renaming(second, to: "  Work  ", in: document).spaces.last?.title == "Work")
        #expect(Spaces.renaming(second, to: "   ", in: document).spaces.last?.title == "Space")
        let long = String(repeating: "w", count: Space.maximumTitleLength + 9)
        #expect(Spaces.renaming(second, to: long, in: document).spaces.last?.title.count == Space.maximumTitleLength)
        #expect(Spaces.renaming(UUID(), to: "Work", in: document) == document)
    }

    @Test func aDeletedSpaceTakesEverythingItHeld() throws {
        let (document, first, second) = twoSpaces()
        var d = TodayTabs.write([TodayTab(id: nil, url: "https://a.example/", title: "A")], into: document, space: first)
        d = TodayTabs.write([TodayTab(id: nil, url: "https://b.example/", title: "B"),
                             TodayTab(id: nil, url: "https://c.example/", title: "C")], into: d, space: second)
        let space = try #require(d.spaces.last)
        #expect(Spaces.tabs(of: second, in: d).map(\.url) == ["https://b.example/", "https://c.example/"])
        let left = try #require(Spaces.deleting(second, from: d))
        #expect(left.spaces.map(\.id) == [first])
        #expect(left.spaceOrder == [first])
        for id in [space.favoritesContainerID, space.pinnedContainerID, space.todayContainerID] {
            #expect(!left.items.contains { $0.id == id })
        }
        #expect(!left.items.contains { $0.tab?.url == "https://b.example/" })
        #expect(TodayTabs.read(left, space: first).map(\.url) == ["https://a.example/"])
        // The last space stays.
        #expect(Spaces.deleting(first, from: left) == nil)
        #expect(Spaces.deleting(UUID(), from: d) == nil)
    }

    @Test func favoritesSharedWithAnotherSpaceStay() throws {
        var (document, first, second) = twoSpaces()
        let shared = try #require(document.spaces.first).favoritesContainerID
        let i = try #require(document.spaces.firstIndex { $0.id == second })
        document.spaces[i].favoritesContainerID = shared
        #expect(!Spaces.containedItems(of: second, in: document).contains { $0.id == shared })
        let left = try #require(Spaces.deleting(second, from: document))
        #expect(left.items.contains { $0.id == shared })
        #expect(left.spaces.map(\.id) == [first])
    }

    @Test func theEditorGivesAnEmojiAndAColour() throws {
        var d = Spaces.adding(to: SidebarDocument.fresh()).document
        let id = try #require(Spaces.ordered(d).last?.id)
        d = Spaces.styling(id, emoji: " 🍋 and more", swatch: 6, in: d)
        let space = try #require(d.spaces.first { $0.id == id })
        #expect(space.emoji == "🍋")
        #expect(Spaces.swatch(of: space.theme) == 6)
        #expect(space.theme == SpaceColorPresets.newSpaceTheme(index: 6))
        // The same swatch again keeps the theme as it is; a number off the list keeps it too.
        var edited = d
        if let i = edited.spaces.firstIndex(where: { $0.id == id }) { edited.spaces[i].theme.intensity = 0.3 }
        #expect(Spaces.styling(id, emoji: "🍋", swatch: 6, in: edited) == edited)
        #expect(Spaces.styling(id, emoji: "🍋", swatch: -1, in: edited) == edited)
        // An empty field takes the emoji away, but not a symbol the window can't show.
        #expect(Spaces.styling(id, emoji: "", swatch: -1, in: d).spaces.first { $0.id == id }?.icon == SpaceIcon.none)
        var symbol = d
        if let i = symbol.spaces.firstIndex(where: { $0.id == id }) { symbol.spaces[i].icon = .symbol("leaf") }
        #expect(Spaces.styling(id, emoji: "", swatch: -1, in: symbol) == symbol)
        // An emoji takes a symbol's place.
        #expect(Spaces.styling(id, emoji: "🌊", swatch: -1, in: symbol).spaces.first { $0.id == id }?.icon == .emoji("🌊"))
    }

    @Test func eachSpaceListsItsLook() throws {
        let fresh = SidebarDocument.fresh()
        let d = Spaces.styling(try #require(fresh.spaces.first?.id), emoji: "🌱", swatch: 7, in: fresh)
        let parts = Spaces.lines(d).split(separator: "\t", omittingEmptySubsequences: false).map(String.init)
        #expect(parts.count == 11)
        #expect(parts[2] == "🌱")
        #expect(parts[5] == "7")
        let look = Spaces.style(SpaceColorPresets.newSpaceTheme(index: 7))
        #expect(parts[3] == look.sidebar && parts[4] == look.shown)
        // A light tint: each of the sidebar's channels is well above the middle, and the shown row lighter still.
        let channels = { (hex: String) in stride(from: 1, to: 7, by: 2).map { Int(hex.dropFirst($0).prefix(2), radix: 16) ?? 0 } }
        #expect(channels(look.sidebar).allSatisfy { $0 > 150 })
        #expect(zip(channels(look.shown), channels(look.sidebar)).allSatisfy { $0 >= $1 })
        // A theme made elsewhere has no swatch.
        #expect(Spaces.swatch(of: SpaceTheme.presets[1]) == nil)
    }

    @Test func aSpaceSearchesWithItsOwnEngine() throws {
        var d = Spaces.adding(to: SidebarDocument.fresh()).document
        let id = try #require(Spaces.ordered(d).last?.id)
        d = Spaces.settingEngine(id, to: .duckduckgo, in: d)
        let space = try #require(d.spaces.first { $0.id == id })
        #expect(space.searchEngine == "duckduckgo.com")  // the keyword, as the Mac writes it
        #expect(Spaces.engine(of: space) == .duckduckgo)
        #expect(Spaces.lines(d).split(separator: "\n").last?.contains("\tduckduckgo\t") == true)
        // The default again, and a keyword Windows doesn't know, search with the default.
        #expect(Spaces.settingEngine(id, to: nil, in: d).spaces.first { $0.id == id }?.searchEngine == nil)
        var other = space
        other.searchEngine = "wikipedia.org"
        #expect(Spaces.engine(of: other) == nil)
        other.searchEngine = "Bing.com"
        #expect(Spaces.engine(of: other) == .bing)
        let json = take(argo_core_sidebar_add_space(nil))
        let second = String(take(argo_core_sidebar_spaces(json)).split(separator: "\n")[1].prefix(36))
        let set = take(argo_core_sidebar_space_engine(json, second, "kagi"))
        #expect(take(argo_core_sidebar_spaces(set)).split(separator: "\n")[1].contains("\tkagi\t"))
        let rows = CommandBar.rows(for: "search engine", tabs: [], shown: nil, history: [], engine: .google)
        #expect(rows.rows.contains { $0.kind == .command && $0.url == "spaceEngine:kagi" })
    }

    @Test func theEditorAndDeleteThroughTheCFunctions() {
        let json = take(argo_core_sidebar_add_space(nil))
        let second = String(take(argo_core_sidebar_spaces(json)).split(separator: "\n")[1].split(separator: "\t")[0])
        let named = take(argo_core_sidebar_rename_space(json, second, "Work"))
        #expect(take(argo_core_sidebar_spaces(named)).split(separator: "\n")[1].split(separator: "\t", omittingEmptySubsequences: false)[1] == "Work")
        let moved = take(argo_core_sidebar_add_today_tab(named, second, "https://m.example/", "M"))
        #expect(take(argo_core_sidebar_space_tabs(moved, second)).hasSuffix("\thttps://m.example/\tM"))
        let styled = take(argo_core_sidebar_style_space(moved, second, "🍋", 2))
        #expect(take(argo_core_sidebar_spaces(styled)).split(separator: "\n")[1].split(separator: "\t", omittingEmptySubsequences: false)[2] == "🍋")
        let left = take(argo_core_sidebar_delete_space(moved, second))
        #expect(take(argo_core_sidebar_spaces(left)).split(separator: "\n").count == 1)
        #expect(take(argo_core_sidebar_delete_space(left, String(take(argo_core_sidebar_spaces(left)).prefix(36)))) == "")
    }

    @Test func throughTheCFunctions() {
        let json = take(argo_core_sidebar_add_space(nil))
        let spaces = take(argo_core_sidebar_spaces(json)).split(separator: "\n").map { $0.split(separator: "\t") }
        #expect(spaces.map { String($0[1]) } == ["Personal", "Space 2"])
        let second = String(spaces[1][0])
        let moved = take(argo_core_sidebar_add_today_tab(json, second, "https://m.example/", "M"))
        #expect(take(argo_core_sidebar_today_tabs(moved, second)).hasSuffix("\thttps://m.example/\tM"))
        #expect(take(argo_core_sidebar_today_tabs(moved, nil)) == "")
    }

    let spaces = [CommandBar.SpaceEntry(id: "P", title: "Personal"), CommandBar.SpaceEntry(id: "W", title: "Work")]

    @Test func aCommandTheTextNamesComesFirst() {
        let r = CommandBar.rows(for: "dupl", tabs: [], shown: nil, history: [], engine: .google)
        #expect(r.rows.first?.kind == .command)
        #expect(r.rows.first?.url == "duplicateTab")
        #expect(r.rows.first?.title == "Duplicate Tab")
        #expect(r.rows[1].kind == .search)
        #expect(r.completion == nil)
    }

    @Test func findInPageIsACommand() {
        // The Mac's Edit ▸ Find…, with its triggers: "search page" finds it as well as "find".
        for typed in ["find", "search pa"] {
            let r = CommandBar.rows(for: typed, tabs: [], shown: nil, history: [], engine: .google)
            #expect(r.rows.contains { $0.kind == .command && $0.url == "find" && $0.title == "Find…" })
        }
    }

    @Test func triggersNameCommandsToo() {
        let r = CommandBar.rows(for: "devt", tabs: [], shown: nil, history: [], engine: .google)
        #expect(r.rows.contains { $0.kind == .command && $0.url == "devTools" })
        let one = CommandBar.rows(for: "d", tabs: [], shown: nil, history: [], engine: .google)
        #expect(!one.rows.contains { $0.kind == .command })  // two letters at least
    }

    @Test func theOtherSpacesCanBeSwitchedToAndMovedTo() {
        let tab = [CommandBar.Tab(title: "Page", url: "https://p.example/", age: 0)]
        let r = CommandBar.rows(for: "work", tabs: tab, shown: 0, history: [], engine: .google, spaces: spaces, shownSpace: "P")
        #expect(r.rows.first?.kind == .search)  // a space isn't a command: what was typed stays first
        let switchRow = r.rows.first { $0.kind == .space }
        #expect(switchRow?.title == "Switch to Work")
        #expect(switchRow?.url == "W")
        #expect(!r.rows.contains { $0.kind == .space && $0.url == "P" })
        let move = CommandBar.rows(for: "move", tabs: tab, shown: 0, history: [], engine: .google, spaces: spaces, shownSpace: "P")
        #expect(move.rows.contains { $0.kind == .move && $0.title == "Move Tab to Work" && $0.url == "W" })
        let noTab = CommandBar.rows(for: "move", tabs: [], shown: nil, history: [], engine: .google, spaces: spaces, shownSpace: "P")
        #expect(!noTab.rows.contains { $0.kind == .move })
    }

    @Test func aTabMovesIntoAFolderButNothingSwitchesToOne() {
        let tab = [CommandBar.Tab(title: "Page", url: "https://p.example/", age: 0)]
        let withFolder = spaces + [CommandBar.SpaceEntry(id: "folder:F", title: "Recipes")]
        let r = CommandBar.rows(for: "recip", tabs: tab, shown: 0, history: [], engine: .google, spaces: withFolder, shownSpace: "P")
        let move = r.rows.first { $0.kind == .move }
        #expect(move?.title == "Move Tab to Recipes")
        #expect(move?.subtitle == "Folder")
        #expect(move?.url == "folder:F")
        #expect(!r.rows.contains { $0.kind == .space })
        let noTab = CommandBar.rows(for: "recip", tabs: [], shown: nil, history: [], engine: .google, spaces: withFolder, shownSpace: "P")
        #expect(!noTab.rows.contains { $0.kind == .move })
        let made = CommandBar.rows(for: "folder", tabs: [], shown: nil, history: [], engine: .google)
        #expect(made.rows.contains { $0.kind == .command && $0.url == "newFolder" })
        let moving = CommandBar.rows(for: "move tab to recipes", tabs: tab, shown: 0, history: [], engine: .google, spaces: withFolder, shownSpace: "P")
        #expect(moving.rows.count > 1 && moving.rows[1].kind == .move && moving.rows[1].url == "folder:F")
    }

    @Test func pinTabNamesTheCommandNotASite() {
        let r = CommandBar.rows(for: "pin tab", tabs: [], shown: nil, history: [], engine: .google)
        #expect(r.rows.first?.kind == .command)
        #expect(r.rows.first?.url == "pinTab")
    }

    @Test func theCFunctionTakesTheSpaces() {
        let p = argo_core_command_bar("work", "0\thttps://p.example/\tPage", 0, "google", "P\tPersonal\nW\tWork", "P", 0, nil)
        let text = take(p)
        #expect(text.contains("\nspace\t-1\tW\tSwitch to Work\tSpace"))
        #expect(!text.contains("\tP\tSwitch to"))
    }
}
