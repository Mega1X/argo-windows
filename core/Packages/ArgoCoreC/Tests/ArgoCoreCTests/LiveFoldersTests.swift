import ArgoCore
import Foundation
import Testing
@testable import ArgoCoreC

/// Live folders on Windows: the Mac's plugins and its rules for what a refresh does.
@Suite struct LiveFoldersTests {
    static let plugins = URL(fileURLWithPath: #filePath).deletingLastPathComponent().deletingLastPathComponent()
        .deletingLastPathComponent().deletingLastPathComponent().deletingLastPathComponent().deletingLastPathComponent()
        .appendingPathComponent("resources/live-folder-plugins").path
    static let gitlab = """
    {"describe": {"folderTitle": "Merge Requests", "menuTitle": "Merge Requests", "icon": "icon.svg",
      "filters": [{"id": "authored", "title": "My Merge Requests", "enabledByDefault": true}, {"id": "review", "title": "Review Requests", "enabledByDefault": true}],
      "groups": {"title": "Projects", "description": "Projects with active merge requests."},
      "setup": {"key": "server", "title": "t", "message": "m", "placeholder": "p", "defaultValue": "https://gitlab.com", "invalidTitle": "i", "invalidMessage": "Use the address you open GitLab at."},
      "statusMessages": {"notSignedIn": "Not signed in to GitLab"}},
     "address": "https://git.example.com", "signIn": {"title": "Sign In to GitLab…", "url": "https://git.example.com/users/sign_in",
      "warning": "Sign back in to GitLab.", "emptyText": "Nothing yet", "detailLabel": "git.example.com"}}
    """
    let start = Date(timeIntervalSince1970: 1_800_000_000)

    func made() throws -> (SidebarDocument, UUID) {
        let added = LiveFolders.added("argo.gitlab", answer: Self.gitlab, to: nil, in: SidebarDocument.fresh(), plugins: Self.plugins)
        return (added.document, try #require(added.folder))
    }

    func answer(_ numbers: [Int], group: String = "team/app") -> String {
        let items = numbers.map { #"{"id": "\#($0)", "url": "https://git.example.com/\#(group)/-/merge_requests/\#($0)", "title": "Change \#($0)", "subtitle": "ana", "group": "\#(group)", "createdAt": 1700000000}"# }
        return "{\"snapshot\": {\"items\": [\(items.joined(separator: ","))], \"actions\": [], \"preservedGroups\": []}}"
    }

    func applied(_ text: String, _ document: SidebarDocument, _ id: UUID, after seconds: TimeInterval = 0) throws -> SidebarDocument {
        let live = try #require(document.items.first { $0.id == id }?.liveFolder)
        return try #require(LiveFolders.applying(text, to: id, context: LiveFolders.context(live), in: document, now: start + seconds))
    }

    func titles(_ document: SidebarDocument) -> [String] { SidebarTabs.read(document).filter { $0.section == .pinned }.map(\.title) }

    @Test func theMacsFourServicesAreBundled() throws {
        let services = try #require(try JSONSerialization.jsonObject(with: Data(LiveFolders.services(Self.plugins).utf8)) as? [[String: Any]])
        #expect(services.map { $0["name"] as? String } == ["Azure DevOps", "GitHub", "GitLab", "Jira"])
        #expect(services.map { $0["address"] as? Bool } == [true, false, true, true])
        #expect(LiveFolders.services("/nowhere") == "[]")
    }

    @Test func aFolderIsAddedOnceAndFills() throws {
        var (document, id) = try made()
        #expect(LiveFolders.added("argo.gitlab", answer: Self.gitlab, to: nil, in: document, plugins: Self.plugins).folder == id)
        #expect(LiveFolders.lines(document, space: nil, now: start).hasPrefix("\(id.uuidString)\t1\t"))
        let run = try #require(LiveFolders.refreshing(document, id, plugins: Self.plugins, mark: "m:"))
        #expect(run.script.contains("api/v4/merge_requests") && !run.context.contains("\n"))
        document = try applied(answer([2, 1]), document, id)
        #expect(titles(document) == ["Merge Requests", "Change 2", "Change 1"])
        #expect(LiveFolders.lines(document, space: nil, now: start + 60) == "\(id.uuidString)\t\t")
        #expect(LiveFolders.lines(document, space: nil, now: start + 121).hasPrefix("\(id.uuidString)\t1"))
        // The Mac reads it back as its own GitLab folder.
        let saved = try #require(document.items.first { $0.id == id }?.liveFolder)
        #expect(saved.source == .gitlab && saved.serverURL == "https://git.example.com" && saved.plugin?.filters == ["authored", "review"])
    }

    @Test func anItemThatLeftStaysTwoMinutesUnlessShown() throws {
        var (document, id) = try made()
        document = try applied(answer([2, 1]), document, id)
        document = try applied(answer([2]), document, id, after: 120)
        #expect(titles(document).count == 3 && LiveFolders.expiring(document, open: [], now: start + 200) == nil)
        let one = try #require(SidebarTabs.read(document).first { $0.title == "Change 1" }?.id)
        #expect(LiveFolders.expiring(document, open: [one], now: start + 300) == nil)
        #expect(titles(try #require(LiveFolders.expiring(document, open: [], now: start + 300))) == ["Merge Requests", "Change 2"])
    }

    @Test func aTabClosedOrMovedOutDoesntComeBack() throws {
        var (document, id) = try made()
        document = try applied(answer([3, 2, 1]), document, id)
        var tabs = SidebarTabs.read(document)
        tabs.removeAll { $0.title == "Change 3" }
        let two = try #require(tabs.firstIndex { $0.title == "Change 2" })
        tabs[two].folder = nil
        tabs[two].section = .today
        // A tab from elsewhere doesn't go in.
        tabs.append(.init(section: .pinned, id: nil, url: "https://example.com/", title: "Other", folder: id))
        document = SidebarTabs.write(tabs, into: document)
        let live = try #require(document.items.first { $0.id == id })
        #expect(live.children.count == 1 && live.liveFolder?.hiddenItems.count == 2)
        document = try applied(answer([3, 2, 1]), document, id, after: 120)
        #expect(document.items.first { $0.id == id }?.children.count == 1)
        #expect(document.items.first { $0.tab?.savedTitle == "Change 2" }?.tab?.liveItemURL == nil)
    }

    @Test func filtersAndProjectsHide() throws {
        var (document, id) = try made()
        document = try applied(answer([1]), document, id)
        let before = LiveFolders.context(try #require(document.items.first { $0.id == id }?.liveFolder))
        document = try #require(LiveFolders.changing(id, "filter", "review", in: document))
        // The answer to the old filters is dropped.
        #expect(LiveFolders.applying(answer([1]), to: id, context: before, in: document, now: start) == nil)
        #expect(titles(try applied(answer([]), document, id)) == ["Merge Requests"])
        document = try #require(LiveFolders.changing(id, "group", "team/app", in: document))
        #expect(titles(try applied(answer([1]), document, id)) == ["Merge Requests"])
        #expect(LiveFolders.changing(id, "filter", "moon", in: document) == nil && LiveFolders.changing(id, "group", "x/y", in: document) == nil)
        #expect(titles(try #require(LiveFolders.changing(id, "delete", "", in: document))).isEmpty)
    }

    @Test func aFailureLeavesTheTabs() throws {
        var (document, id) = try made()
        document = try applied(answer([1]), document, id)
        document = try applied(#"{"error": "notSignedIn"}"#, document, id, after: 120)
        #expect(titles(document).count == 2)
        let live = try #require(document.items.first { $0.id == id }?.liveFolder)
        #expect(LiveFolders.warning(live, now: start) == "Sign back in to GitLab." && LiveFolders.due(live, now: start + 151))
        let state = LiveFolders.state(document, id, now: start)
        #expect(state.contains("users\\/sign_in") && state.contains("My Merge Requests") && state.contains("Not signed in to GitLab"))
        #expect(try applied("", document, id).items.first { $0.id == id }?.liveFolder?.lastError == .network)
        #expect(try applied("{}", document, id).items.first { $0.id == id }?.liveFolder?.lastError == .unexpectedPage)
    }

    @Test func onlyTheFoldersOwnSiteIsFetched() {
        let own = ["https://git.example.com"]
        #expect(LiveFolders.permitted("https://git.example.com/api", headers: ["Accept": "application/json"], origins: own) == "ok\nhttps://git.example.com/api\nAccept: application/json")
        for other in ["https://example.com/", "http://git.example.com/", "https://git.example.com:8443/", "file:///c:/", ""] {
            #expect(LiveFolders.permitted(other, headers: [:], origins: own) == "")
        }
        for header in [["Cookie": "a"], ["authorization": "a"], ["X": "a\r\nCookie: b"]] {
            #expect(LiveFolders.permitted("https://git.example.com/", headers: header, origins: own) == "")
        }
    }

    @Test func aBadAddressSaysSo() throws {
        let bad = Self.gitlab.replacingOccurrences(of: "\"address\": \"https://git.example.com\"", with: "\"address\": \"\"")
        let added = LiveFolders.added("argo.gitlab", answer: bad, to: nil, in: SidebarDocument.fresh(), plugins: Self.plugins)
        #expect(added.folder == nil && added.error == "Use the address you open GitLab at.")
        #expect(LiveFolders.added("argo.gitlab", answer: "", to: nil, in: SidebarDocument.fresh(), plugins: Self.plugins).error == "The folder couldn’t be added.")
        #expect(LiveFolders.adding("nope", address: "", plugins: Self.plugins, mark: "m") == nil)
        #expect(CommandBar.rows(for: "new live folder", tabs: [], shown: nil, history: [], engine: .google).rows.first?.url == "newLiveFolder")
    }
}
