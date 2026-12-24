import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// archive.json, kept as the Mac keeps it: closed tabs go in newest first, Restore Last Closed Tab takes the newest
/// back, and the command bar offers them.
@Suite(.serialized) struct ArchiveTests {
    static let fixture: String = {
        let here = URL(fileURLWithPath: #filePath)
        let file = here.deletingLastPathComponent()
            .appendingPathComponent("../../../ArgoCore/Tests/ArgoCoreTests/Fixtures/Model/input/archive.json").standardized
        return (try? String(contentsOf: file, encoding: .utf8)) ?? ""
    }()

    @Test func theMacsArchiveLoadsAndSavesAsItWas() throws {
        #expect(!Self.fixture.isEmpty)
        Archive.load(Self.fixture)
        let mac = try Store.decoder.decode([ArchivedItem].self, from: Data(Self.fixture.utf8))
        #expect(Archive.entries == mac)
        let again = try Store.decoder.decode([ArchivedItem].self, from: Data(Archive.json().utf8))
        #expect(again == mac)
        Archive.load(nil)
        #expect(Archive.entries.isEmpty)
        Archive.load("not json")
        #expect(Archive.entries.isEmpty)
    }

    @Test func aClosedTabGoesInAndComesBackNewestFirst() {
        Archive.load(nil)
        let space = "A0000000-0000-0000-0000-000000000001"
        let item = "D0000000-0000-0000-0000-0000000000B1"
        Archive.add(url: "https://zephyr.test/one", title: "Zephyr one", id: item, space: space, reason: .manual)
        Archive.add(url: "https://zephyr.test/two", title: "Zephyr two", id: nil, space: nil, reason: .clear)
        Archive.add(url: "argo://start", title: "New Tab", id: nil, space: nil, reason: .manual)
        #expect(Archive.entries.count == 2)
        #expect(Archive.entries.first?.reason == .clear)
        #expect(Archive.entries.last?.item.id == UUID(uuidString: item))
        #expect(Archive.entries.last?.sourceSpaceID == UUID(uuidString: space))
        #expect(Archive.restoreLast()?.url == "https://zephyr.test/two")
        #expect(Archive.restoreLast()?.title == "Zephyr one")
        #expect(Archive.restoreLast() == nil)
    }

    @Test func theArchiveKeepsTenThousand() {
        Archive.load(nil)
        for n in 0..<(ArchiveLimit.kept + 3) {
            Archive.add(url: "https://zephyr.test/\(n)", title: "", id: nil, space: nil, reason: .clear)
        }
        #expect(Archive.entries.count == ArchiveLimit.kept)
        #expect(Archive.entries.first?.item.tab?.url == "https://zephyr.test/\(ArchiveLimit.kept + 2)")
        Archive.load(nil)
    }

    @Test func theBarOffersAClosedTabToRestore() {
        Archive.load(nil)
        Archive.add(url: "https://zephyr.test/weather", title: "Zephyr weather", id: nil, space: nil, reason: .manual)
        let result = CommandBar.rows(for: "zephyr", tabs: [], shown: nil, history: [], engine: .google)
        let row = result.rows.first { $0.kind == .archived }
        #expect(row?.url == "https://zephyr.test/weather")
        #expect(row?.subtitle == "Restore")
        // An open tab stands for its page instead.
        let open = CommandBar.rows(for: "zephyr", tabs: [CommandBar.Tab(title: "Zephyr weather", url: "https://zephyr.test/weather", age: 5)],
                                   shown: nil, history: [], engine: .google)
        #expect(!open.rows.contains { $0.kind == .archived })
        #expect(Archive.restore(url: "https://zephyr.test/weather"))
        #expect(!Archive.restore(url: "https://zephyr.test/weather"))
        let restore = CommandBar.rows(for: "restore last", tabs: [], shown: nil, history: [], engine: .google)
        #expect(restore.rows.contains { $0.kind == .command && $0.url == "reopenClosedTab" })
    }

    /// The command bar reading the archive while a tab closes on another thread doesn't crash (the Windows test
    /// run crashed in `Archive.rows` with an index out of range).
    @Test(.bug(id: "crash-archive-rows")) func readingWhileATabClosesDoesNotCrash() {
        Archive.load(nil)
        DispatchQueue.concurrentPerform(iterations: 4000) { n in
            if n % 2 == 0 {
                Archive.add(url: "https://zephyr.test/\(n)", title: "Zephyr \(n)", id: nil, space: nil, reason: .manual)
                _ = Archive.restoreLast()
            } else {
                _ = Archive.rows(CommandBarScore.Query("zephyr"), now: Date())
            }
        }
        Archive.load(nil)
    }

    /// What the website check's `reopened` run writes as archive.json.
    @Test func theWebsiteChecksArchiveLoads() {
        let check = #"[{"archivedAt":"2026-12-01T09:00:00Z","reason":"manual","wasPinned":false,"item":{"id":"D0000000-0000-0000-0000-0000000000C1","children":[],"isUnread":false,"createdAt":"2026-12-01T08:00:00Z","data":{"tab":{"_0":{"url":"https://example.com/","savedURL":"https://example.com/","savedTitle":"Example Domain"}}}}}]"#
        Archive.load(check)
        #expect(Archive.restoreLast()?.url == "https://example.com/")
    }

    @Test func viewArchiveListsNewestFirstAndClearArchiveEmptiesIt() {
        Archive.load(nil)
        let then = Date(timeIntervalSince1970: 1_796_000_000)
        Archive.add(url: "https://a.example/", title: "A\tone", id: nil, space: nil, reason: .manual, now: then)
        Archive.add(url: "https://b.example/", title: "B", id: nil, space: nil, reason: .manual, now: then.addingTimeInterval(60))
        #expect(Archive.list() == "https://b.example/\tB\t1796000060\nhttps://a.example/\tA one\t1796000000")
        #expect(Archive.list(limit: 1) == "https://b.example/\tB\t1796000060")
        // SidebarStore.clearArchive: all of it goes.
        #expect(Archive.clear() == 2)
        #expect(Archive.entries.isEmpty && Archive.list().isEmpty)
        Archive.add(url: "https://c.example/", title: "C", id: nil, space: nil, reason: .manual)
        #expect(argo_core_archive_clear() == 1)
        #expect(Archive.entries.isEmpty)
    }

    @Test func viewAndClearArchiveAreCommands() {
        let view = CommandBar.rows(for: "view archive", tabs: [], shown: nil, history: [], engine: .google)
        #expect(view.rows.first?.kind == .command && view.rows.first?.url == "showArchive")
        let clear = CommandBar.rows(for: "clear archive", tabs: [], shown: nil, history: [], engine: .google)
        #expect(clear.rows.first?.kind == .command && clear.rows.first?.url == "clearArchive")
    }

    /// Settings ▸ "Reopen tabs from this Space only".
    @Test func theLastTabClosedInThisSpace() throws {
        let here = "D0000000-0000-0000-0000-0000000000A1", there = "D0000000-0000-0000-0000-0000000000A2"
        func last(_ json: String?) -> String {
            let text = argo_core_archive_restore_last(json, here)
            defer { argo_core_free(text) }
            return String(cString: text)
        }
        Archive.load(nil)
        Archive.add(url: "https://here.example/", title: "H", id: nil, space: here, reason: .manual)
        Archive.add(url: "https://there.example/", title: "T", id: nil, space: there, reason: .manual)
        let only = try #require(SettingsPage.setting("reopenClosedTabCurrentSpaceOnly", to: "1", in: nil))
        #expect(last(only) == "https://here.example/\tH")
        #expect(last(only) == "")
        #expect(last(nil) == "https://there.example/\tT")
    }

    @Test func throughTheCFunctions() {
        argo_core_archive_load(nil)
        argo_core_archive_add("https://zephyr.test/c", "Zephyr C", "", "", "clear")
        let json = argo_core_archive_json()
        defer { argo_core_free(json) }
        #expect(String(cString: json).contains("\"reason\" : \"clear\""))
        let last = argo_core_archive_restore_last(nil, nil)
        defer { argo_core_free(last) }
        #expect(String(cString: last) == "https://zephyr.test/c\tZephyr C")
        let none = argo_core_archive_restore_last(nil, nil)
        defer { argo_core_free(none) }
        #expect(String(cString: none) == "")
    }
}
