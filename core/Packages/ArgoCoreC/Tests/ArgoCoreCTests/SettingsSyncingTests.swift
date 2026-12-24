import ArgoCore
import Foundation
import Testing
@testable import ArgoCoreC

/// Settings ▸ Sync: two computers and the folder between them, each with its own files, as the shell drives them.
@Suite struct SettingsSyncingTests {
    final class Folder { var files: [String: String] = [:] }

    final class Computer {
        let sync = SettingsSyncing()
        let folder: Folder
        var files: [String: String] = [:]
        var arriving: Set<String> = []
        var fails = false
        let name: String

        init(_ name: String, _ folder: Folder, document: SidebarDocument, settings: AppSettings = AppSettings()) {
            self.name = name
            self.folder = folder
            files["sidebar.json"] = String(decoding: try! Store.encoder.encode(document), as: UTF8.self)
            files["settings.json"] = String(decoding: try! Store.encoder.encode(settings), as: UTF8.self)
            sync.load(state: nil, history: nil, device: name, seed: name)
        }

        var document: SidebarDocument {
            get { try! Store.decoder.decode(SidebarDocument.self, from: Data(files["sidebar.json"]!.utf8)) }
            set { files["sidebar.json"] = String(decoding: try! Store.encoder.encode(newValue), as: UTF8.self) }
        }
        var settings: AppSettings {
            get { settingsLoaded(files["settings.json"]).settings }
            set { files["settings.json"] = String(decoding: try! Store.encoder.encode(newValue), as: UTF8.self) }
        }

        func take(_ place: String, into files: inout [String: String]) {
            for (name, text) in sync.out where name.hasPrefix(place) { files[String(name.dropFirst(place.count))] = text }
        }

        /// What the shell does with an action, and with the write or the apply it asks for; what it was.
        @discardableResult func act(_ action: SettingsSyncing.Action, _ argument: String = "", at now: Double) -> String {
            sync.local = files
            sync.found = folder.files.filter { !arriving.contains($0.key) }
            sync.arriving = arriving
            let answer = sync.act(action, argument, now: Date(timeIntervalSince1970: now))
            take("local/", into: &files)
            if answer == "write" {
                if !fails { take("folder/", into: &folder.files) }
                _ = sync.act(.written, fails ? "disk full" : "")
                take("local/", into: &files)
            } else if answer == "apply" {
                sync.local = files
                _ = sync.act(.applied)
                take("local/", into: &files)
                // The next look, at once: what a merge kept goes up.
                act(.poll, at: now)
            }
            return answer
        }

        func add(_ url: String, now: Date = Date(timeIntervalSince1970: 1_800_000_000)) {
            var d = document
            let today = Spaces.ordered(d)[0].todayContainerID
            var item = SidebarItem.tab(url, title: url, parent: today)
            if case .tab(var data) = item.data { data.timeLastActiveAt = now; item.data = .tab(data) }
            d.items.append(item)
            d.items[d.items.firstIndex { $0.id == today }!].children.append(item.id)
            document = d
        }
        func close(_ url: String) {
            let d = document
            document = d.removing(Set(d.items.filter { $0.tab?.url == url }.map(\.id)))
        }
        var urls: [String] { document.items.compactMap { $0.tab?.url }.filter { $0.hasPrefix("https://t") }.sorted() }
    }

    let start = 1_800_000_000.0

    func pair() -> (Computer, Computer, Folder) {
        let folder = Folder()
        let mac = Computer("Mac", folder, document: .fresh())
        mac.add("https://t1.example/")
        mac.act(.enable, "/sync/Argo", at: start)
        let pc = Computer("PC", folder, document: .fresh())
        pc.add("https://tpc.example/")
        pc.act(.enable, "C:\\sync\\Argo", at: start + 10)
        return (mac, pc, folder)
    }

    @Test func hashes() {
        #expect(SHA256Text.hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")
        #expect(SHA256Text.hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")
        #expect(SHA256Text.hex(String(repeating: "a", count: 1_000_000)) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0")
    }

    @Test func theFirstComputerWritesAWholeBundle() throws {
        let (mac, _, folder) = pair()
        #expect(Set(folder.files.keys) == ["sidebar.json", "settings.json", "keybindings.json", "manifest.json"])
        let manifest = try Store.decoder.decode(SyncManifest.self, from: Data(folder.files["manifest.json"]!.utf8))
        #expect(manifest.device == "Mac")
        #expect(manifest.files.allSatisfy { SHA256Text.hex(folder.files[$0.key]!) == $0.value })
        #expect(!folder.files["manifest.json"]!.contains("argo-sync"))
        // Nothing changed: nothing is written again.
        #expect(mac.act(.poll, at: start + 60) == "")
    }

    @Test func theSecondIsAskedAndNothingChangesUntilItAnswers() {
        let (_, pc, folder) = pair()
        let was = folder.files
        #expect(pc.sync.pendingChoice?.device == "Mac")
        #expect(pc.act(.poll, at: start + 60) == "")
        #expect(pc.urls == ["https://tpc.example/"] && folder.files == was)
        #expect(pc.sync.rows().map(\.key) == ["syncUseRemote", "syncUseLocal", "syncStop", "syncExport", "syncImport"])
        #expect(pc.act(.useRemote, at: start + 61) == "apply")
        #expect(pc.urls == ["https://t1.example/"])
        #expect(pc.sync.pendingChoice == nil)
        #expect(folder.files == was, "taking the bundle writes nothing back")
        #expect(pc.sync.rows().first?.key == "syncStop")
    }

    @Test func theQuestionSurvivesARestart() {
        let (_, pc, _) = pair()
        pc.sync.load(state: pc.files["sync.json"], history: pc.files["sync-history.json"], device: "PC", seed: "PC")
        #expect(pc.act(.poll, at: start + 60) == "")
        #expect(pc.sync.pendingChoice != nil)
        #expect(pc.act(.useLocal, at: start + 61) == "write")
    }

    @Test func thisPCsSidebarGoesToTheOther() {
        let (mac, pc, _) = pair()
        #expect(pc.act(.useLocal, at: start + 60) == "write")
        #expect(mac.act(.poll, at: start + 90) == "apply")
        #expect(mac.urls == ["https://tpc.example/"])
    }

    @Test func changesOnBothAreKept() {
        let (mac, pc, _) = pair()
        pc.act(.useRemote, at: start + 60)
        mac.add("https://t2.example/")
        mac.act(.poll, at: start + 90)
        pc.add("https://t3.example/")
        pc.close("https://t1.example/")
        #expect(pc.act(.poll, at: start + 95) == "apply")
        #expect(pc.urls == ["https://t2.example/", "https://t3.example/"])
        #expect(mac.act(.poll, at: start + 120) == "apply")
        #expect(mac.urls == ["https://t2.example/", "https://t3.example/"])
        #expect(mac.act(.poll, at: start + 150) == "" && pc.act(.poll, at: start + 151) == "")
    }

    @Test func settingsGoTooAndEachKeepsItsOwn() {
        let (mac, pc, _) = pair()
        pc.files["settings.json"] = "{\"argoProof\": false, \"crashReports\": \"always\"}"
        let mine = pc.settings.crashReports
        mac.settings.searchEngine = .duckduckgo
        mac.act(.poll, at: start + 30)
        pc.act(.useRemote, at: start + 60)
        #expect(pc.settings.searchEngine == .duckduckgo)
        #expect(pc.settings.crashReports == mine)
        #expect(pc.files["settings.json"]!.contains("argoProof"), "a key only Windows has stays")
        // Changed on each: both changes hold.
        mac.settings.httpsOnly = false
        mac.act(.poll, at: start + 90)
        pc.settings.newTabsAtTop = false
        pc.act(.poll, at: start + 95)
        mac.act(.poll, at: start + 120)
        for s in [mac.settings, pc.settings] { #expect(!s.httpsOnly && !s.newTabsAtTop && s.searchEngine == .duckduckgo) }
    }

    @Test func theMacsShortcutsAreNeverLost() {
        let (mac, pc, folder) = pair()
        mac.files["keybindings.json"] = "{\"newTab\": \"x\"}"
        mac.act(.poll, at: start + 30)
        // This PC has none of its own: replacing the bundle keeps the Mac's.
        pc.act(.poll, at: start + 35)
        pc.act(.useLocal, at: start + 60)
        #expect(folder.files["keybindings.json"] == "{\"newTab\": \"x\"}")
        #expect(pc.files["keybindings.json"] == "{\"newTab\": \"x\"}")
    }

    @Test func aBundleArrivingInPartsWaits() {
        let (mac, pc, folder) = pair()
        pc.act(.useRemote, at: start + 60)
        let old = folder.files["sidebar.json"]!
        mac.add("https://t2.example/")
        mac.act(.poll, at: start + 90)
        let new = folder.files["sidebar.json"]!
        folder.files["sidebar.json"] = old
        #expect(pc.act(.poll, at: start + 95) == "")
        #expect(pc.sync.status().contains("arrive"))
        #expect(pc.urls == ["https://t1.example/"])
        folder.files["sidebar.json"] = new
        pc.arriving = ["settings.json"]
        #expect(pc.act(.poll, at: start + 5000) == "", "a file on its way is waited for without end")
        pc.arriving = []
        #expect(pc.act(.poll, at: start + 5030) == "apply")
        #expect(pc.urls == ["https://t1.example/", "https://t2.example/"])
    }

    @Test func aMixThatStaysIsWrittenOver() {
        let (_, pc, folder) = pair()
        pc.act(.useRemote, at: start + 60)
        folder.files["sidebar.json"] = "{}"
        #expect(pc.act(.poll, at: start + 100) == "")
        #expect(pc.act(.poll, at: start + 130) == "")
        #expect(pc.act(.poll, at: start + 220) == "write")
        #expect(folder.files["sidebar.json"] != "{}")
    }

    @Test func aNewerArgosBundleIsLeftAlone() {
        let (_, pc, folder) = pair()
        pc.act(.useRemote, at: start + 60)
        folder.files["manifest.json"] = "{\"version\": 99}"
        let was = folder.files
        #expect(pc.act(.poll, at: start + 1000) == "")
        #expect(folder.files == was && pc.sync.status().contains("newer version"))
    }

    @Test func aFolderThatIsAwayWaits() {
        let (_, pc, folder) = pair()
        pc.act(.useRemote, at: start + 60)
        let was = folder.files
        #expect(pc.act(.missing, at: start + 90) == "" && folder.files == was)
        #expect(pc.sync.status().contains("isn’t there"))
        #expect(pc.act(.poll, at: start + 120) == "" && pc.sync.error == nil)
    }

    @Test func anEmptiedFolderIsFilledAgain() {
        let (_, pc, folder) = pair()
        pc.act(.useRemote, at: start + 60)
        folder.files = [:]
        #expect(pc.act(.poll, at: start + 90) == "write")
        #expect(folder.files.count == 4)
    }

    @Test func aFailedWriteIsTriedAgain() {
        let (_, pc, folder) = pair()
        pc.act(.useRemote, at: start + 60)
        pc.fails = true
        pc.add("https://t9.example/")
        #expect(pc.act(.poll, at: start + 90) == "write")
        #expect(pc.sync.status().contains("disk full"))
        #expect(!folder.files["sidebar.json"]!.contains("t9.example"))
        pc.fails = false
        #expect(pc.act(.poll, at: start + 120) == "write")
        #expect(folder.files["sidebar.json"]!.contains("t9.example") && pc.sync.error == nil)
    }

    @Test func aSidebarThatDoesNotReadIsNeverWritten() {
        let (_, pc, folder) = pair()
        pc.act(.useRemote, at: start + 60)
        let was = folder.files
        pc.files["sidebar.json"] = "{ half"
        #expect(pc.act(.poll, at: start + 90) == "" && folder.files == was)
        pc.files["sidebar.json"] = nil
        #expect(pc.act(.poll, at: start + 120) == "" && folder.files == was)
    }

    @Test func aTabArchivedHereAndSeenThereComesBack() throws {
        let (mac, pc, _) = pair()
        pc.act(.useRemote, at: start + 60)
        let id = try #require(pc.document.items.first { $0.tab?.url == "https://t1.example/" })
        pc.close("https://t1.example/")
        let archived = [ArchivedItem(archivedAt: Date(timeIntervalSince1970: start + 100), reason: .auto,
                                     sourceSpaceID: nil, wasPinned: false, item: id)]
        pc.files["archive.json"] = String(decoding: try Store.encoder.encode(archived), as: UTF8.self)
        // Looked at on the Mac a minute before the pass here.
        var d = mac.document
        let i = try #require(d.items.firstIndex { $0.id == id.id })
        if case .tab(var data) = d.items[i].data { data.timeLastActiveAt = Date(timeIntervalSince1970: start + 40); d.items[i].data = .tab(data) }
        mac.document = d
        mac.act(.poll, at: start + 110)
        pc.sync.local = pc.files
        pc.sync.found = pc.folder.files
        #expect(pc.sync.act(.poll, now: Date(timeIntervalSince1970: start + 120)) == "apply")
        #expect(pc.sync.out["forget"] == id.id.uuidString)
        #expect(pc.sync.out["local/sidebar.json"]!.contains("t1.example"))
    }

    @Test func exportAndImport() {
        let here = Computer("PC", Folder(), document: .fresh())
        here.add("https://t5.example/")
        #expect(here.act(.export, at: start) == "write")
        #expect(here.sync.folder == nil && here.files["sync.json"] == nil)
        let there = Computer("Other", here.folder, document: .fresh())
        #expect(there.act(.find, at: start + 1) == "found")
        #expect(there.sync.rows().map(\.key) == ["syncFolder", "syncImportUse", "syncImportCancel"])
        #expect(there.act(.importFound, at: start + 2) == "apply")
        #expect(there.urls == ["https://t5.example/"] && there.sync.folder == nil)
        let empty = Computer("Empty", Folder(), document: .fresh())
        #expect(empty.act(.find, at: start) == "")
    }

    @Test func stopping() {
        let (mac, _, folder) = pair()
        let was = folder.files
        mac.act(.disable, at: start + 10)
        mac.add("https://t2.example/")
        #expect(mac.act(.poll, at: start + 60) == "" && folder.files == was)
        #expect(mac.sync.rows().first?.key == "syncFolder")
    }

    @Test func theShapeLeavesOutWhenTabsWereActive() {
        let folder = Folder()
        let pc = Computer("PC", folder, document: .fresh())
        pc.add("https://t1.example/")
        pc.sync.local = pc.files
        let was = pc.sync.act(.shape)
        #expect(was.count == 64)
        var d = pc.document
        for i in d.items.indices { if case .tab(var t) = d.items[i].data { t.timeLastActiveAt = Date(); d.items[i].data = .tab(t) } }
        pc.document = d
        pc.sync.local = pc.files
        #expect(pc.sync.act(.shape) == was)
        pc.add("https://t2.example/")
        pc.sync.local = pc.files
        #expect(pc.sync.act(.shape) != was)
    }

    @Test func aBrokenTreeIsMadeWhole() {
        var d = SidebarDocument.fresh()
        let space = Spaces.ordered(d)[0]
        let gone = UUID()
        let lost = SidebarItem.tab("https://t1.example/", title: "", parent: gone)
        var a = SidebarItem.folder("a", parent: nil), b = SidebarItem.folder("b", parent: nil)
        a.parentID = b.id; b.parentID = a.id
        a.children = [b.id]; b.children = [a.id]
        d.items.removeAll { $0.id == space.pinnedContainerID }
        d.items += [lost, a, b]
        d.items[d.items.firstIndex { $0.id == space.todayContainerID }!].children += [gone, lost.id, lost.id]
        let s = SettingsSyncing.sound(d)
        let items = Dictionary(uniqueKeysWithValues: s.items.map { ($0.id, $0) })
        #expect(items[space.pinnedContainerID]?.container != nil)
        for item in s.items {
            for c in item.children { #expect(items[c]?.parentID == item.id) }
            if item.container == nil { #expect(items[item.parentID!]!.children.filter { $0 == item.id }.count == 1) }
        }
        #expect(SettingsSyncing.spaceOfItem(s)[lost.id] == space.id)
        #expect(SettingsSyncing.spaceOfItem(s)[a.id] == space.id && SettingsSyncing.spaceOfItem(s)[b.id] == space.id)
        #expect(SettingsSyncing.sound(s) == s)
    }

    @Test func aNewTabOnTheMacStaysInTheFile() {
        var d = SidebarDocument.fresh()
        let space = Spaces.ordered(d)[0]
        let blank = SidebarItem.tab("", title: "", parent: space.todayContainerID)
        d.items.append(blank)
        d.items[d.items.firstIndex { $0.id == space.todayContainerID }!].children.append(blank.id)
        #expect(!SidebarTabs.read(d).contains { $0.id == blank.id })
        let written = SidebarTabs.write([], into: d)
        #expect(written.items.contains { $0.id == blank.id })
        #expect(written.items.first { $0.id == space.todayContainerID }!.children.contains(blank.id))
    }
}
