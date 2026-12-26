import ArgoCore
import Foundation
import Testing

@testable import ArgoCoreC

/// Check for Updates: which feeds Argo trusts, which versions are newer, and what the window says.
struct UpdatesTests {
    let feed = "https://github.com/Mega1X/argo-windows/releases/latest/download/argo-update.json"
    let sha = String(repeating: "ab", count: 32)

    func json(_ version: String, _ setup: String, _ sha: String) -> String {
        #"{"version": "\#(version)", "setup": "\#(setup)", "sha256": "\#(sha)"}"#
    }

    func take(_ p: UnsafeMutablePointer<CChar>) -> [String] {
        defer { argo_core_free(p) }
        return String(cString: p).components(separatedBy: "\t")
    }

    @Test func aNewerReleaseDownloadsFromTheFeedsHost() {
        let setup = "https://github.com/Mega1X/argo-windows/releases/download/v0.2.0/ArgoSetup.exe"
        #expect(take(argo_core_update_check(json("v0.2.0", setup, sha.uppercased()), feed, "0.1.9")) ==
            ["newer", "0.2.0", setup, sha, "Downloading Argo 0.2.0"])
        #expect(take(argo_core_update_check(json("0.1.10", setup, sha), feed, "0.1.9"))[0] == "newer")
    }

    @Test func theSameOrAnOlderReleaseIsCurrent() {
        let setup = "https://github.com/a/ArgoSetup.exe"
        #expect(take(argo_core_update_check(json("0.1.9", setup, sha), feed, "0.1.9")) ==
            ["current", "0.1.9", setup, sha, "Argo is up to date"])
        #expect(take(argo_core_update_check(json("0.1", setup, sha), feed, "0.1.0"))[0] == "current")
        #expect(take(argo_core_update_check(json("0.0.99", setup, sha), feed, "0.1.0"))[0] == "current")
    }

    @Test func aBuildFromSourceDoesntUpdate() {
        #expect(take(argo_core_update_check(json("9.0.0", "https://github.com/a/s.exe", sha), feed, "dev")) ==
            ["source", "9.0.0", "https://github.com/a/s.exe", sha, "This copy of Argo was built from source and doesn\u{2019}t update"])
    }

    @Test func anInstallerFromAnotherHostOrOverHTTPIsRefused() {
        for setup in ["https://evil.example/ArgoSetup.exe", "http://github.com/ArgoSetup.exe",
                      "https://user:pw@github.com/ArgoSetup.exe", "file:///C:/ArgoSetup.exe", "ArgoSetup.exe"] {
            #expect(take(argo_core_update_check(json("9.0.0", setup, sha), feed, "0.1.0")) ==
                ["unreadable", "", "", "", "Couldn\u{2019}t check for updates"], "\(setup)")
        }
    }

    @Test func aFeedOverPlainHTTPIsOnlyTrustedOnThisPC() {
        let local = "http://127.0.0.1:8123/update.json"
        #expect(take(argo_core_update_check(json("9.0.0", "http://127.0.0.1:8123/ArgoSetup.exe", sha), local, "0.1.0"))[0] == "newer")
        #expect(take(argo_core_update_check(json("9.0.0", "http://example.com/ArgoSetup.exe", sha), "http://example.com/u.json", "0.1.0"))[0] == "unreadable")
    }

    @Test func aBrokenFeedIsUnreadable() {
        for text in ["", "not json", json("dev", "https://github.com/s.exe", sha), json("1.0.0", "https://github.com/s.exe", "abc"),
                     json("1.0.0", "https://github.com/s.exe", String(repeating: "g", count: 64)), #"{"version": "1.0.0"}"#] {
            #expect(take(argo_core_update_check(text, feed, "0.1.0"))[0] == "unreadable", "\(text)")
        }
    }

    @Test func theDownloadIsKeptOnlyWhenItsHashMatches() {
        #expect(take(argo_core_update_downloaded("0.2.0", sha, sha.uppercased())) ==
            ["ready", "Argo 0.2.0 is ready. It installs when you quit, or use Restart to Update"])
        #expect(take(argo_core_update_downloaded("0.2.0", sha, String(repeating: "cd", count: 32)))[0] == "mismatch")
        #expect(take(argo_core_update_downloaded("0.2.0", sha, "")) ==
            ["failed", "The update didn\u{2019}t download. Try again later"])
    }

    @Test func argoChecksOnItsOwnOnceADay() {
        let day: Int64 = 24 * 3600 * 1000
        #expect(argo_core_update_due(0, 5) == 1)
        #expect(argo_core_update_due(1_000, 1_000 + day - 1) == 0)
        #expect(argo_core_update_due(1_000, 1_000 + day) == 1)
        #expect(argo_core_update_due(10 * day, day) == 1)  // the clock went back
    }

    @Test func theBarOffersBoth() {
        #expect(CommandBar.rows(for: "check for updates", tabs: [], shown: nil, history: [], engine: .google).rows.first?.url == "checkForUpdates")
        #expect(CommandBar.rows(for: "restart to update", tabs: [], shown: nil, history: [], engine: .google).rows.first?.url == "restartToUpdate")
    }

    /// Typing "check for updates" after it was once searched by mistake still runs the command: the past search, in
    /// history or open in a tab, used to sit above it, so Enter searched again.
    @Test func theCommandStaysAboveAPastSearchForIt() {
        let now = Date()
        let search = SearchEngine.google.searchURL("check for updates")
        var visited = HistoryEntry(url: search, title: "check for updates - Google Search", lastVisit: now.addingTimeInterval(-60), visitCount: 3)
        visited.typedCount = 3
        let fromHistory = CommandBar.rows(for: "check for updates", tabs: [], shown: nil, history: [visited], engine: .google, now: now)
        #expect(fromHistory.rows.first?.url == "checkForUpdates")
        #expect(fromHistory.rows.dropFirst().first?.kind == .search)
        #expect(fromHistory.completion == nil)
        let open = CommandBar.Tab(title: "check for updates - Google Search", url: search, age: 30)
        let fromTab = CommandBar.rows(for: "Check for Updates ", tabs: [open], shown: nil, history: [], engine: .google, now: now)
        #expect(fromTab.rows.first?.url == "checkForUpdates")
        // One word may be a site: "google" still opens Google rather than changing the search engine.
        let word = CommandBar.rows(for: "google", tabs: [], shown: nil, history: [], engine: .google, now: now)
        #expect(word.rows.first?.kind != .command)
    }
}
