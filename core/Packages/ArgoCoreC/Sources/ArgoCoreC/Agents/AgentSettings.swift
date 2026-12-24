import ArgoCore
import Foundation

/// "Agents in Argo" on Windows (the Mac's Settings ▸ Advanced ▸ Agents): whether agents may connect at all (off until
/// the person turns it on, agents.json), their answers for each agent (mcp.json, the Mac's file), and Argo's entry in
/// the agents' own settings files.
struct AgentSettings {
    let folder: URL
    /// The home folder whose agents' settings Argo edits; ARGO_AGENT_CONFIG_HOME points a check at a made-up one.
    let home: URL
    let entry: MCPServerEntry

    init(folder: URL, command: String, pipe: String, home: URL? = nil) {
        self.folder = folder
        self.home = home ?? ProcessInfo.processInfo.environment["ARGO_AGENT_CONFIG_HOME"].map { URL(fileURLWithPath: $0, isDirectory: true) }
            ?? FileManager.default.homeDirectoryForCurrentUser
        entry = MCPServerEntry(name: "argo", command: command, args: [pipe])
    }

    private struct Switch: Codable { var enabled = false }
    private var switchFile: URL { folder.appendingPathComponent("agents.json") }
    private var answersFile: URL { folder.appendingPathComponent("mcp.json") }

    var enabled: Bool {
        get { (try? Data(contentsOf: switchFile)).flatMap { try? JSONDecoder().decode(Switch.self, from: $0) }?.enabled ?? false }
        nonmutating set { try? JSONEncoder().encode(Switch(enabled: newValue)).write(to: switchFile, options: .atomic) }
    }

    /// Missing or unreadable: nothing allowed, so every agent is asked about again.
    var answers: MCPSettings {
        get { MCPSettings.decode(try? Data(contentsOf: answersFile)) }
        nonmutating set { try? newValue.encoded().write(to: answersFile, options: .atomic) }
    }

    /// What the person pastes into an agent Argo doesn't know.
    var configuration: String {
        let config = ["mcpServers": [entry.name: ["command": entry.command, "args": entry.args] as [String: Any]]]
        let data = (try? JSONSerialization.data(withJSONObject: config, options: [.prettyPrinted, .sortedKeys, .withoutEscapingSlashes])) ?? Data()
        return String(decoding: data, as: UTF8.self)
    }

    // MARK: The agents' own files

    /// The Mac's agents that run on Windows, with a folder to know them by.
    static let agents = MCPAgentSetup.agents.filter { !$0.markers.isEmpty }

    /// A path in the home folder as Windows has it: the Mac's Application Support is Roaming.
    static func windows(_ path: String) -> String {
        path.replacingOccurrences(of: "Library/Application Support/", with: "AppData/Roaming/")
    }

    private func url(_ path: String) -> URL { home.appendingPathComponent(Self.windows(path)) }

    private func isFolder(_ path: String) -> Bool {
        var folder: ObjCBool = false
        return FileManager.default.fileExists(atPath: url(path).path, isDirectory: &folder) && folder.boolValue
    }

    func isInstalled(_ agent: MCPAgentApp) -> Bool { agent.markers.contains { FileManager.default.fileExists(atPath: url($0).path) } }

    private func targets(_ agent: MCPAgentApp) -> [MCPConfigFile] { MCPAgentSetup.targets(for: agent, folderExists: isFolder) }

    func state(_ agent: MCPAgentApp) -> MCPEntryState {
        MCPAgentSetup.combined(targets(agent).map { MCPAgentSetup.state(of: entry, in: try? Data(contentsOf: url($0.path)), format: $0.format) })
    }

    /// Adds Argo to the agent's file, or takes it out; what happened, in words.
    func change(_ agent: MCPAgentApp, adding: Bool) -> (text: String, failed: Bool) {
        for file in targets(agent) {
            let url = url(file.path).resolvingSymlinksInPath()
            let shown = "~\\" + Self.windows(file.path).replacingOccurrences(of: "/", with: "\\")
            let exists = FileManager.default.fileExists(atPath: url.path)
            if !exists, !adding { continue }
            do {
                // A file that is there but can't be read is never written over.
                let existing = exists ? try Data(contentsOf: url) : nil
                let updated = adding ? try MCPAgentSetup.adding(entry, to: existing, format: file.format)
                    : try MCPAgentSetup.removing(entry.name, from: existing, format: file.format)
                if updated == existing { continue }
                try FileManager.default.createDirectory(at: url.deletingLastPathComponent(), withIntermediateDirectories: true)
                try updated.write(to: url, options: .atomic)
            } catch {
                return ("Argo couldn’t change \(shown), so it left the file as it was." + (adding ? " Copy the configuration and add it by hand." : ""), true)
            }
        }
        return adding ? ("Argo is added to \(agent.name). \(agent.afterAdding) Argo asks before it’s used the first time.", false)
            : ("Argo is removed from \(agent.name).", false)
    }

    /// What the page shows, as JSON.
    func page(status: String, said: (text: String, failed: Bool)? = nil) -> [String: Any] {
        let answers = answers
        return ["enabled": enabled, "status": status, "scripts": answers.allowsScripts, "history": answers.allowsHistory,
                "configuration": configuration, "said": said?.text ?? "", "failed": said?.failed ?? false,
                "agents": answers.agents.map { ["id": $0.id, "name": $0.via.isEmpty ? $0.name : "\($0.name) in \($0.via)", "allowed": $0.allowed] as [String: Any] },
                "apps": Self.agents.filter(isInstalled).map { agent -> [String: Any] in
                    let state = state(agent)
                    return ["id": agent.id, "name": agent.name, "detail": agent.detail,
                            "state": state == .current ? "added" : state == .outdated ? "outdated" : state == .unreadable ? "unreadable" : "absent"]
                }]
    }
}
