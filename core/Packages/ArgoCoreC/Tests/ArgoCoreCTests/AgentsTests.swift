import ArgoCore
import Foundation
import Testing
@testable import ArgoCoreC

/// Agents in Argo: a connection from the first line to its tools, with the test in the shell's place.
@Suite struct AgentsTests {
    /// What the server told the shell, and the answers the shell would give.
    @AgentActor final class Shell {
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent("argo-agents-" + UUID().uuidString, isDirectory: true)
        let home: URL
        // Only ever used on the server's actor, which is also who calls `heard`.
        nonisolated(unsafe) private(set) var said: [(op: String, id: Int64, json: String)] = []
        nonisolated(unsafe) var answers: [String: (([String: Any]) -> [String: Any]?)] = [:]
        private(set) var server: AgentServer!
        var settings: AgentSettings { server.settings }

        init(enabled: Bool = true) throws {
            home = folder.appendingPathComponent("home", isDirectory: true)
            try FileManager.default.createDirectory(at: home, withIntermediateDirectories: true)
            let settings = AgentSettings(folder: folder, command: #"C:\Argo\argo-mcp.exe"#, pipe: "argo-mcp-1", home: home)
            if enabled { settings.enabled = true }
            let host = AgentHost(folder: folder, command: "", pipe: "") { [weak self] op, id, json in self?.heard(op, id, json) }
            server = AgentServer(host: host, settings: settings)
        }

        private nonisolated func heard(_ op: String, _ id: Int64, _ json: String) {
            said.append((op, id, json))
            guard let answer = answers[op] else { return }
            let given = answer(AgentHost.object(json))
            Task { @AgentActor in server.host.answer(id, ok: given != nil, json: given.map(AgentHost.text) ?? "{}") }
        }

        func ops(_ op: String) -> [[String: Any]] { said.filter { $0.op == op }.map { AgentHost.object($0.json) } }

        /// The answer to the request with this id, once it has come.
        func reply(_ id: Int, to client: Int = 1) async throws -> [String: Any] {
            for _ in 0..<500 {
                if let line = said.first(where: { $0.op == "line" && $0.id == Int64(client) && AgentHost.object($0.json)["id"] as? Int == id }) {
                    return AgentHost.object(line.json)
                }
                try await Task.sleep(for: .milliseconds(10))
            }
            throw MCPCDP.Failure(message: "no reply to \(id)")
        }

        func until(_ what: @AgentActor () -> Bool) async throws {
            for _ in 0..<500 { if what() { return }; try await Task.sleep(for: .milliseconds(10)) }
            throw MCPCDP.Failure(message: "waited too long")
        }

        func connect(_ client: Int = 1, name: String = "claude-code", signer: String = "path:C:\\claude.exe") async throws {
            server.connected(client, signer: signer, via: "Windows Terminal")
            server.received(client, #"{"jsonrpc":"2.0","id":0,"method":"initialize","params":{"protocolVersion":"2025-06-18","capabilities":{},"clientInfo":{"name":"\#(name)","version":"1"}}}"#)
            _ = try await reply(0, to: client)
            server.received(client, #"{"jsonrpc":"2.0","method":"notifications/initialized"}"#)
        }

        func call(_ id: Int, _ tool: String, _ arguments: [String: Any] = [:], client: Int = 1) async throws -> (text: String, failed: Bool) {
            server.received(client, AgentHost.text(["jsonrpc": "2.0", "id": id, "method": "tools/call", "params": ["name": tool, "arguments": arguments]]))
            let result = try await reply(id, to: client)["result"] as? [String: Any]
            let content = result?["content"] as? [[String: Any]] ?? []
            return (content.compactMap { $0["text"] as? String }.joined(separator: "\n"), result?["isError"] as? Bool == true)
        }

        func allow() async throws {
            answers["approve"] = { _ in ["allow": true] }
            #expect(try await call(90, "tabs_list").failed)
            try await until { !settings.answers.agents.isEmpty }
        }

        func writeSidebar() throws -> (pinned: UUID, today: UUID) {
            var document = SidebarDocument.fresh()
            let folder = UUID(), space = document.spaces[0].id
            document = SidebarTabs.write([.folder(.pinned, id: folder, name: "Papers"),
                               .init(section: .pinned, id: nil, url: "https://docs.example/", title: "Docs", folder: folder),
                               .init(section: .today, id: nil, url: "https://example.com/", title: "Example")], into: document, space: space)
            try Store.encoder.encode(document).write(to: self.folder.appendingPathComponent("sidebar.json"))
            // A tab the file didn't hold gets its id as it is written.
            let tabs = SidebarTabs.read(document, space: space).filter { $0.kind == .tab }
            return (try #require(tabs.first?.id), try #require(tabs.last?.id))
        }
    }

    @AgentActor @Test func offUntilTurnedOn() async throws {
        let shell = try Shell(enabled: false)
        #expect(shell.ops("listen").isEmpty)
        shell.server.connected(1, signer: "", via: "")
        #expect(shell.said.last?.op == "close")
        shell.server.change("enabled", "1")
        #expect(shell.ops("listen").last?["on"] as? Bool == true && shell.settings.enabled)
        shell.server.change("enabled", "0")
        #expect(shell.ops("listen").last?["on"] as? Bool == false && !shell.settings.enabled)
    }

    @AgentActor @Test func theToolsAreWindows() async throws {
        let shell = try Shell()
        try await shell.connect()
        shell.server.received(1, #"{"jsonrpc":"2.0","id":2,"method":"tools/list"}"#)
        let reply = try await shell.reply(2)
        let tools = (reply["result"] as? [String: Any])?["tools"] as? [[String: Any]] ?? []
        let names = Set(tools.compactMap { $0["name"] as? String })
        #expect(names.contains("page_click") && names.contains("tabs_list") && names.count == MCPProtocol.tools.count - AgentTools.missing.count - 2)
        #expect(names.isDisjoint(with: AgentTools.missing.union(["page_evaluate", "history_search"])))
        let text = AgentHost.text(reply) + AgentHost.text(try await shell.reply(0))
        for mac in ["⌘", "⌥", "windowless", "splitWith", "Settings ▸ Advanced"] { #expect(!text.contains(mac), "\(mac)") }
        // Turned on, it is there; and a tool Windows lacks says so.
        shell.server.change("scripts", "1")
        shell.server.received(1, #"{"jsonrpc":"2.0","id":3,"method":"tools/list"}"#)
        #expect(AgentHost.text(try await shell.reply(3)).contains("page_evaluate"))
        #expect(try await shell.call(4, "page_upload").text == "page_upload isn't available in Argo for Windows yet.")
    }

    @AgentActor @Test func thePersonIsAskedOnceAndTheAnswerKept() async throws {
        let shell = try Shell()
        try await shell.connect()
        #expect(try await shell.call(1, "tabs_list").text.hasPrefix("Argo is asking the user to allow Claude Code."))
        #expect(try await shell.call(2, "tabs_list").failed)
        try await shell.until { !shell.ops("approve").isEmpty }
        #expect(shell.ops("approve").count == 1 && shell.ops("tabs").isEmpty)
        let asked = shell.ops("approve")[0]
        #expect(asked["title"] as? String == "Let “Claude Code” use Argo?")
        #expect((asked["detail"] as? String)?.contains("Windows Terminal") == true)
        let id = try #require(shell.said.first { $0.op == "approve" }?.id)
        shell.server.host.answer(id, ok: true, json: #"{"allow":false}"#)
        try await shell.until { shell.settings.answers.agents.first?.allowed == false }
        // Refused: its connection closes, and the next one is told without another question.
        #expect(shell.said.contains { $0.op == "close" && $0.id == 1 })
        shell.server.disconnected(1)
        try await shell.connect(2)
        #expect(try await shell.call(3, "tabs_list", client: 2).text.hasPrefix("The user didn't allow Claude Code"))
        #expect(shell.ops("approve").count == 1)
        // Forgotten: the open connection closes and it is asked about again.
        shell.server.change("forget", shell.settings.answers.agents[0].id)
        #expect(shell.settings.answers.agents.isEmpty && shell.said.contains { $0.op == "close" && $0.id == 2 })
    }

    @AgentActor @Test func aSharedLaunchersAllowIsForOneConnection() async throws {
        let shell = try Shell()
        let node = "shared:publisher:OpenJS Foundation"
        shell.answers["approve"] = { _ in ["allow": true] }
        shell.answers["tabs"] = { _ in ["tabs": [String: Any]()] }
        _ = try shell.writeSidebar()
        try await shell.connect(signer: node)
        #expect(try await shell.call(1, "tabs_list").failed)
        // The answer reaches the server in its own time: calls are refused until it has.
        var id = 100
        while try await shell.call(id, "tabs_list").failed {
            try #require(id < 600, "the allowed connection was never let through")
            id += 1
            try await Task.sleep(for: .milliseconds(10))
        }
        #expect(shell.settings.answers.agents.isEmpty && shell.ops("approve").count == 1)
        // Another program started the same way, giving the same name, is asked about on its own.
        try await shell.connect(2, signer: node)
        #expect(try await shell.call(3, "tabs_list", client: 2).failed)
        try await shell.until { shell.ops("approve").count == 2 }
    }

    @AgentActor @Test func theTabsAreTheSidebars() async throws {
        let shell = try Shell()
        let ids = try shell.writeSidebar()
        try await shell.connect()
        try await shell.allow()
        shell.answers["tabs"] = { _ in ["tabs": [ids.today.uuidString.lowercased(): ["url": "https://example.com/now", "title": "Now", "loaded": true, "active": true, "selected": true]]] }
        let rows = try #require(try JSONSerialization.jsonObject(with: Data(try await shell.call(1, "tabs_list").text.utf8)) as? [[String: Any]])
        #expect(rows.count == 2)
        #expect(rows[0]["section"] as? String == "pinned" && rows[0]["folder"] as? String == "Papers" && rows[0]["loaded"] as? Bool == false)
        #expect(rows[1]["url"] as? String == "https://example.com/now" && rows[1]["active"] as? Bool == true)
        let found = AgentHost.object(try await shell.call(2, "tabs_search", ["query": "docs"]).text)
        #expect(found["count"] as? Int == 1)
        // Opening: only web pages, and the space by its name.
        #expect(try await shell.call(3, "tab_open", ["url": "file:///C:/secret.txt"]).failed)
        #expect(try await shell.call(4, "tab_open", ["url": "https://a.example/", "space": "Nowhere"]).text.hasPrefix("No space is called Nowhere."))
        #expect(try await shell.call(5, "tab_open", ["url": "https://a.example/", "windowless": true]).failed)
        #expect(shell.ops("open").isEmpty)
        let new = UUID()
        shell.answers["open"] = { _ in ["tab": new.uuidString.lowercased()] }
        #expect(AgentHost.object(try await shell.call(6, "tab_open", ["url": "https://a.example/"]).text)["tabId"] as? String == new.uuidString)
        #expect(shell.ops("pill").last?["text"] as? String == "Claude Code is opening a.example")
        shell.answers["closeTab"] = { asked in asked["owned"] as? Bool == true ? ["status": "closed"] : ["problem": "Pinned"] }
        #expect(!(try await shell.call(7, "tab_close", ["tabId": new.uuidString]).failed))
        #expect(try await shell.call(8, "tab_close", ["tabId": ids.pinned.uuidString]).text == "Pinned")
        // Moving: what Windows takes goes to the shell, and its answer back.
        shell.answers["move"] = { asked in ["status": "moved", "section": asked["section"] as? String ?? "pinned", "folder": "Papers"] }
        let moved = AgentHost.object(try await shell.call(9, "tab_move", ["tabId": ids.today.uuidString, "folder": "Papers"]).text)
        #expect(moved["status"] as? String == "moved" && moved["folder"] as? String == "Papers")
        #expect(try await shell.call(10, "tab_move", ["tabId": ids.today.uuidString, "space": "Work"]).failed)
        shell.server.received(1, #"{"jsonrpc":"2.0","id":11,"method":"tools/call","params":{"name":"tab_move","arguments":{"tabId":"\#(ids.today.uuidString)","section":"shelf"}}}"#)
        #expect(AgentHost.text(try await shell.reply(11)).contains("section"))
        #expect(shell.ops("move").count == 1)
        shell.answers["folder"] = { asked in ["folder": asked["name"] as? String ?? "", "tabs": (asked["tabs"] as? [String])?.count ?? 0] }
        let made = AgentHost.object(try await shell.call(12, "folder_create", ["name": "  Trip ", "tabIds": [ids.today.uuidString]]).text)
        #expect(made["folder"] as? String == "Trip" && made["tabs"] as? Int == 1)
        #expect(try await shell.call(13, "folder_create", ["name": "Trip", "space": "Nowhere"]).text.hasPrefix("No space is called Nowhere."))
        #expect(try await shell.call(14, "folder_create", ["name": "Trip", "tabIds": ["x"]]).failed)
        #expect(shell.ops("folder").count == 1)
    }

    @AgentActor @Test func pagesThatArentTheWebStayOut() async throws {
        let shell = try Shell()
        try await shell.connect()
        try await shell.allow()
        let tab = UUID().uuidString
        shell.answers["page"] = { _ in ["page": 7, "url": "data:text/html,settings", "loading": false] }
        #expect(try await shell.call(1, "page_read", ["tabId": tab]).text.contains("isn't a web page"))
        shell.answers["page"] = { _ in nil }
        #expect(try await shell.call(2, "page_read", ["tabId": tab]).text == "Normal tab unavailable.")
        #expect(shell.ops("cdp").isEmpty)
    }

    @AgentActor @Test func aPageIsReadThroughTheShell() async throws {
        let shell = try Shell()
        try await shell.connect()
        try await shell.allow()
        shell.answers["page"] = { _ in ["page": 7, "url": "https://example.com/", "loading": false] }
        shell.answers["cdp"] = { asked in
            switch asked["method"] as? String {
            case "Page.getFrameTree": return ["frameTree": ["frame": ["id": "F", "loaderId": "L", "url": "https://example.com/"]]]
            case "Page.createIsolatedWorld": return ["executionContextId": 3]
            case "Page.captureScreenshot": return nil
            default: return [:]
            }
        }
        let tab = UUID().uuidString
        _ = try await shell.call(1, "page_screenshot", ["tabId": tab])
        #expect(shell.ops("events").first?["on"] as? Bool == true)
        #expect(shell.ops("cdp").contains { $0["method"] as? String == "Emulation.setFocusEmulationEnabled" && $0["page"] as? Int == 7 })
        // A dialog stops every other tool until it is answered, and the page's end is noticed.
        shell.server.host.event(page: 7, method: "Page.javascriptDialogOpening", params: #"{"type":"confirm","message":"Sure?"}"#)
        #expect(try await shell.call(2, "page_read", ["tabId": tab]).text.contains("JavaScript confirm is open (\"Sure?\")"))
        // The last agent gone: the page is left as it was.
        shell.server.disconnected(1)
        #expect(shell.ops("events").last?["on"] as? Bool == false)
    }

    @AgentActor @Test func takeOverStopsTheAgentThePillNames() async throws {
        let shell = try Shell()
        try await shell.connect()
        try await shell.allow()
        shell.answers["open"] = { _ in ["tab": UUID().uuidString] }
        _ = try await shell.call(1, "tab_open", ["url": "https://a.example/"])
        shell.server.change("stop", "")
        #expect(shell.said.contains { $0.op == "close" && $0.id == 1 })
        #expect(shell.ops("pill").last?["text"] as? String == "")
        #expect(shell.settings.enabled && shell.settings.answers.agents.first?.allowed == true)
    }

    @AgentActor @Test func aClosedSideIsAnsweredFirst() async throws {
        let shell = try Shell()
        try await shell.connect()
        shell.server.received(1, #"{"jsonrpc":"2.0","id":5,"method":"ping"}"#)
        shell.server.received(1, "")
        _ = try await shell.reply(5)
        #expect(shell.said.last?.op == "close")
        // One connection too many is told why.
        shell.server.disconnected(1)
        for id in 10..<(10 + MCPProtocol.clientLimit) { shell.server.connected(id, signer: "", via: "") }
        shell.server.connected(99, signer: "", via: "")
        shell.server.received(99, #"{"jsonrpc":"2.0","id":1,"method":"initialize"}"#)
        #expect((try await shell.reply(1, to: 99)["error"] as? [String: Any])?["code"] as? Int == MCPProtocol.fullCode)
    }

    @AgentActor @Test func argoGoesInAnAgentsOwnFile() async throws {
        let shell = try Shell()
        let roaming = shell.home.appendingPathComponent("AppData/Roaming/Claude", isDirectory: true)
        try FileManager.default.createDirectory(at: roaming, withIntermediateDirectories: true)
        try Data(#"{"theme":"dark"}"#.utf8).write(to: shell.home.appendingPathComponent(".claude.json"))
        shell.server.change("page", "")
        var apps = shell.ops("state").last?["apps"] as? [[String: Any]] ?? []
        #expect(apps.compactMap { $0["id"] as? String } == ["claude-code", "claude-cowork"])
        shell.server.change("add", "claude-code")
        shell.server.change("add", "claude-cowork")
        let file = AgentHost.object(try String(contentsOf: shell.home.appendingPathComponent(".claude.json"), encoding: .utf8))
        let argo = (file["mcpServers"] as? [String: Any])?["argo"] as? [String: Any]
        #expect(file["theme"] as? String == "dark" && argo?["command"] as? String == #"C:\Argo\argo-mcp.exe"# && argo?["args"] as? [String] == ["argo-mcp-1"])
        #expect(FileManager.default.fileExists(atPath: roaming.appendingPathComponent("claude_desktop_config.json").path))
        apps = shell.ops("state").last?["apps"] as? [[String: Any]] ?? []
        #expect(apps.allSatisfy { $0["state"] as? String == "added" })
        shell.server.change("remove", "claude-code")
        #expect(try String(contentsOf: shell.home.appendingPathComponent(".claude.json"), encoding: .utf8).contains("argo-mcp") == false)
        // A file Argo can't read safely stays as it was.
        try Data("// mine\n{}".utf8).write(to: shell.home.appendingPathComponent(".claude.json"))
        shell.server.change("add", "claude-code")
        #expect(shell.ops("state").last?["failed"] as? Bool == true)
        #expect(try String(contentsOf: shell.home.appendingPathComponent(".claude.json"), encoding: .utf8) == "// mine\n{}")
    }

    @Test func notesStayInTheirFolder() throws {
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent("argo-notes-" + UUID().uuidString, isDirectory: true)
        let notes = AgentNotes(folder)
        try notes.write("Use the blue button.", "mail.example.com")
        #expect(notes.read("mail.example.com") == "Use the blue button." && notes.all().first?["site"] as? String == "mail.example.com")
        #expect(throws: (any Error).self) { try notes.write(String(repeating: "a", count: MCPSiteNotes.limit + 1), "mail.example.com") }
        try notes.write(nil, "mail.example.com")
        #expect(notes.read("mail.example.com") == nil && notes.all().isEmpty)
    }

    @Test func keysReadAsWindowsWritesThem() {
        #expect(AgentTools.activity(agent: "Codex", tool: "page_press", arguments: ["key": "k", "modifiers": "Control+Shift"], target: nil, site: nil)
            == "Codex is pressing Ctrl+Shift+K")
    }
}
