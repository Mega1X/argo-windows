import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// The C functions answer what ArgoCore answers, and hand strings over and back without loss.
struct ArgoCoreCTests {
    /// Calls a returning function the way a C caller does: copy the text out, then free it.
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    @Test(arguments: [
        ("example.com", "google", "https://example.com"),
        ("  example.com/path?q=1  ", "google", "https://example.com/path?q=1"),
        ("localhost:3000", "google", "http://localhost:3000"),
        ("192.168.1.1:8080/admin", "google", "http://192.168.1.1:8080/admin"),
        ("about:blank", "google", "about:blank"),
        ("3.14", "google", "https://www.google.com/search?q=3.14"),
        ("how tall is everest", "duckduckgo", "https://duckduckgo.com/?q=how%20tall%20is%20everest"),
        ("c++ & rust", "bing", "https://www.bing.com/search?q=c%2B%2B%20%26%20rust"),
        ("hello", "kagi", "https://kagi.com/search?q=hello"),
        ("hello", "nonsense", "https://www.google.com/search?q=hello"),
        ("   ", "google", ""),
        ("café.example", "google", "https://café.example"),
    ])
    func enterOpensWhatArgoOpens(typed: String, engine: String, opens: String) {
        #expect(take(argo_core_navigation_for(typed, engine)) == opens)
    }

    @Test func aNullStringIsEmpty() {
        #expect(take(argo_core_navigation_for(nil, nil)) == "")
        #expect(argo_core_looks_like_url(nil) == 0)
    }

    @Test func closingATabShowsWhatTheMacShows() {
        // The tab shown before, if still open.
        #expect(argo_core_close_successor(2, 0, 4) == 0)
        // Otherwise the one above, then the one below.
        #expect(argo_core_close_successor(2, -1, 4) == 1)
        #expect(argo_core_close_successor(0, -1, 4) == 1)
        // The closing tab itself or a tab past the list doesn't count as shown before.
        #expect(argo_core_close_successor(2, 2, 4) == 1)
        #expect(argo_core_close_successor(2, 9, 4) == 1)
        // The last tab hands over to nothing.
        #expect(argo_core_close_successor(0, -1, 1) == -1)
        #expect(argo_core_close_successor(0, -1, 0) == -1)
    }

    @Test func copiedLinksLeaveTrackersBehind() {
        #expect(take(argo_core_clean_url("https://example.com/a?utm_source=x&id=4#top")) == "https://example.com/a?id=4#top")
        #expect(take(argo_core_clean_url("not a url?utm_source=x")) == "not a url?utm_source=x")
    }

    @Test func lookoutLeavesStateChangingAddressesAlone() {
        #expect(argo_core_lookout_is_safe("https://example.com/news") == 1)
        #expect(argo_core_lookout_is_safe("https://example.com/logout") == 0)
        #expect(argo_core_lookout_is_safe("ftp://example.com/") == 0)
    }

    @Test func aMissingOrBrokenSidebarStartsFresh() throws {
        for input in [nil, "", "not json", "{\"version\": 1}"] as [String?] {
            var ok: Int32 = 7
            let text = take(argo_core_sidebar_normalized(input, &ok))
            #expect(ok == 0)
            let document = try Store.decoder.decode(SidebarDocument.self, from: Data(text.utf8))
            #expect(document.spaces.count == 1 && document.spaces[0].title == "Personal")
            #expect(document.items.count == 3)
        }
    }

    @Test func aSidebarSavesAsTheMacSavesIt() throws {
        var document = SidebarDocument.fresh()
        let today = document.spaces[0].todayContainerID
        let tab = SidebarItem.tab("https://example.com", title: "Example", parent: today)
        document.items.append(tab)
        if let i = document.items.firstIndex(where: { $0.id == today }) { document.items[i].children = [tab.id] }
        let saved = String(decoding: try Store.encoder.encode(document), as: UTF8.self)
        var ok: Int32 = 0
        let normalized = take(argo_core_sidebar_normalized(saved, &ok))
        #expect(ok == 1)
        #expect(normalized == saved)
        // Dates keep whole seconds in the file, as on the Mac, so compare with what the file holds.
        let held = try Store.decoder.decode(SidebarDocument.self, from: Data(saved.utf8))
        #expect(try Store.decoder.decode(SidebarDocument.self, from: Data(normalized.utf8)) == held)
        #expect(held.items.contains { $0.tab?.url == "https://example.com" })
    }

    @Test func settingsKeepTheirSearchEngine() {
        var settings = AppSettings()
        settings.searchEngine = .kagi
        let json = String(decoding: try! Store.encoder.encode(settings), as: UTF8.self)
        #expect(take(argo_core_settings_search_engine(json)) == "kagi")
        #expect(take(argo_core_settings_search_engine(nil)) == "google")
        var ok: Int32 = 1
        _ = take(argo_core_settings_normalized("[]", &ok))
        #expect(ok == 0)
    }

    @Test func theLibrarySaysWhatItIs() {
        #expect(argo_core_abi() == 20)
        #expect(take(argo_core_upstream()) == "7780b48")
    }

    /// The shell reads sidebar.json from more than one thread: every read at once still reads the file, never a fresh
    /// sidebar in its place (ProfilesTests crashed on Windows when one did).
    @Test(.bug(id: "crash-profiles-c-functions")) func readsAtOnceAllReadTheFile() async {
        let json = String(cString: argo_core_sidebar_add_space(nil))
        let counts = await withTaskGroup(of: Int.self) { group in
            for _ in 0..<64 {
                group.addTask {
                    let p = argo_core_sidebar_spaces(json)
                    defer { free(p) }
                    return String(cString: p).split(separator: "\n").count
                }
            }
            return await group.reduce(into: [Int]()) { $0.append($1) }
        }
        #expect(counts.allSatisfy { $0 == 2 })
    }
}
