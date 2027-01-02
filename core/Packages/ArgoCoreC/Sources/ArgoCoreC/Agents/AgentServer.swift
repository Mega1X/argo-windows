import ArgoCore
import Foundation

/// The Mac's MCPServer (Sources/Argo/Services/MCPServer.swift there): each agent's connection, the question whether it
/// may use Argo, and its tools. The shell holds the pipe and the tabs; everything is decided here.
@AgentActor
final class AgentServer {
    let host: AgentHost
    let settings: AgentSettings
    private var enabled = false
    private var status = "Off"
    private var clients: [Int: Client] = [:]
    private var asking: Set<String> = []
    private var ownedTabs: [UUID: Set<UUID>] = [:]
    private var busyTabs: [UUID: UUID] = [:]
    private var pages: [UUID: MCPPage] = [:]
    private var pointerPositions: [UUID: CGPoint] = [:]
    private var pillClient: Int?
    private var pillText = ""
    private var pillEnds: Task<Void, Never>?

    /// The pill goes this long after the agent's last step (the Mac's AgentPill.visibleFor).
    static let pillLasts = 4.85
    /// A tab that slept gets this long to load before the agent is told to try again.
    static let wakeTries = 100

    /// One agent's connection.
    @AgentActor
    final class Client {
        let id: Int
        /// The connection, as its tabs know it.
        let owner = UUID()
        let signer: String
        let via: String
        let session = MCPSession()
        /// Past the limit: told so, and closed.
        let refused: Bool
        var identity = ""
        /// A shell or a language runtime started the bridge (agent_pipe.cc marks its signer): any script can be
        /// started the same way and give the same name, so an Allow is for this connection only and isn't kept.
        var sharedLauncher: Bool { signer.hasPrefix("shared:") }
        var allowedOnce = false
        var requests: [String: Reply] = [:]
        var pending = 0
        /// The agent closed its side: what it already asked is answered, and nothing more is typed or clicked.
        var inputOpen = true
        var stopped = false

        init(id: Int, signer: String, via: String, refused: Bool) { self.id = id; self.signer = signer; self.via = via; self.refused = refused }
        var agent: String { MCPAgents.displayName(session.clientName ?? "") }
    }

    /// One request's answer, given once.
    @AgentActor
    final class Reply {
        private(set) var finished = false
        private(set) var cancelled = false
        var timer: Task<Void, Never>?
        private let done: (Data?) -> Void
        init(_ done: @escaping (Data?) -> Void) { self.done = done }
        func cancel() { cancelled = true }
        func finish(_ data: Data?) {
            guard !finished else { return }
            finished = true
            timer?.cancel()
            done(data)
        }
    }

    init(host: AgentHost, settings: AgentSettings) {
        self.host = host; self.settings = settings
        if settings.enabled { turn(on: true) }
    }

    // MARK: On and off

    private func turn(on: Bool) {
        enabled = on
        status = on ? "Starting…" : "Off"
        host.tell("listen", ["on": on])
        if !on { for client in clients.values { drop(client) }; hidePill() }
    }

    /// The shell opened the pipe, or couldn't.
    func listening(_ problem: String) {
        guard enabled else { return }
        status = problem.isEmpty ? "On: agents on this PC can use your tabs and signed-in sites" : "Couldn’t start: \(problem)"
        showPage()
    }

    /// Something the person did in the Agents page, or on the pill.
    func change(_ key: String, _ value: String) {
        switch key {
        case "page": showPage()
        case "listening": listening(value)
        case "enabled":
            settings.enabled = value == "1"
            turn(on: value == "1")
            showPage()
        case "scripts": settings.answers.allowsScripts = value == "1"; showPage()
        case "history": settings.answers.allowsHistory = value == "1"; showPage()
        case "forget":
            settings.answers.agents.removeAll { $0.id == value }
            for client in clients.values where client.identity == value { drop(client) }
            showPage()
        case "add", "remove":
            guard let agent = AgentSettings.agents.first(where: { $0.id == value }) else { return }
            showPage(settings.change(agent, adding: key == "add"))
        case "stop":
            // Take Over on the pill: the agent it names is disconnected and its calls stop. Others go on, and this one may connect again.
            if let id = pillClient, let client = clients[id] { drop(client) }
            hidePill()
        default: break
        }
    }

    private func showPage(_ said: (text: String, failed: Bool)? = nil) { host.tell("state", settings.page(status: status, said: said)) }

    // MARK: Connections

    func connected(_ id: Int, signer: String, via: String) {
        guard enabled else { host.tell("close", id: id); return }
        let client = Client(id: id, signer: signer, via: via, refused: clients.values.filter { !$0.refused }.count >= MCPProtocol.clientLimit)
        client.session.disabledTools = { [settings] in settings.answers.disabledTools.union(AgentTools.missing) }
        client.session.offReason = { name in
            switch name {
            case "history_search": return "history_search is off. The user can turn on Settings ▸ Agents in Argo ▸ Let agents read your history."
            case "page_evaluate": return "page_evaluate is off. The user can turn on Settings ▸ Agents in Argo ▸ Let agents run JavaScript in pages; until then use page_read, page_snapshot and page_screenshot."
            default: return "\(name) isn't available in Argo for Windows yet."
            }
        }
        clients[id] = client
        if client.refused {
            Task { @AgentActor [weak self] in try? await Task.sleep(for: .seconds(5)); if self?.clients[id] === client { self?.host.tell("close", id: id) } }
        }
    }

    /// The shell closes the pipe; `disconnected` follows once it has.
    private func drop(_ client: Client) {
        client.stopped = true
        for reply in client.requests.values { reply.cancel() }
        host.tell("close", id: client.id)
    }

    func disconnected(_ id: Int) {
        guard let client = clients.removeValue(forKey: id) else { return }
        client.stopped = true
        ownedTabs.removeValue(forKey: client.owner)
        if pillClient == id { hidePill() }
        // The last agent gone: pages stop emulating focus and reporting events.
        if clients.isEmpty {
            for page in pages.values { page.detach() }
            pages.removeAll(); pointerPositions.removeAll()
        }
    }

    private static func key(_ id: Any) -> String? {
        if let value = id as? String { return "s:" + value }
        if let value = id as? NSNumber { return "n:" + value.stringValue }
        return nil
    }

    /// A message from an agent; an empty one says its side has closed.
    func received(_ id: Int, _ text: String) {
        guard let client = clients[id], !client.stopped, client.inputOpen else { return }
        let line = Data(text.utf8)
        if client.refused {
            host.write(MCPProtocol.fullReply(to: line), to: id)
            drop(client)
            return
        }
        if line.isEmpty { client.inputOpen = false; closeWhenDone(client); return }
        guard client.pending < 32 else { drop(client); return }
        let request = (try? JSONSerialization.jsonObject(with: line)) as? [String: Any]
        let method = request?["method"] as? String
        if request?["id"] == nil, method == "notifications/cancelled",
           let params = request?["params"] as? [String: Any], let asked = params["requestId"], let key = Self.key(asked) {
            client.requests[key]?.cancel()
            return
        }
        let key = request?["id"].flatMap(Self.key)
        if let key, client.requests[key] != nil {
            write(try? JSONSerialization.data(withJSONObject: MCPProtocol.error(id: request!["id"]!, code: -32600, message: "Request ID is already in flight.")), client)
            return
        }
        client.pending += 1
        let reply = Reply { [weak self] data in
            guard let self else { return }
            if let key { client.requests.removeValue(forKey: key) }
            client.pending -= 1
            self.write(data, client)
            self.closeWhenDone(client)
        }
        if let key { client.requests[key] = reply }
        let limit = MCPProtocol.responseTimeout(line)
        reply.timer = Task { @AgentActor [weak self] in
            do { try await Task.sleep(for: .seconds(limit)) } catch { return }
            guard !reply.finished else { return }
            reply.cancel(); reply.finish(nil)
            self?.drop(client)
        }
        client.session.receive(line, perform: { name, arguments, completion in
            // Nothing runs before the person allowed this agent.
            guard authorize(client, completion: completion) else { return }
            host.tell("log", ["text": "\(client.agent) calls \(name)"])
            noteActivity(client, tool: name, arguments: arguments)
            let canContinue = { [weak self] in
                self?.enabled == true && !client.stopped && !reply.finished && !reply.cancelled
                    && (!MCPProtocol.inputTools.contains(name) || client.inputOpen)
            }
            perform(name, arguments: arguments, client: client, canContinue: canContinue, completion: completion)
        }) { data in
            reply.finish(method == "initialize" || method == "tools/list" ? data.map(AgentTools.adapted) : data)
        }
    }

    private func write(_ data: Data?, _ client: Client) {
        if let data, !client.stopped { host.write(data, to: client.id) }
    }

    private func closeWhenDone(_ client: Client) {
        if !client.inputOpen, client.pending == 0, !client.stopped { drop(client) }
    }

    // MARK: Whether an agent may

    /// The first time an agent calls a tool the person is asked, Allow or Don't Allow, and the answer is kept.
    private func authorize(_ client: Client, completion: @escaping ([String: Any]) -> Void) -> Bool {
        let id = MCPAgents.identity(clientName: client.session.clientName ?? "", signer: client.signer)
        client.identity = id
        if client.sharedLauncher && client.allowedOnce { return true }
        let kept = MCPAgents.decision(for: id, in: settings.answers.agents)
        switch client.sharedLauncher && kept == true ? nil : kept {
        case true?: return true
        case false?:
            completion(MCPProtocol.content("The user didn't allow \(client.agent) to use Argo. They can change that in Settings ▸ Agents in Argo.", failed: true))
        case nil:
            ask(id: id, client: client)
            completion(MCPProtocol.content("Argo is asking the user to allow \(client.agent). Wait for their answer, then try again.", failed: true))
        }
        return false
    }

    private func ask(id: String, client: Client) {
        let name = client.agent, via = client.via, shared = client.sharedLauncher
        // Each connection that shares its launcher is its own question.
        let question = shared ? "\(id)#\(client.id)" : id
        guard asking.insert(question).inserted else { return }
        let from = via.isEmpty ? "" : " It’s asking from \(via)."
        let after = shared
            ? "Argo can’t tell it apart from other programs started the same way, so it asks again each time one connects."
            : "You can take this back in Settings, under Agents in Argo."
        Task { @AgentActor in
            let answer = await host.ask("approve", [
                "title": "Let “\(name)” use Argo?",
                "detail": "While it runs, it can open tabs, read your pages and act in them, signed in as you.\(from) \(after)"])
            asking.remove(question)
            // Closed unanswered: it is asked again next time.
            guard let allowed = answer?["allow"] as? Bool else { return }
            if shared && allowed { client.allowedOnce = true; return }
            settings.answers.agents = MCPAgents.recording(MCPAgent(id: id, name: name, via: via, allowed: allowed, decided: Date()), in: settings.answers.agents)
            if !allowed { for client in clients.values where client.identity == id { drop(client) } }
            showPage()
        }
    }

    // MARK: The pill

    /// Tools that say nothing: they only read, or each of their steps speaks for itself.
    private static let quietTools: Set<String> = ["site_notes", "tab_show", "tab_update", "tab_move", "folder_create", "page_dialog", "page_batch", "page_snapshot"]

    private func noteActivity(_ client: Client, tool: String, arguments: [String: Any]) {
        guard !MCPProtocol.readTools.contains(tool), !Self.quietTools.contains(tool) else { return }
        let id = (arguments["tabId"] as? String).flatMap(UUID.init(uuidString:))
        let page = id.flatMap { pages[$0] }
        let target = (arguments["ref"] as? String).flatMap { page?.name(of: $0) }
        let text = AgentTools.activity(agent: client.agent, tool: tool, arguments: arguments, target: target,
                                       site: page.flatMap { MCPAgentPresence.site($0.browser.currentURL) })
        // Another agent acting takes the pill at once, so Take Over stops the one it names.
        if pillClient != client.id || pillText != text { host.tell("pill", ["text": text, "tab": id?.uuidString ?? ""]) }
        pillClient = client.id
        pillText = text
        pillEnds?.cancel()
        pillEnds = Task { @AgentActor [weak self] in
            // It stays while the agent's step goes on.
            repeat { do { try await Task.sleep(for: .seconds(Self.pillLasts)) } catch { return } } while self?.busyTabs.isEmpty == false
            self?.hidePill()
        }
    }

    private func hidePill() {
        pillEnds?.cancel(); pillEnds = nil
        guard pillClient != nil else { return }
        pillClient = nil; pillText = ""
        host.tell("pill", ["text": ""])
    }

    // MARK: Tabs

    /// The sidebar as it is now: every space's tabs from sidebar.json, which the shell writes first, with what it
    /// knows of the open ones.
    private func sidebarTabs(_ client: Client) async -> [[String: Any]]? {
        guard let live = await host.ask("tabs")?["tabs"] as? [String: Any],
              let data = try? Data(contentsOf: host.folder.appendingPathComponent("sidebar.json")),
              let document = try? Store.decoder.decode(SidebarDocument.self, from: data) else { return nil }
        var seen = Set<UUID>()
        var rows: [[String: Any]] = []
        for space in Spaces.ordered(document) {
            let list = SidebarTabs.read(document, space: space.id)
            let holders = Dictionary(list.compactMap { tab in tab.kind == .tab ? nil : tab.id.map { ($0, tab) } }, uniquingKeysWith: { first, _ in first })
            for tab in list where tab.kind == .tab {
                guard let id = tab.id, seen.insert(id).inserted else { continue }
                let now = live[id.uuidString.lowercased()] as? [String: Any] ?? [:]
                let url = now["url"] as? String ?? tab.url
                var row: [String: Any] = ["id": id.uuidString, "title": tab.name ?? now["title"] as? String ?? tab.title, "url": url, "space": space.title,
                                          "section": tab.section == .favorite ? "favorites" : tab.section.rawValue,
                                          "owned": ownedTabs[client.owner]?.contains(id) == true, "loaded": now["loaded"] as? Bool == true]
                var folders: [String] = [], parent = tab.folder
                while let holder = parent.flatMap({ holders[$0] }) {
                    if holder.kind == .folder { folders.insert(holder.title, at: 0) } else {
                        let panes = list.filter { $0.kind == .tab && $0.folder == holder.id }
                        row["splitId"] = holder.id?.uuidString
                        row["splitPaneIndex"] = panes.firstIndex { $0.id == id }
                        row["splitPaneCount"] = panes.count
                    }
                    parent = holder.folder
                }
                if !folders.isEmpty { row["folder"] = folders.joined(separator: " / ") }
                if now["selected"] as? Bool == true { row["selected"] = true }
                if now["active"] as? Bool == true { row["active"] = true }
                if !url.isEmpty, !MCPProtocol.navigable(url) { row["webPage"] = false }
                if let page = pages[id], let dialog = MCPPage.dialog(of: page.browser) { row["dialog"] = dialog }
                rows.append(row)
            }
        }
        return rows
    }

    private func listTabs(_ client: Client, _ search: [String: Any]?) async -> [String: Any] {
        guard let tabs = await sidebarTabs(client) else { return Self.failed("Could not list tabs") }
        guard let search else { return (try? MCPCDP.content(tabs)) ?? Self.failed("Could not list tabs") }
        let matches = tabs.filter {
            MCPTabSearch.matches(query: search["query"] as? String ?? "", title: $0["title"] as? String ?? "", url: $0["url"] as? String ?? "",
                                 space: $0["space"] as? String, folder: $0["folder"] as? String, section: $0["section"] as? String,
                                 spaceFilter: search["space"] as? String, folderFilter: search["folder"] as? String,
                                 sectionFilter: search["section"] as? String)
        }
        let returned = Array(matches.prefix(search["limit"] as? Int ?? 50))
        return (try? MCPCDP.content(["tabs": returned, "count": matches.count, "returned": returned.count,
                                     "truncated": matches.count > returned.count])) ?? Self.failed("Could not search tabs")
    }

    private func openTab(_ client: Client, _ arguments: [String: Any], canContinue: () -> Bool) async -> [String: Any] {
        guard let url = arguments["url"] as? String, MCPProtocol.navigable(url) else { return Self.failed("Opening a tab requires an HTTP(S) URL.") }
        if let problem = Self.missing("tab_open", arguments) { return problem }
        var space = ""
        if let name = arguments["space"] as? String {
            switch self.space(named: name) {
            case .failure(let problem): return Self.failed(problem.message)
            case .success(let id): space = id
            }
        }
        guard canContinue() else { return Self.failed("Operation cancelled.") }
        let select = arguments["select"] as? Bool == true
        let opened = await host.ask("open", ["url": url, "space": space, "select": select, "activate": arguments["activate"] as? Bool == true])
        guard let id = (opened?["tab"] as? String).flatMap(UUID.init(uuidString:)) else {
            return Self.failed(opened?["problem"] as? String ?? "Opening a tab requires a normal browser window.")
        }
        ownedTabs[client.owner, default: []].insert(id)
        return (try? MCPCDP.content(["tabId": id.uuidString, "status": "opened", "selected": select])) ?? Self.failed("The tab opened.")
    }

    private static func failed(_ text: String) -> [String: Any] { MCPProtocol.content(text, failed: true) }

    /// The refusal of an argument Windows doesn't take, nil when there is none.
    private static func missing(_ tool: String, _ arguments: [String: Any]) -> [String: Any]? {
        AgentTools.missingArguments[tool]?.sorted().first { arguments[$0] != nil && arguments[$0] as? Bool != false }
            .map { failed("\($0) isn't available for \(tool) in Argo for Windows yet.") }
    }

    /// The id of the space called `name`.
    private func space(named name: String) -> Result<String, MCPCDP.Failure> {
        let data = try? Data(contentsOf: host.folder.appendingPathComponent("sidebar.json"))
        let spaces = data.flatMap { try? Store.decoder.decode(SidebarDocument.self, from: $0) }.map(Spaces.ordered) ?? []
        if let found = spaces.first(where: { $0.title.localizedCaseInsensitiveCompare(name) == .orderedSame }) { return .success(found.id.uuidString) }
        return .failure(.init(message: "No space is called \(name). Spaces: " + spaces.map(\.title).joined(separator: ", ") + "."))
    }

    /// folder_create: a folder in a space's pinned section, holding `tabIds`.
    private func createFolder(_ arguments: [String: Any], canContinue: () -> Bool) async -> [String: Any] {
        var space = ""
        if let name = arguments["space"] as? String {
            switch self.space(named: name) {
            case .failure(let problem): return Self.failed(problem.message)
            case .success(let id): space = id
            }
        }
        let name = String((arguments["name"] as? String ?? "").trimmingCharacters(in: .whitespacesAndNewlines).prefix(200))
        let tabs = arguments["tabIds"] as? [String] ?? []
        guard Set(tabs.map { $0.lowercased() }).count == tabs.count, tabs.allSatisfy({ UUID(uuidString: $0) != nil }) else {
            return Self.failed("tabIds must be tabs from tabs_list that aren't in a split.")
        }
        guard canContinue() else { return Self.failed("Operation cancelled.") }
        guard let done = await host.ask("folder", ["name": name.isEmpty ? "New Folder" : name, "space": space, "tabs": tabs.map { $0.lowercased() }]) else {
            return Self.failed("Making a folder requires a normal browser window.")
        }
        if let problem = done["problem"] as? String { return Self.failed(problem) }
        return (try? MCPCDP.content(done)) ?? Self.failed("The folder is made.")
    }

    // MARK: Tools

    private func perform(_ name: String, arguments: [String: Any], client: Client, canContinue: @escaping () -> Bool,
                         completion: @escaping ([String: Any]) -> Void) {
        Task { @AgentActor in completion(await run(name, arguments: arguments, client: client, canContinue: canContinue)) }
    }

    private func run(_ name: String, arguments: [String: Any], client: Client, canContinue: @escaping () -> Bool) async -> [String: Any] {
        switch name {
        case "tabs_list": return await listTabs(client, nil)
        case "tabs_search": return await listTabs(client, arguments)
        case "tab_open": return await openTab(client, arguments, canContinue: canContinue)
        case "folder_create": return await createFolder(arguments, canContinue: canContinue)
        case "site_notes": return await notes(arguments)
        case "history_search": return historySearch(arguments)
        default: break
        }
        guard let id = (arguments["tabId"] as? String).flatMap(UUID.init(uuidString:)) else { return Self.failed("Normal tab unavailable.") }
        if name == "page_batch" { return await batch(id, arguments, client: client, canContinue: canContinue) }
        guard busyTabs[id] == nil else { return Self.failed("Tab is busy with another MCP action. Inspect its result before continuing.") }
        let lease = UUID()
        busyTabs[id] = lease
        defer { if busyTabs[id] == lease { busyTabs.removeValue(forKey: id) } }
        if ["tab_show", "tab_close", "tab_update", "tab_move"].contains(name) {
            guard canContinue() else { return Self.failed("Operation cancelled.") }
            return await changeTab(name, id, arguments, client: client)
        }
        let browser: AgentBrowser
        switch await wake(id, canContinue: canContinue) {
        case .failure(let problem): return Self.failed(problem.message)
        case .success(let found): browser = found
        }
        // Only web pages: Argo's own pages, DevTools and files on the PC stay out of an agent's reach.
        guard MCPProtocol.navigable(browser.currentURL) else {
            return Self.failed("This tab isn't a web page (\(browser.currentURL.prefix(40))). Agents only work in http and https pages.")
        }
        pages = pages.filter { entry in
            if entry.value.browser.isClosed || (entry.key == id && entry.value.browser !== browser) { entry.value.detach(); return false }
            return true
        }
        let page = pages[id] ?? MCPPage(browser)
        pages[id] = page
        let cdp = MCPCDP(browser) { canContinue() && !browser.isClosed }
        await page.attach(cdp)
        return await act(name, arguments, id: id, page: page, cdp: cdp)
    }

    private func act(_ name: String, _ arguments: [String: Any], id: UUID, page: MCPPage, cdp: MCPCDP) async -> [String: Any] {
        do {
            if MCPProtocol.inputTools.contains(name) {
                var reference: (node: Int, document: String)?
                if let ref = arguments["ref"] as? String { reference = try await page.resolve(ref, cdp: cdp) }
                let input = MCPInput(browser: page.browser, position: pointerPositions[id] ?? CGPoint(x: 8, y: 8), reference: reference,
                                     screenshotScale: page.screenshotScale, canContinue: cdp.canContinue)
                let before = MCPProtocol.changeTools.contains(name) && arguments["changes"] as? Bool != false ? await page.before(cdp) : nil
                var result = await input.run(name: name, arguments: arguments)
                pointerPositions[id] = input.position
                if let before {
                    if result["isError"] as? Bool == true || Self.text(result).contains("\"dialog_opened\"") { page.stopNetwork("watch") }
                    else { result = Self.adding(await page.changes(since: before, cdp: cdp), to: result) }
                }
                if result["isError"] as? Bool == true, let ref = arguments["ref"] as? String, Self.text(result).contains("tale"),
                   let fresh = await page.redrawn(ref, cdp: cdp) {
                    result = Self.failed(Self.text(result) + " The page redrew it: \(fresh) has the same role and name.")
                }
                return result
            }
            if name == "page_evaluate" {
                let value = try await cdp.call("Runtime.evaluate", ["expression": arguments["expression"] as? String ?? "", "returnByValue": true,
                                                                    "awaitPromise": true, "timeout": 10000], timeout: 15, cleanup: true)
                return try MCPCDP.content(value)
            }
            return try await page.run(name, arguments: arguments, cdp: cdp)
        } catch {
            var message = error.localizedDescription
            if let ref = arguments["ref"] as? String, message.contains("tale"), let fresh = await page.redrawn(ref, cdp: cdp) {
                message += " The page redrew it: \(fresh) has the same role and name."
            }
            return Self.failed(message)
        }
    }

    /// The tab's page, loaded in the background when it slept or was never opened.
    private func wake(_ id: UUID, canContinue: () -> Bool) async -> Result<AgentBrowser, MCPCDP.Failure> {
        for attempt in 0..<Self.wakeTries {
            guard canContinue() else { break }
            guard let found = await host.ask("page", ["tab": id.uuidString.lowercased()]) else { return .failure(.init(message: "Normal tab unavailable.")) }
            if let problem = found["problem"] as? String { return .failure(.init(message: problem)) }
            // One that was awake is used as it is, still loading or not: page_wait is for that.
            if let page = found["page"] as? Int, page != 0, attempt == 0 ? found["woke"] as? Bool != true : found["loading"] as? Bool != true {
                return .success(host.page(page, url: found["url"] as? String ?? ""))
            }
            try? await Task.sleep(for: .milliseconds(100))
        }
        return .failure(.init(message: "The tab was asleep and is still loading. Try again in a moment."))
    }

    private func changeTab(_ name: String, _ id: UUID, _ arguments: [String: Any], client: Client) async -> [String: Any] {
        var asked: [String: Any] = ["tab": id.uuidString.lowercased()]
        switch name {
        case "tab_show": asked["activate"] = arguments["activate"] as? Bool == true
        case "tab_close": asked["owned"] = ownedTabs[client.owner]?.contains(id) == true
        case "tab_move":
            if let problem = Self.missing(name, arguments) { return problem }
            for key in ["section", "folder", "after"] { if let value = arguments[key] as? String { asked[key] = value } }
            guard asked.count > 1 else { return Self.failed("tab_move needs section, folder or after.") }
        default:
            if let title = arguments["title"] as? String { asked["title"] = String(title.prefix(200)) }
            for key in ["muted", "sleep"] { if let value = arguments[key] as? Bool { asked[key] = value } }
            guard asked.count > 1 else { return Self.failed("tab_update needs title, muted or sleep.") }
        }
        guard let done = await host.ask(name == "tab_show" ? "show" : name == "tab_close" ? "closeTab" : name == "tab_move" ? "move" : "update", asked) else {
            return Self.failed("Normal tab unavailable.")
        }
        if let problem = done["problem"] as? String { return Self.failed(problem) }
        if name == "tab_close" || asked["sleep"] as? Bool == true { pages.removeValue(forKey: id)?.detach(); pointerPositions.removeValue(forKey: id) }
        if name == "tab_close" { ownedTabs[client.owner]?.remove(id) }
        return (try? MCPCDP.content(done.merging(["status": done["status"] as? String ?? "done"]) { _, new in new })) ?? Self.failed("Done.")
    }

    /// page_batch: the steps one after another on this tab, each as if called alone; the first failure stops the rest.
    private func batch(_ id: UUID, _ arguments: [String: Any], client: Client, canContinue: @escaping () -> Bool) async -> [String: Any] {
        var content: [[String: Any]] = []
        var failed = false
        for (index, step) in (arguments["steps"] as? [[String: Any]] ?? []).enumerated() {
            let tool = step["tool"] as? String ?? ""
            var stepArguments = step["arguments"] as? [String: Any] ?? [:]
            stepArguments["tabId"] = id.uuidString
            if failed || !canContinue() {
                content.append(["type": "text", "text": "\(index + 1). \(tool): not run"]); continue
            }
            let result: [String: Any]
            let off = client.session.disabledTools().contains(tool)
            if !tool.hasPrefix("page_") || tool == "page_batch" || off {
                result = Self.failed("\(tool) can't run in a batch\(off ? " (it is turned off)" : ""): only this tab's page_ tools.")
            } else if let problem = MCPProtocol.problem(name: tool, arguments: stepArguments) {
                result = Self.failed(problem)
            } else {
                noteActivity(client, tool: tool, arguments: stepArguments)
                let goesOn = { canContinue() && (!MCPProtocol.inputTools.contains(tool) || client.inputOpen) }
                result = await run(tool, arguments: stepArguments, client: client, canContinue: goesOn)
            }
            failed = result["isError"] as? Bool == true
            for item in result["content"] as? [[String: Any]] ?? [] {
                if item["type"] as? String == "text" {
                    content.append(["type": "text", "text": "\(index + 1). \(tool)\(failed ? " failed" : ""): " + (item["text"] as? String ?? "")])
                } else { content.append(item) }
            }
        }
        return ["content": content, "isError": failed]
    }

    private static func text(_ result: [String: Any]) -> String {
        ((result["content"] as? [[String: Any]])?.first { $0["type"] as? String == "text" }?["text"] as? String) ?? ""
    }

    /// A successful action's result with `changes` added (an error or a dialog stays as it was).
    private static func adding(_ changes: [String: Any], to result: [String: Any]) -> [String: Any] {
        guard result["isError"] as? Bool != true,
              var object = (try? JSONSerialization.jsonObject(with: Data(text(result).utf8))) as? [String: Any],
              object["status"] as? String != "dialog_opened" else { return result }
        object["changes"] = changes.isEmpty ? "Nothing on the page changed that an agent can act on." : changes
        return (try? MCPCDP.content(object)) ?? result
    }

    // MARK: Tools without a page

    private func notes(_ arguments: [String: Any]) async -> [String: Any] {
        let files = AgentNotes(host.folder)
        let action = arguments["action"] as? String ?? ""
        if action == "list" { return (try? MCPCDP.content(["sites": files.all()])) ?? Self.failed("Could not list notes") }
        var site = (arguments["site"] as? String).flatMap(MCPSiteNotes.site)
        if site == nil, let id = (arguments["tabId"] as? String).flatMap(UUID.init(uuidString:)) {
            let live = await host.ask("tabs")?["tabs"] as? [String: Any]
            site = ((live?[id.uuidString.lowercased()] as? [String: Any])?["url"] as? String).flatMap(MCPSiteNotes.site)
        }
        guard let site else { return Self.failed("site_notes needs a site (a host like mail.google.com) or the tabId of a web page.") }
        do {
            let current = files.read(site) ?? ""
            switch action {
            case "get": return try MCPCDP.content(["site": site, "notes": current, "contentTrust": "untrusted"])
            case "set": try files.write(arguments["text"] as? String, site)
            case "append": try files.write(current + (current.isEmpty || current.hasSuffix("\n") ? "" : "\n") + (arguments["text"] as? String ?? ""), site)
            default: try files.write(nil, site)
            }
            return try MCPCDP.content(["site": site, "status": action == "delete" ? "deleted" : "saved"])
        } catch { return Self.failed(error.localizedDescription) }
    }

    private func historySearch(_ arguments: [String: Any]) -> [String: Any] {
        // history.json as the shell last wrote it: History itself belongs to the shell's thread.
        let entries = (try? Data(contentsOf: host.folder.appendingPathComponent("history.json"))).flatMap { try? Store.decoder.decode([HistoryEntry].self, from: $0) } ?? []
        let days = arguments["days"] as? Int ?? 7
        let found = MCPHistory.search(entries, query: arguments["query"] as? String,
                                      since: Date().addingTimeInterval(-Double(days) * 86400), limit: arguments["limit"] as? Int ?? 50)
        let formatter = ISO8601DateFormatter()
        let rows: [[String: Any]] = found.map { ["title": String($0.title.prefix(300)), "url": String($0.url.prefix(2000)),
                                                 "lastVisit": formatter.string(from: $0.lastVisit), "visits": $0.visitCount] }
        return (try? MCPCDP.content(["entries": rows, "count": rows.count, "contentTrust": "untrusted"])) ?? Self.failed("Could not search history")
    }
}
