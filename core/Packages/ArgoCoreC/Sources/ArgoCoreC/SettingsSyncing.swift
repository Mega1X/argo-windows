import ArgoCore
import Foundation

/// Settings ▸ Sync on Windows: the Mac's SettingsSyncService (Sources/Argo/Services) without its files, timers and
/// windows, which the shell keeps. The sidebar, the settings and the shortcuts go as one bundle through an "Argo"
/// folder in a folder OneDrive, Dropbox or a similar service syncs, in the Mac's format, so a Mac and a PC can share
/// one. ArgoCore decides what a look at the folder means (SettingsSync, SyncMixWait) and how two sidebars go together
/// (SidebarMerge, SettingsMerge, SyncAutoArchive).
///
/// The shell gives the texts of this PC's files (`local`) and of the folder's (`found`), asks for an action, writes
/// what `out` then holds and says how that went (`written`, `applied`). What a write or an apply changes in the state
/// counts only from then, so one that failed is tried again.
///
/// Windows has no shortcut editor yet: the Mac's keybindings.json is kept beside sidebar.json and goes back as it came.
public final class SettingsSyncing {
    public enum Action: String {
        case missing, enable, poll, useRemote, useLocal, disable, shape, applied, written, export, find, importFound, forgetFound
    }

    struct State: Codable, Equatable {
        var folder: String?
        var lastApplied: SyncManifest?
        var lastWritten: SyncManifest?
        var devices: [String] = []
    }

    struct Bundle: Equatable {
        var document: SidebarDocument
        var settings: AppSettings
        var keybindings: String
    }

    enum Look {
        case none, downloading, newer
        case mixed([String: String], wroteManifest: Bool, lacking: Bool)
        case bundle(SyncManifest, Bundle)
    }

    static let newerArgoError = "Your other computer syncs with a newer version of Argo. Update Argo on this PC to keep syncing."
    static let missingError = "The sync folder isn’t there now. Syncing goes on when it’s back."

    var state = State()
    var history = SyncHistory()
    var device = "PC"
    var deviceID = ""
    /// This PC's files: sidebar.json, settings.json, keybindings.json and archive.json, by name.
    public var local: [String: String] = [:]
    /// The folder's files that were read, and those on their way (a OneDrive file that isn't on this PC yet).
    public var found: [String: String] = [:]
    public var arriving: Set<String> = []
    /// What the shell writes after an action: "folder/<name>" or "local/<name>" → the text.
    public var out: [String: String] = [:]
    public private(set) var error: String?
    private(set) var pendingChoice: SyncBundleSummary?
    private(set) var awaiting = false
    private(set) var foundToImport: SyncBundleSummary?
    private var mixWait = SyncMixWait()
    private var writing: (manifest: SyncManifest, bundle: Bundle)?
    private var applying: (manifest: SyncManifest, bundle: Bundle, same: Bool, remember: Bool)?

    public init() {}

    public var folder: String? { state.folder }
    private var hasSynced: Bool { state.lastApplied != nil || state.lastWritten != nil }

    /// sync.json and sync-history.json as this PC left them; `seed` names the PC (never written anywhere itself).
    public func load(state text: String?, history old: String?, device: String, seed: String) {
        state = text.flatMap { try? Store.decoder.decode(State.self, from: Data($0.utf8)) } ?? State()
        history = old.flatMap { try? Store.decoder.decode(SyncHistory.self, from: Data($0.utf8)) } ?? SyncHistory()
        self.device = device.isEmpty ? "PC" : device
        deviceID = String(SHA256Text.hex("argo-sync:\(seed)").prefix(32))
        error = nil
        pendingChoice = nil
        foundToImport = nil
        awaiting = false
        mixWait.reset()
        writing = nil
        applying = nil
        out = [:]
    }

    /// Does `action`; "apply", "write" or "" says what the shell does with `out`. `shape` answers this PC's shape.
    public func act(_ action: Action, _ argument: String = "", now: Date = Date()) -> String {
        out = [:]
        switch action {
        case .missing: if state.folder != nil { error = Self.missingError }; return ""
        case .enable: return enable(argument, now: now)
        case .poll: return poll(now: now)
        case .useRemote:
            guard state.folder != nil, pendingChoice != nil else { return "" }
            switch look() {
            case .bundle(let manifest, let bundle):
                let answer = apply(manifest, bundle, merge: false)
                if !answer.isEmpty { pendingChoice = nil }
                return answer
            // The bundle changes as the question waits: ask again about the next whole one.
            case .downloading, .mixed: return ""
            case .newer: pendingChoice = nil; error = Self.newerArgoError; return ""
            case .none: pendingChoice = nil; return write(now: now)
            }
        case .useLocal:
            guard state.folder != nil, pendingChoice != nil else { return "" }
            if case .newer = look() { pendingChoice = nil; error = Self.newerArgoError; return "" }
            pendingChoice = nil
            return write(now: now)
        case .disable:
            state = State(devices: state.devices)
            history = SyncHistory()
            pendingChoice = nil
            awaiting = false
            error = nil
            mixWait.reset()
            writing = nil
            applying = nil
            keep()
            return ""
        case .shape: return shape()
        case .applied: return applied(argument)
        case .written: return written(argument)
        case .export:
            guard let bundle = localBundle(), let files = files(of: bundle) else { return "" }
            put(files, manifest: manifest(files, now: now, parents: []))
            return "write"
        case .find:
            foundToImport = nil
            guard case .bundle(let manifest, let bundle) = look() else { return "" }
            foundToImport = SyncBundleSummary(manifest: manifest, document: bundle.document)
            return "found"
        case .importFound:
            guard foundToImport != nil, case .bundle(let manifest, let bundle) = look() else { foundToImport = nil; return "" }
            foundToImport = nil
            return apply(manifest, bundle, merge: false, remember: false)
        case .forgetFound: foundToImport = nil; return ""
        }
    }

    // MARK: Looks

    private func enable(_ folder: String, now: Date) -> String {
        state.folder = folder
        state.lastApplied = nil
        state.lastWritten = nil
        history = SyncHistory()
        error = nil
        pendingChoice = nil
        awaiting = false
        mixWait.reset()
        writing = nil
        applying = nil
        keep()
        switch look() {
        case .bundle(let manifest, let bundle) where manifest.deviceID != deviceID:
            pendingChoice = SyncBundleSummary(manifest: manifest, document: bundle.document)
            return ""
        case .downloading: awaiting = true; return ""
        case .mixed(let files, let wroteManifest, let lacking):
            _ = mixWait.shouldRewrite(files, at: now, wroteManifest: wroteManifest, lacking: lacking, synced: false)
            awaiting = true
            return ""
        case .newer: error = Self.newerArgoError; return ""
        case .bundle, .none: return write(now: now)
        }
    }

    private func poll(now: Date) -> String {
        if error == Self.missingError { error = nil }
        guard state.folder != nil, pendingChoice == nil else { return "" }
        let look = look()
        if case .mixed = look {} else { mixWait.reset() }
        if case .newer = look {} else if error == Self.newerArgoError { error = nil }
        switch look {
        case .downloading: awaiting = true; return ""
        case .mixed(let files, let wroteManifest, let lacking):
            guard mixWait.shouldRewrite(files, at: now, wroteManifest: wroteManifest, lacking: lacking, synced: hasSynced) else {
                awaiting = true
                return ""
            }
            mixWait.reset()
            awaiting = false
            return write(now: now)
        case .newer: awaiting = false; error = Self.newerArgoError; return ""
        case .bundle(let manifest, let bundle):
            awaiting = false
            if !hasSynced {
                if manifest.deviceID != deviceID {
                    pendingChoice = SyncBundleSummary(manifest: manifest, document: bundle.document)
                    return ""
                }
            } else if SettingsSync.shouldApply(remote: manifest, lastApplied: state.lastApplied, deviceID: deviceID) {
                return apply(manifest, bundle)
            }
        case .none: awaiting = false; return write(now: now)
        }
        guard let bundle = localBundle(), let files = files(of: bundle) else { return "" }
        return files.mapValues(SHA256Text.hex) == state.lastWritten?.files ? "" : write(now: now)
    }

    /// What the folder holds (SettingsSync.folderState decides).
    private func look() -> Look {
        let names = [SettingsSync.manifestName] + SettingsSync.fileNames
        let hashes = found.filter { names.contains($0.key) }.mapValues(SHA256Text.hex)
        var states: [String: SyncFileState] = [:]
        for name in SettingsSync.fileNames {
            states[name] = arriving.contains(name) ? .downloading : hashes[name].map { .present(hash: $0) } ?? .missing
        }
        let text = found[SettingsSync.manifestName]
        let manifest = text.flatMap { try? Store.decoder.decode(SyncManifest.self, from: Data($0.utf8)) }
        let manifestState: SyncManifestState = arriving.contains(SettingsSync.manifestName) ? .downloading
            : text == nil ? .missing
            : manifest.map { .read($0) } ?? .unreadable(version: SettingsSync.manifestVersion(in: Data(text!.utf8)))
        var bundle: Bundle?
        let files = hashes.filter { $0.key != SettingsSync.manifestName }
        if let manifest, SettingsSync.isComplete(manifest, hashes: files), let sidebar = found[SettingsSync.sidebarName],
           let settings = found[SettingsSync.settingsName],
           let document = try? Store.decoder.decode(SidebarDocument.self, from: Data(sidebar.utf8)),
           let appSettings = try? Store.decoder.decode(AppSettings.self, from: Data(settings.utf8)) {
            bundle = Bundle(document: document, settings: appSettings, keybindings: found[SettingsSync.keybindingsName] ?? "{}")
        }
        let folderState = SettingsSync.folderState(manifest: manifestState, files: states, readable: bundle != nil)
        switch folderState {
        case .empty: return .none
        case .arriving where !SettingsSync.isLacking(manifest: manifestState, files: states): return .downloading
        case .newer: return .newer
        case .mixed, .arriving:
            return .mixed(hashes, wroteManifest: manifest?.deviceID == deviceID, lacking: folderState == .arriving)
        case .whole:
            guard let manifest, let bundle else { return .downloading }
            return .bundle(manifest, bundle)
        }
    }

    // MARK: This PC's bundle

    /// Nil while sidebar.json doesn't read: a sidebar that can't be read is never written over another computer's.
    private func localBundle() -> Bundle? {
        guard let text = local[SettingsSync.sidebarName],
              var document = try? Store.decoder.decode(SidebarDocument.self, from: Data(text.utf8)), !document.spaces.isEmpty
        else { return nil }
        document = document.forSync()
        document.items.sort { SettingsSync.precedes($0.id, $1.id) }
        return Bundle(document: document, settings: settingsLoaded(local[SettingsSync.settingsName]).settings.forSync(),
                      keybindings: local[SettingsSync.keybindingsName] ?? found[SettingsSync.keybindingsName] ?? "{}")
    }

    private func files(of bundle: Bundle) -> [String: String]? {
        guard let sidebar = try? Store.encoder.encode(bundle.document), let settings = try? Store.encoder.encode(bundle.settings)
        else { return nil }
        return [SettingsSync.sidebarName: String(decoding: sidebar, as: UTF8.self),
                SettingsSync.settingsName: String(decoding: settings, as: UTF8.self),
                SettingsSync.keybindingsName: bundle.keybindings]
    }

    /// This PC's bundle without when its tabs were last active, as one hash: what a change here is told by (#598).
    private func shape() -> String {
        guard var bundle = localBundle() else { return "" }
        bundle.document = bundle.document.withoutActivity()
        return files(of: bundle).map { f in SHA256Text.hex(SettingsSync.fileNames.map { f[$0] ?? "" }.joined(separator: "\n")) } ?? ""
    }

    private func autoArchived() -> [(id: UUID, at: Date, space: UUID?)] {
        let items = local["archive.json"].flatMap { try? Store.decoder.decode([ArchivedItem].self, from: Data($0.utf8)) } ?? []
        return items.filter { $0.reason == .auto }.map { ($0.id, $0.archivedAt, $0.sourceSpaceID) }
    }

    // MARK: Writing

    private func manifest(_ files: [String: String], now: Date, parents: [UUID]) -> SyncManifest {
        SyncManifest(device: device, deviceID: deviceID, writtenAt: now, files: files.mapValues(SHA256Text.hex), id: UUID(),
                     parentIDs: parents, autoArchived: SyncAutoArchive.listed(autoArchived().map { ($0.id, $0.at) }, now: now))
    }

    private func put(_ files: [String: String], manifest: SyncManifest) {
        for (name, text) in files { out["folder/\(name)"] = text }
        let text = (try? Store.encoder.encode(manifest)) ?? Data()
        out["folder/\(SettingsSync.manifestName)"] = String(decoding: text, as: UTF8.self)
    }

    private func write(now: Date) -> String {
        guard let bundle = localBundle(), let files = files(of: bundle) else { return "" }
        let manifest = manifest(files, now: now, parents: history.ids)
        put(files, manifest: manifest)
        // The other computer's shortcuts, which this PC had none of: kept here too, for a folder that is emptied.
        if local[SettingsSync.keybindingsName] == nil, let keys = found[SettingsSync.keybindingsName] {
            out["local/\(SettingsSync.keybindingsName)"] = keys
        }
        writing = (manifest, bundle)
        return "write"
    }

    /// The folder took the bundle, or `failure` says why it didn't.
    private func written(_ failure: String) -> String {
        guard let done = writing else { return "" }
        writing = nil
        guard failure.isEmpty else {
            error = "The sync folder could not be written: \(failure)"
            return ""
        }
        state.lastWritten = done.manifest
        error = nil
        if let id = done.manifest.id { history.remember(id, done.bundle.document, settings: done.bundle.settings) }
        keep()
        return ""
    }

    // MARK: Applying

    /// SettingsSyncService.apply: `merge` keeps what changed here since the bundle both had; "Use That Sidebar" and an
    /// import take the bundle whole.
    private func apply(_ manifest: SyncManifest, _ bundle: Bundle, merge: Bool = true, remember: Bool = true) -> String {
        guard !bundle.document.spaces.isEmpty else { return "" }
        var document = bundle.document
        var settings = bundle.settings
        let archived = autoArchived()
        if merge, var base = history.base(for: manifest) {
            // A sidebar here that doesn't read now may only be busy: wait for the next look.
            guard let here = localBundle() else { return "" }
            let hereIDs = Set(here.document.items.map(\.id)), thereIDs = Set(bundle.document.items.map(\.id))
            let spaces = Self.spaceOfItem(here.document)
            func limit(_ id: UUID) -> AutoArchiveChoice {
                let space = spaces[id] ?? archived.first { $0.id == id }?.space
                return here.settings.autoArchive(profileID: here.document.spaces.first { $0.id == space }?.profileID)
            }
            let archivedHere = Dictionary(archived.map { ($0.id, $0.at) }, uniquingKeysWith: max)
                .filter { !hereIDs.contains($0.key) && thereIDs.contains($0.key) }
            let archivedThere = manifest.autoArchivedTabs.filter { hereIDs.contains($0.key) && !thereIDs.contains($0.key) }
            let back = SyncAutoArchive.undone(archived: archivedHere, seen: bundle.document.lastActive, limit: limit)
                .union(SyncAutoArchive.undone(archived: archivedThere, seen: here.document.lastActive, limit: limit))
            base = base.removing(back)
            let merged = SidebarMerge.merge(base: base, local: here.document, remote: bundle.document)
            if !merged.spaces.isEmpty { document = merged }
            if let baseSettings = history.baseSettings(for: manifest) {
                settings = SettingsMerge.merge(base: baseSettings, local: here.settings, remote: bundle.settings)
            }
        }
        let same = document == bundle.document && settings == bundle.settings
        let mine = settingsLoaded(local[SettingsSync.settingsName]).settings
        let kept = SharedFavorites.shaped(Self.sound(document), on: settings.sharedFavorites)
        guard let sidebar = try? Store.encoder.encode(kept),
              let text = SettingsPage.written(mine.applyingSynced(settings), over: local[SettingsSync.settingsName])
        else { return "" }
        out["local/\(SettingsSync.settingsName)"] = text
        out["local/\(SettingsSync.keybindingsName)"] = bundle.keybindings
        // Tabs this PC archived by itself that are back in the sidebar leave the archive.
        let listed = Set(kept.items.map(\.id))
        let returned = archived.map(\.id).filter(listed.contains)
        if !returned.isEmpty { out["forget"] = returned.map(\.uuidString).joined(separator: "\n") }
        out["local/\(SettingsSync.sidebarName)"] = String(decoding: sidebar, as: UTF8.self)
        applying = (manifest, bundle, same, remember)
        return "apply"
    }

    /// The windows show the applied sidebar and `local` holds this PC's files as they are now; `failure` when a file
    /// here couldn't be written, and the next look tries again.
    private func applied(_ failure: String) -> String {
        guard let done = applying else { return "" }
        applying = nil
        guard failure.isEmpty else {
            error = "The synced sidebar could not be saved on this PC: \(failure)"
            return ""
        }
        guard done.remember else { return "" }
        state.lastApplied = done.manifest
        if let id = done.manifest.id { history.remember(id, done.bundle.document, settings: done.bundle.settings) }
        // What is here now is what the folder holds: nothing goes back until something changes here. A merge that kept
        // something changed here differs, and goes up with the next look.
        var last = done.manifest
        if done.same, let bundle = localBundle(), let files = files(of: bundle) { last.files = files.mapValues(SHA256Text.hex) }
        state.lastWritten = last
        if done.manifest.deviceID != deviceID, !state.devices.contains(done.manifest.device) { state.devices.append(done.manifest.device) }
        error = nil
        keep()
        return ""
    }

    private func keep() {
        out["local/sync.json"] = String(decoding: (try? Store.encoder.encode(state)) ?? Data("{}".utf8), as: UTF8.self)
        out["local/sync-history.json"] = String(decoding: (try? Store.encoder.encode(history)) ?? Data("{}".utf8), as: UTF8.self)
    }

    // MARK: The document

    static func spaceOfItem(_ document: SidebarDocument) -> [UUID: UUID] {
        let items = Dictionary(document.items.map { ($0.id, $0) }, uniquingKeysWith: { a, _ in a })
        var out: [UUID: UUID] = [:]
        for space in document.spaces {
            var queue = [space.favoritesContainerID, space.pinnedContainerID, space.todayContainerID]
            while let id = queue.popLast() {
                guard out[id] == nil else { continue }
                out[id] = space.id
                queue += items[id]?.children ?? []
            }
        }
        return out
    }

    /// The document as the shell can show it whatever a merge left (SidebarStore.repair): each space has its three
    /// places, each item is listed once, by its parent, and one that hangs under nothing goes to the first space's Today.
    static func sound(_ document: SidebarDocument) -> SidebarDocument {
        var document = document
        guard let first = Spaces.ordered(document).first else { return document }
        var order: [UUID] = []
        var items: [UUID: SidebarItem] = [:]
        for item in document.items where items[item.id] == nil { items[item.id] = item; order.append(item.id) }
        for space in document.spaces {
            for (id, kind) in [(space.favoritesContainerID, ContainerKind.favorites(spaceID: space.id)),
                               (space.pinnedContainerID, .pinned(spaceID: space.id)), (space.todayContainerID, .today(spaceID: space.id))]
            where items[id]?.container == nil {
                if items[id] == nil { order.append(id) }
                items[id] = SidebarItem.container(kind, id: id)
            }
        }
        let today = first.todayContainerID
        for id in order {
            guard let item = items[id], item.container == nil else { continue }
            if item.parentID.map({ items[$0] == nil || $0 == id }) ?? true { items[id]!.parentID = today }
        }
        // An item inside itself comes out to Today.
        for id in order where items[id]?.container == nil {
            var seen: Set<UUID> = [id]
            var up = items[id]?.parentID
            while let p = up {
                guard seen.insert(p).inserted else { items[id]!.parentID = today; break }
                up = items[p]?.parentID
            }
        }
        var listed = Set<UUID>()
        for id in order {
            items[id]!.children = items[id]!.children.filter { items[$0]?.parentID == id && listed.insert($0).inserted }
        }
        for id in order where !listed.contains(id) {
            if let p = items[id]?.parentID { items[p]?.children.append(id) }
        }
        document.items = order.compactMap { items[$0] }
        return document
    }

    // MARK: Settings ▸ Sync

    static func describe(_ s: SyncBundleSummary) -> String {
        let format = DateFormatter()
        format.dateStyle = .medium
        format.timeStyle = .short
        return "\(s.device) saved \(s.spaces) \(s.spaces == 1 ? "space" : "spaces") and \(s.tabs) \(s.tabs == 1 ? "tab" : "tabs") on "
            + "\(format.string(from: s.writtenAt))."
    }

    func status(now: Date = Date()) -> String {
        if let error { return error }
        if awaiting { return "Waiting for your other computer’s sidebar to arrive…" }
        if pendingChoice != nil { return "Waiting for your choice." }
        guard let last = state.lastWritten?.writtenAt else { return "Not synced yet." }
        let minutes = Int(max(0, now.timeIntervalSince(last)) / 60)
        func ago(_ n: Int, _ unit: String) -> String { "Synced \(n) \(unit)\(n == 1 ? "" : "s") ago." }
        return minutes < 1 ? "Synced just now." : minutes < 60 ? ago(minutes, "minute")
            : minutes < 1440 ? ago(minutes / 60, "hour") : ago(minutes / 1440, "day")
    }

    func rows(now: Date = Date()) -> [SettingsPage.Row] {
        func button(_ key: String, _ label: String, _ detail: String, _ title: String) -> SettingsPage.Row {
            SettingsPage.Row(section: "Sync", key: key, kind: .button, value: "", label: label, detail: detail, options: [("", title)])
        }
        var rows: [SettingsPage.Row] = []
        if let folder = state.folder {
            let others = state.devices.isEmpty ? "" : " Also on \(state.devices.joined(separator: ", "))."
            if let found = pendingChoice {
                rows.append(button("syncUseRemote", "Use the sidebar from your other computer?",
                                   Self.describe(found) + " Using it replaces this PC’s sidebar, settings and shortcuts.",
                                   "Use That Sidebar"))
                rows.append(button("syncUseLocal", "Or keep this PC’s sidebar",
                                   "Your other computer takes this PC’s sidebar and settings in place of its own.",
                                   "Replace It with This PC’s"))
            }
            rows.append(button("syncStop", "Syncing through \(folder)", status(now: now) + others, "Stop Syncing"))
        } else {
            rows.append(button("syncFolder", "Sync through a folder",
                               "Choose a folder in OneDrive, Dropbox or a similar service. Argo keeps its files in an “Argo” folder "
                                   + "inside it.", "Use a Folder…"))
        }
        if let found = foundToImport {
            rows.append(button("syncImportUse", "Import these settings?",
                               Self.describe(found) + " Importing replaces this PC’s sidebar, settings and shortcuts.", "Import"))
            rows.append(button("syncImportCancel", "Or leave them", "Nothing changes on this PC.", "Cancel"))
        } else {
            rows.append(button("syncExport", "Export settings", "Save your sidebar, settings and shortcuts in a folder.", "Export…"))
            rows.append(button("syncImport", "Import settings",
                               "Spaces, pinned tabs, favorites, folders, settings and shortcuts sync. Logins, cookies and history "
                                   + "stay on each computer.", "Import…"))
        }
        return rows
    }
}

/// SHA-256 (FIPS 180-4) of a text's bytes, in hex: what a manifest names each file by. ArgoCore's own is private to it.
enum SHA256Text {
    private static let k: [UInt32] = [
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01,
        0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc,
        0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
        0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08,
        0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
        0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2]

    static func hex(_ text: String) -> String {
        var bytes = Array(text.utf8)
        let bits = UInt64(bytes.count) * 8
        bytes.append(0x80)
        while bytes.count % 64 != 56 { bytes.append(0) }
        for shift in stride(from: 56, through: 0, by: -8) { bytes.append(UInt8(truncatingIfNeeded: bits >> UInt64(shift))) }
        var h: [UInt32] = [0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19]
        var w = [UInt32](repeating: 0, count: 64)
        func turn(_ x: UInt32, _ n: UInt32) -> UInt32 { (x >> n) | (x << (32 - n)) }
        for start in stride(from: 0, to: bytes.count, by: 64) {
            for i in 0..<16 {
                let j = start + i * 4
                w[i] = UInt32(bytes[j]) << 24 | UInt32(bytes[j + 1]) << 16 | UInt32(bytes[j + 2]) << 8 | UInt32(bytes[j + 3])
            }
            for i in 16..<64 {
                let a = turn(w[i - 15], 7) ^ turn(w[i - 15], 18) ^ (w[i - 15] >> 3)
                let b = turn(w[i - 2], 17) ^ turn(w[i - 2], 19) ^ (w[i - 2] >> 10)
                w[i] = w[i - 16] &+ a &+ w[i - 7] &+ b
            }
            var v = h
            for i in 0..<64 {
                let s1 = turn(v[4], 6) ^ turn(v[4], 11) ^ turn(v[4], 25)
                let choice = (v[4] & v[5]) ^ (~v[4] & v[6])
                let t1 = v[7] &+ s1 &+ choice &+ k[i] &+ w[i]
                let s0 = turn(v[0], 2) ^ turn(v[0], 13) ^ turn(v[0], 22)
                let most = (v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2])
                v = [t1 &+ s0 &+ most, v[0], v[1], v[2], v[3] &+ t1, v[4], v[5], v[6]]
            }
            for i in 0..<8 { h[i] = h[i] &+ v[i] }
        }
        return h.map { let s = String($0, radix: 16); return String(repeating: "0", count: 8 - s.count) + s }.joined()
    }
}

// MARK: The C interface (ABI 98)

/// The shell's one sync, used on its UI thread; the lock is for the settings page's rows.
enum SharedSync {
    private static let lock = NSLock()
    nonisolated(unsafe) private static let sync = SettingsSyncing()
    static func with<T>(_ body: (SettingsSyncing) -> T) -> T { lock.withLock { body(sync) } }
}

@_cdecl("argo_core_sync_load")
public func argo_core_sync_load(_ state: UnsafePointer<CChar>?, _ history: UnsafePointer<CChar>?, _ device: UnsafePointer<CChar>?,
                                _ seed: UnsafePointer<CChar>?) {
    SharedSync.with {
        $0.load(state: state.map { String(cString: $0) }, history: history.map { String(cString: $0) }, device: string(device),
                seed: string(seed))
    }
}

/// A file for the next action: "local/<name>" or "folder/<name>", NULL when it isn't there; `arriving` for one of the
/// folder's still on its way.
@_cdecl("argo_core_sync_file")
public func argo_core_sync_file(_ name: UnsafePointer<CChar>?, _ text: UnsafePointer<CChar>?, _ arriving: Int32) {
    let parts = string(name).split(separator: "/", maxSplits: 1).map(String.init)
    guard parts.count == 2 else { return }
    let text = text.map { String(cString: $0) }
    SharedSync.with { sync in
        if parts[0] == "local" { sync.local[parts[1]] = text; return }
        sync.found[parts[1]] = text
        if arriving != 0 { sync.arriving.insert(parts[1]) } else { sync.arriving.remove(parts[1]) }
    }
}

/// Does an action (SettingsSyncing.Action): "apply" or "write" when argo_core_sync_take then has files to write.
@_cdecl("argo_core_sync_act")
public func argo_core_sync_act(_ action: UnsafePointer<CChar>?, _ argument: UnsafePointer<CChar>?, _ now: Double) -> UnsafeMutablePointer<CChar> {
    guard let action = SettingsSyncing.Action(rawValue: string(action)) else { return returned("") }
    let at = now > 0 ? Date(timeIntervalSince1970: now) : Date()
    return returned(SharedSync.with { $0.act(action, string(argument), now: at) })
}

/// The text the last action left under `name` ("local/<name>", "folder/<name>", "forget"), "" for none; for "sync" the
/// folder synced through, and for "status" how that goes.
@_cdecl("argo_core_sync_take")
public func argo_core_sync_take(_ name: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let name = string(name)
    return returned(SharedSync.with { sync in
        switch name {
        case "sync": sync.folder ?? ""
        case "status": sync.status()
        default: sync.out[name] ?? ""
        }
    })
}
