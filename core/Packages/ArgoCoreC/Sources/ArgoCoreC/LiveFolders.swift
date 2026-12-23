import ArgoCore
import Foundation

/// Live folders on Windows: pinned folders that fill themselves from GitHub, GitLab, Jira or Azure DevOps, by the Mac's
/// own plugins (resources/live-folder-plugins) and its rules for what a refresh does to the tabs (SidebarStore's
/// applyPluginResults, applyLiveFailure and expireLiveItems). The shell runs a plugin's script in a hidden page that
/// may load nothing, and does each fetch it asks for itself, in the folder's profile, once `permitted` has agreed.
///
/// A plugin's functions are synchronous, and so is its `argo.session.fetch`; a page can't wait. So the script runs
/// again from the start each time an answer arrives, with every answer so far to hand, until it asks for nothing new.
public enum LiveFolders {
    /// As on the Mac: a refresh every two minutes, a failed one tried again after 30 s, and an item that left the
    /// results stays two minutes.
    static let refreshInterval: TimeInterval = 120
    static let retryInterval: TimeInterval = 30
    static let retention: TimeInterval = 120

    /// A folder the window shows: pinned, with a plugin. One an older Mac saved without its plugin stays as it is.
    static func shown(_ item: SidebarItem) -> Bool { item.isLiveFolder && item.liveFolder?.plugin != nil }

    // MARK: Plugins

    /// The bundled plugins in `folder`, by name.
    static func packages(_ folder: String) -> [LiveFolderPluginPackage] {
        let root = URL(fileURLWithPath: folder, isDirectory: true)
        let names = ((try? FileManager.default.contentsOfDirectory(atPath: folder)) ?? []).sorted()
        return LiveFolderPluginCatalog(directories: names.map { root.appendingPathComponent($0, isDirectory: true) }).packages
            .sorted { $0.manifest.name < $1.manifest.name }
    }

    /// What a plugin's describe() said last, for the folder's page: its filters' and groups' names and its messages.
    private static let lock = NSLock()
    nonisolated(unsafe) private static var presentations: [String: LiveFolderPluginPresentation] = [:]

    static func presentation(_ id: String) -> LiveFolderPluginPresentation? {
        lock.lock()
        defer { lock.unlock() }
        return presentations[id]
    }

    private static func note(_ presentation: LiveFolderPluginPresentation?, for id: String) {
        guard let presentation, (try? presentation.validate()) != nil else { return }
        lock.lock()
        presentations[id] = presentation
        lock.unlock()
    }

    static func json(_ object: Any) -> String {
        guard let data = try? JSONSerialization.data(withJSONObject: object, options: [.sortedKeys, .fragmentsAllowed]) else { return "null" }
        // Two line ends JSON allows and older scripts didn't.
        return String(decoding: data, as: UTF8.self).replacingOccurrences(of: "\u{2028}", with: "\\u2028")
            .replacingOccurrences(of: "\u{2029}", with: "\\u2029")
    }

    static func object(_ value: some Encodable) -> Any {
        (try? JSONEncoder().encode(value)).flatMap { try? JSONSerialization.jsonObject(with: $0) } ?? [String: Any]()
    }

    /// The script that runs `steps` (a function of the plugin and a fresh copy of `input`) as described above. What it
    /// has to say comes as console lines "<mark><kind><part>/<parts>:<text>", in parts because a line may be cut:
    /// kind "f" a fetch it needs, `{"url", "headers"}`, answered by calling argoAnswer; "d" its result.
    static func script(_ plugin: String, steps: String, input: Any, mark: String) -> String {
        """
        (() => {
        const make = (argo) => {
        \(plugin)
        };
        const steps = \(steps);
        const input = \(json(json(input)));
        const log = console.log.bind(console);
        const seen = new Map();
        let waiting = null;
        const say = (kind, value) => {
          const text = JSON.stringify(value), size = 8000, parts = Math.ceil(text.length / size);
          for (let i = 0; i < parts; i++) log(\(json(mark)) + kind + (i + 1) + "/" + parts + ":" + text.slice(i * size, (i + 1) * size));
        };
        const run = () => {
          waiting = null;
          const argo = {session: {fetch(url, options) {
            const ask = {url: String(url), headers: {}};
            for (const [name, value] of Object.entries(options?.headers ?? {})) ask.headers[name] = String(value);
            const key = JSON.stringify(ask);
            if (seen.has(key)) return {...seen.get(key)};
            waiting ??= {key, ask};
            throw new Error("waiting");
          }}};
          let out;
          try { out = steps(make(argo), JSON.parse(input)); }
          catch (e) { out = {error: String(e?.message ?? e)}; }
          if (waiting) say("f", waiting.ask); else say("d", out);
        };
        globalThis.argoAnswer = (answer) => {
          if (!waiting) return;
          seen.set(waiting.key, answer);
          run();
        };
        run();
        })();
        """
    }

    // MARK: Refreshing

    /// What a refresh was asked with: an answer to anything else is dropped.
    static func context(_ live: LiveFolderData) -> String {
        guard let plugin = live.plugin else { return "" }
        let asked = LiveFolderPluginConfiguration(id: plugin.id, settings: plugin.settings, filters: plugin.filters,
                                                  state: plugin.state, sessionOrigins: plugin.sessionOrigins)
        return json(object(asked))
    }

    static func needsSignIn(_ live: LiveFolderData) -> Bool {
        live.lastError == .notSignedIn || live.plugin?.snapshot?.warning != nil
    }

    static func due(_ live: LiveFolderData, now: Date) -> Bool {
        guard let last = live.lastFetch else { return true }
        return now.timeIntervalSince(last) >= (live.lastError != nil || needsSignIn(live) ? retryInterval : refreshInterval)
    }

    /// A refresh of the folder: the script to run and its context; nil for no such folder or plugin.
    static func refreshing(_ document: SidebarDocument, _ id: UUID, plugins: String, mark: String) -> (script: String, context: String)? {
        guard let folder = document.items.first(where: { $0.id == id }), let live = folder.liveFolder, let plugin = live.plugin,
              let package = packages(plugins).first(where: { $0.manifest.id == plugin.id }),
              var input = object(plugin) as? [String: Any] else { return nil }
        input["groups"] = groups(document, id)
        input["snapshot"] = nil
        let steps = """
        (plugin, input) => {
          const again = () => JSON.parse(JSON.stringify(input));
          const out = {describe: plugin.describe()};
          try { out.snapshot = plugin.refresh(again()); }
          catch (e) { out.error = String(e?.message ?? e); out.state = e?.state ?? null; }
          out.signIn = plugin.signIn({...again(), state: out.state ?? input.state});
          return out;
        }
        """
        return (script(package.script, steps: steps, input: input, mark: mark), context(live))
    }

    private struct SignIn: Decodable {
        var title: String
        var url: String
        var warning: String
        var emptyText: String?
        var failureText: String?
        var failureURL: String?
        var instanceLabel: String?
        var detailLabel: String?

        func put(in plugin: inout LiveFolderPluginConfiguration) {
            guard (try? LiveFolderPluginItem(id: title, url: url, title: title).validate()) != nil else { return }
            plugin.signIn = .init(title: title, url: url)
            plugin.signInWarning = warning
            plugin.emptyText = emptyText
            plugin.failureText = failureText
            plugin.failureURL = failureURL
            plugin.instanceLabel = instanceLabel
            plugin.detailLabel = detailLabel
        }
    }

    private struct Answer: Decodable {
        var describe: LiveFolderPluginPresentation?
        var signIn: SignIn?
        var error: String?
        var state: [String: String]?
        var address: String?
    }

    private struct Refreshed: Decodable { var snapshot: LiveFolderPluginSnapshot? }

    private static func decode<T: Decodable>(_ type: T.Type, _ json: String) -> T? {
        let decoder = JSONDecoder()
        decoder.dateDecodingStrategy = .secondsSince1970
        return try? decoder.decode(type, from: Data(json.utf8))
    }

    /// The document after a refresh answered `result` ("" when it never did); nil when the folder is gone or its
    /// settings changed meanwhile.
    static func applying(_ result: String, to id: UUID, context asked: String, in document: SidebarDocument, now: Date) -> SidebarDocument? {
        var document = document
        guard let at = document.items.firstIndex(where: { $0.id == id }), var live = document.items[at].liveFolder,
              let plugin = live.plugin, context(live) == asked else { return nil }
        let answer = decode(Answer.self, result)
        note(answer?.describe, for: plugin.id)
        if var kept = live.plugin {
            answer?.signIn?.put(in: &kept)
            live.plugin = kept
        }
        if let answer, answer.error == nil, let snapshot = decode(Refreshed.self, result)?.snapshot, (try? snapshot.validate()) != nil {
            fill(&document, id, live, with: snapshot, now: now)
            return document
        }
        live.lastFetch = now
        live.lastError = answer?.error.flatMap(LiveFolderError.init(rawValue:)) ?? (result.isEmpty ? .network : .unexpectedPage)
        if let state = answer?.state, !state.isEmpty { live.plugin?.state = state }
        document.items[at].liveFolder = live
        return document
    }

    /// The Mac's applyPluginResults: a tab for each item, in the plugin's order; one whose item left stays for a while
    /// (`expiring`), unless a filter or its repository was switched off.
    private static func fill(_ document: inout SidebarDocument, _ id: UUID, _ live: LiveFolderData,
                             with snapshot: LiveFolderPluginSnapshot, now: Date) {
        var live = live
        var place = Dictionary(document.items.enumerated().map { ($1.id, $0) }, uniquingKeysWith: { first, _ in first })
        guard let folder = place[id] else { return }
        let hidden = Set(live.hiddenItems)
        let filtersChanged = live.plugin.map { p in p.snapshotFilters.map { Set($0) != Set(p.filters) } ?? false } ?? false
        let wanted = snapshot.items.filter { !hidden.contains($0.url) && !live.filter.isRepositoryHidden($0.group ?? "") }
        let groups = Dictionary((live.plugin?.snapshot?.items ?? []).map { ($0.url, $0.group ?? "") }, uniquingKeysWith: { first, _ in first })
        var existing: [String: UUID] = [:]
        for child in document.items[folder].children {
            if let i = place[child], let url = document.items[i].tab?.liveItemURL { existing[url] = child }
        }
        let firstFill = live.lastFetch == nil || (live.lastError != nil && existing.isEmpty)
        var order: [UUID] = []
        for item in wanted {
            if let child = existing.removeValue(forKey: item.url), let i = place[child], var tab = document.items[i].tab {
                tab.savedTitle = item.title
                tab.liveSubtitle = item.subtitle
                tab.liveGoneAt = nil
                document.items[i].data = .tab(tab)
                order.append(child)
            } else {
                var made = SidebarItem.tab(item.url, title: item.title, parent: id)
                if var tab = made.tab {
                    tab.liveItemURL = item.url
                    tab.liveSubtitle = item.subtitle
                    made.data = .tab(tab)
                }
                made.isUnread = !firstFill
                made.createdAt = item.createdAt ?? now
                place[made.id] = document.items.count
                document.items.append(made)
                order.append(made.id)
            }
        }
        let preserved = Set(snapshot.preservedGroups.map { $0.lowercased() })
        var gone = Set<UUID>()
        for (url, child) in existing {
            guard let i = place[child], var tab = document.items[i].tab else { continue }
            let group = groups[url]
            let keeps = group.map { preserved.contains($0.lowercased()) } ?? false
            if (group.map { live.filter.isRepositoryHidden($0) } ?? false) || (filtersChanged && !keeps) {
                if LiveItemPage.shows(tab.url, item: url) { gone.insert(child); continue }
                tab.liveGoneAt = nil
            } else if tab.liveGoneAt == nil, !keeps {
                tab.liveGoneAt = now
            }
            document.items[i].data = .tab(tab)
        }
        document.items[folder].children = order + document.items[folder].children.filter { !order.contains($0) && !gone.contains($0) }
        live.lastFetch = now
        live.lastError = nil
        var cached = snapshot
        let incoming = Set(snapshot.items.map(\.url))
        let retained = Set(document.items[folder].children.compactMap { place[$0].flatMap { document.items[$0].tab?.liveItemURL } })
        cached.items += (live.plugin?.snapshot?.items ?? []).filter { !incoming.contains($0.url) && retained.contains($0.url) }
        let filters = live.plugin?.filters
        live.plugin?.snapshot = cached
        live.plugin?.snapshotFilters = filters
        document.items[folder].liveFolder = live
        document.items.removeAll { gone.contains($0.id) }
    }

    /// Without the tabs whose item left the results long enough ago; one in `open` (shown in a window) stays, and so
    /// does one that went to another page. Nil when nothing goes.
    /// Only `space`'s folders: a window has its own list of each space's tabs, which it must be told of.
    static func expiring(_ document: SidebarDocument, space: UUID? = nil, open: Set<UUID>, now: Date) -> SidebarDocument? {
        let folders = Set(SidebarTabs.read(document, space: space).filter(\.live).compactMap(\.id))
        let gone = Set(document.items.filter { item in
            guard let parent = item.parentID, folders.contains(parent), !open.contains(item.id), let tab = item.tab,
                  let url = tab.liveItemURL, let at = tab.liveGoneAt else { return false }
            return LiveItemPage.shows(tab.url, item: url) && now.timeIntervalSince(at) >= retention
        }.map(\.id))
        guard !gone.isEmpty else { return nil }
        var document = document
        document.items.removeAll { gone.contains($0.id) }
        for i in document.items.indices where folders.contains(document.items[i].id) {
            document.items[i].children.removeAll { gone.contains($0) }
        }
        return document
    }

    /// The folder's repositories or projects, those switched off included (SidebarStore.liveRepositories).
    static func groups(_ document: SidebarDocument, _ id: UUID) -> [String] {
        guard let live = document.items.first(where: { $0.id == id })?.liveFolder else { return [] }
        var names: [String: String] = [:]
        for name in (live.plugin?.snapshot?.items.compactMap(\.group) ?? []) + live.filter.hiddenRepositories
        where names[name.lowercased()] == nil { names[name.lowercased()] = name }
        return names.values.sorted { $0.lowercased() < $1.lowercased() }
    }

    // MARK: Fetching

    /// "ok", the address and the headers to send ("Name: value"), a line each, for a fetch the folder's plugin asks for; "" when the
    /// address is outside the folder's origins or a header isn't the plugin's to set (LiveFolderPluginProcess).
    static func permitted(_ url: String, headers: [String: String], origins: [String]) -> String {
        guard let address = URL(string: url), origins.contains(where: { (try? LiveFolderSessionOrigin($0))?.permits(address) == true })
        else { return "" }
        let blocked: Set = ["cookie", "authorization", "proxy-authorization", "host", "origin", "referer"]
        for (name, value) in headers where blocked.contains(name.lowercased()) || (name + value).contains(where: \.isNewline) || name.contains(":") {
            return ""
        }
        return (["ok", address.absoluteString] + headers.sorted { $0.key < $1.key }.map { "\($0.key): \($0.value)" }).joined(separator: "\n")
    }

    // MARK: Making and changing

    /// The services a new live folder can come from, for the page that offers them.
    static func services(_ folder: String) -> String {
        json(packages(folder).map { package in
            ["id": package.manifest.id, "name": package.manifest.name,
             "about": package.manifest.command?.description ?? "", "address": package.manifest.sessionSetting != nil] as [String: Any]
        })
    }

    /// The script that asks the plugin how a new folder looks. `address` is what was typed for its server.
    static func adding(_ id: String, address: String, plugins: String, mark: String) -> String? {
        guard let package = packages(plugins).first(where: { $0.manifest.id == id }) else { return nil }
        let steps = """
        (plugin, input) => {
          const describe = plugin.describe(), address = input.typed ? input.address : describe.setup?.defaultValue ?? "";
          const settings = describe.setup && address ? {[describe.setup.key]: address} : {};
          let signIn = null;
          if (address || !describe.setup) signIn = plugin.signIn({settings, filters: [], state: {}});
          return {describe, address, signIn};
        }
        """
        let typed = address.trimmingCharacters(in: .whitespacesAndNewlines)
        return script(package.script, steps: steps, input: ["typed": !typed.isEmpty,
            "address": LiveFolderPluginConfiguration.normalizedAddress(typed) ?? ""] as [String: Any], mark: mark)
    }

    /// The new folder, first among the space's pinned tabs (or the one it already has), or why there is none.
    static func added(_ id: String, answer json: String, to space: UUID?, in document: SidebarDocument, plugins: String)
        -> (document: SidebarDocument, folder: UUID?, error: String) {
        guard let package = packages(plugins).first(where: { $0.manifest.id == id }), let answer = decode(Answer.self, json),
              let presentation = answer.describe, (try? presentation.validate()) != nil,
              let space = SidebarTabs.space(document, space),
              let pinned = document.items.firstIndex(where: { $0.id == space.pinnedContainerID }) else {
            return (document, nil, "The folder couldn’t be added.")
        }
        note(presentation, for: id)
        var settings: [String: String] = [:]
        var origins = package.manifest.sessionOrigins
        if let setup = presentation.setup {
            guard let address = LiveFolderPluginConfiguration.normalizedAddress(answer.address ?? ""),
                  var origin = URLComponents(string: address) else { return (document, nil, setup.invalidMessage) }
            settings[setup.key] = address
            if package.manifest.sessionSetting != nil {
                origin.path = ""
                guard let text = origin.string, (try? LiveFolderSessionOrigin(text)) != nil else { return (document, nil, setup.invalidMessage) }
                origins.append(text)
            }
        }
        var plugin = LiveFolderPluginConfiguration(id: id, settings: settings,
                                                   filters: presentation.filters.filter(\.enabledByDefault).map(\.id), sessionOrigins: origins)
        answer.signIn?.put(in: &plugin)
        let byID = Dictionary(document.items.map { ($0.id, $0) }, uniquingKeysWith: { first, _ in first })
        func here(_ item: SidebarItem) -> Bool {
            var up = item.parentID
            for _ in 0..<64 {
                guard let id = up else { return false }
                if id == space.pinnedContainerID { return true }
                up = byID[id]?.parentID
            }
            return false
        }
        if let same = document.items.first(where: { $0.liveFolder?.plugin?.id == id && $0.liveFolder?.plugin?.settings == settings && here($0) }) {
            return (document, same.id, "")
        }
        var document = document
        var live = LiveFolderData()
        live.plugin = plugin
        live.source = package.manifest.legacySource.flatMap(LiveFolderSource.init(rawValue:)) ?? .plugin
        if live.source == .gitlab { live.serverURL = settings["server"] }
        var folder = SidebarItem.folder(presentation.folderTitle, parent: space.pinnedContainerID)
        folder.liveFolder = live
        document.items[pinned].children.insert(folder.id, at: 0)
        document.items.append(folder)
        return (document, folder.id, "")
    }

    /// A change from the folder's page: "filter" (its id, on or off), "group" (a repository, listed or not) or "delete".
    static func changing(_ id: UUID, _ key: String, _ value: String, in document: SidebarDocument) -> SidebarDocument? {
        var document = document
        guard let at = document.items.firstIndex(where: { $0.id == id }), var live = document.items[at].liveFolder,
              var plugin = live.plugin else { return nil }
        switch key {
        case "filter":
            guard presentation(plugin.id)?.filters.contains(where: { $0.id == value }) ?? plugin.filters.contains(value) else { return nil }
            if plugin.snapshotFilters == nil { plugin.snapshotFilters = plugin.filters }
            if plugin.filters.contains(value) { plugin.filters.removeAll { $0 == value } } else { plugin.filters.append(value) }
            live.plugin = plugin
        case "group":
            guard groups(document, id).contains(value) else { return nil }
            live.filter.setRepository(value, hidden: !live.filter.isRepositoryHidden(value))
        case "delete":
            let gone = Set([id] + document.items[at].children)
            document.items.removeAll { gone.contains($0.id) }
            for i in document.items.indices { document.items[i].children.removeAll { $0 == id } }
            return document
        default: return nil
        }
        document.items[at].liveFolder = live
        return document
    }

    // MARK: Showing

    /// "Updated just now", as the Mac's menu says it, or why the last refresh failed.
    static func status(_ live: LiveFolderData, now: Date) -> String {
        if let error = live.lastError {
            return live.plugin.flatMap { presentation($0.id)?.statusMessages[error.rawValue] } ?? "Failed to update"
        }
        guard let last = live.lastFetch else { return "Not updated yet" }
        let minutes = Int(now.timeIntervalSince(last) / 60)
        if minutes < 1 { return "Updated just now" }
        if minutes < 60 { return "Updated \(minutes) minute\(minutes == 1 ? "" : "s") ago" }
        let hours = minutes / 60
        if hours < 24 { return "Updated \(hours) hour\(hours == 1 ? "" : "s") ago" }
        return "Updated \(hours / 24) day\(hours / 24 == 1 ? "" : "s") ago"
    }

    /// What the row warns of, "" for nothing.
    static func warning(_ live: LiveFolderData, now: Date) -> String {
        switch live.alert {
        case nil: return ""
        case .failed: return status(live, now: now)
        case .signIn(let help, _), .singleSignOn(let help, _): return help
        }
    }

    /// The space's live folders, a line each: "id<TAB>1 when due a refresh<TAB>warning<TAB>origin,origin".
    static func lines(_ document: SidebarDocument, space: UUID?, now: Date) -> String {
        let ids = SidebarTabs.read(document, space: space).filter(\.live).compactMap(\.id)
        let byID = Dictionary(document.items.map { ($0.id, $0) }, uniquingKeysWith: { first, _ in first })
        return ids.compactMap { id in
            byID[id]?.liveFolder.map { live in
                let words = warning(live, now: now).map { $0.isNewline || $0 == "\t" ? " " : $0 }
                return "\(id.uuidString)\t\(due(live, now: now) ? "1" : "")\t\(String(words))"
            }
        }.joined(separator: "\n")
    }

    /// The folder's page, as JSON.
    static func state(_ document: SidebarDocument, _ id: UUID, now: Date) -> String {
        guard let folder = document.items.first(where: { $0.id == id }), let live = folder.liveFolder, let plugin = live.plugin else { return "" }
        let look = presentation(plugin.id)
        var links: [[String]] = []
        if live.lastError == .notSignedIn, let signIn = plugin.signIn {
            links = [[signIn.title, signIn.url]]
        } else if let snapshot = plugin.snapshot {
            links = snapshot.actions.map { [$0.title, $0.url] }
        }
        return json([
            "title": folder.displayTitle, "detail": plugin.detailLabel ?? "", "status": status(live, now: now),
            "note": live.lastError == nil ? plugin.snapshot?.actionMessage ?? "" : "",
            "empty": folder.children.isEmpty && live.lastError == nil && live.lastFetch != nil ? plugin.emptyText ?? "" : "",
            "links": links,
            "filters": (look?.filters ?? []).map { [$0.id, $0.title, plugin.filters.contains($0.id)] as [Any] },
            "groupsTitle": look?.groups?.title ?? "", "groupsAbout": look?.groups?.description ?? "",
            "groups": look?.groups == nil ? [] : groups(document, id).map { [$0, !live.filter.isRepositoryHidden($0)] as [Any] },
        ] as [String: Any])
    }

    static func now(_ seconds: Int64) -> Date { Date(timeIntervalSince1970: TimeInterval(seconds)) }
}

@_cdecl("argo_core_live_folders")
public func argo_core_live_folders(_ sidebar: UnsafePointer<CChar>?, _ space: UnsafePointer<CChar>?, _ now: Int64) -> UnsafeMutablePointer<CChar> {
    returned(LiveFolders.lines(document(sidebar), space: UUID(uuidString: string(space)), now: LiveFolders.now(now)))
}

/// The bundled services, a JSON array of {"id", "name", "about", "address"}.
@_cdecl("argo_core_live_services")
public func argo_core_live_services(_ plugins: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(LiveFolders.services(string(plugins)))
}

/// The script of a refresh, its context on the first line; "" for none.
@_cdecl("argo_core_live_refresh")
public func argo_core_live_refresh(_ sidebar: UnsafePointer<CChar>?, _ folder: UnsafePointer<CChar>?, _ plugins: UnsafePointer<CChar>?,
                                   _ mark: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    guard let id = UUID(uuidString: string(folder)),
          let run = LiveFolders.refreshing(document(sidebar), id, plugins: string(plugins), mark: string(mark)) else { return returned("") }
    return returned(run.context + "\n" + run.script)
}

/// `ask`: the fetch, {"url", "headers"}; `url` where it goes now (a redirect's address), "" for its own. "" refuses.
@_cdecl("argo_core_live_permits")
public func argo_core_live_permits(_ sidebar: UnsafePointer<CChar>?, _ folder: UnsafePointer<CChar>?, _ ask: UnsafePointer<CChar>?,
                                   _ url: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    struct Ask: Decodable { var url: String; var headers: [String: String]? }
    guard let id = UUID(uuidString: string(folder)), let read = try? JSONDecoder().decode(Ask.self, from: Data(string(ask).utf8)),
          let plugin = document(sidebar).items.first(where: { $0.id == id })?.liveFolder?.plugin else { return returned("") }
    let going = string(url)
    return returned(LiveFolders.permitted(going.isEmpty ? read.url : going, headers: read.headers ?? [:], origins: plugin.sessionOrigins))
}

/// sidebar.json after a refresh's answer; "" when it is out of date.
@_cdecl("argo_core_live_apply")
public func argo_core_live_apply(_ sidebar: UnsafePointer<CChar>?, _ folder: UnsafePointer<CChar>?, _ context: UnsafePointer<CChar>?,
                                 _ answer: UnsafePointer<CChar>?, _ now: Int64) -> UnsafeMutablePointer<CChar> {
    guard let id = UUID(uuidString: string(folder)),
          let applied = LiveFolders.applying(string(answer), to: id, context: string(context), in: document(sidebar), now: LiveFolders.now(now))
    else { return returned("") }
    return encoded(applied)
}

/// sidebar.json without the tabs whose items left; `open`: ids of tabs shown in a window, a line each. "" for no change.
@_cdecl("argo_core_live_expire")
public func argo_core_live_expire(_ sidebar: UnsafePointer<CChar>?, _ space: UnsafePointer<CChar>?, _ open: UnsafePointer<CChar>?, _ now: Int64) -> UnsafeMutablePointer<CChar> {
    let ids = Set(string(open).split(whereSeparator: \.isNewline).compactMap { UUID(uuidString: String($0)) })
    guard let left = LiveFolders.expiring(document(sidebar), space: UUID(uuidString: string(space)), open: ids, now: LiveFolders.now(now)) else { return returned("") }
    return encoded(left)
}

/// The script that asks a service's plugin about a new folder; "" for none.
@_cdecl("argo_core_live_add_script")
public func argo_core_live_add_script(_ plugins: UnsafePointer<CChar>?, _ service: UnsafePointer<CChar>?, _ address: UnsafePointer<CChar>?,
                                      _ mark: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(LiveFolders.adding(string(service), address: string(address), plugins: string(plugins), mark: string(mark)) ?? "")
}

/// "<folder id>\n<sidebar.json>" with the new folder, or "\n<why not>".
@_cdecl("argo_core_live_add")
public func argo_core_live_add(_ sidebar: UnsafePointer<CChar>?, _ space: UnsafePointer<CChar>?, _ plugins: UnsafePointer<CChar>?,
                               _ service: UnsafePointer<CChar>?, _ answer: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let added = LiveFolders.added(string(service), answer: string(answer), to: UUID(uuidString: string(space)), in: document(sidebar),
                                  plugins: string(plugins))
    guard let folder = added.folder, let data = try? Store.encoder.encode(added.document) else { return returned("\n" + added.error) }
    return returned(folder.uuidString + "\n" + String(decoding: data, as: UTF8.self))
}

/// sidebar.json after a change from the folder's page; "" for none.
@_cdecl("argo_core_live_change")
public func argo_core_live_change(_ sidebar: UnsafePointer<CChar>?, _ folder: UnsafePointer<CChar>?, _ key: UnsafePointer<CChar>?,
                                  _ value: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    guard let id = UUID(uuidString: string(folder)),
          let changed = LiveFolders.changing(id, string(key), WindowsBoosts.unhex(string(value)) ?? "", in: document(sidebar)) else { return returned("") }
    return encoded(changed)
}

@_cdecl("argo_core_live_state")
public func argo_core_live_state(_ sidebar: UnsafePointer<CChar>?, _ folder: UnsafePointer<CChar>?, _ now: Int64) -> UnsafeMutablePointer<CChar> {
    guard let id = UUID(uuidString: string(folder)) else { return returned("") }
    return returned(LiveFolders.state(document(sidebar), id, now: LiveFolders.now(now)))
}
