import ArgoCore
import Foundation

/// The shell's calls to the agents' server, from its own threads, kept in the order they came: each is put in line and
/// the line is worked off on AgentActor.
private final class AgentLine: @unchecked Sendable {
    static let shared = AgentLine()
    private let lock = NSLock()
    private var calls: [@AgentActor () -> Void] = []
    @AgentActor var server: AgentServer?

    func add(_ call: @escaping @AgentActor () -> Void) {
        lock.lock(); calls.append(call); lock.unlock()
        Task { @AgentActor in self.workOff() }
    }

    @AgentActor private func workOff() {
        lock.lock(); let ready = calls; calls = []; lock.unlock()
        for call in ready { call() }
    }
}

/// Agents in Argo (ABI 95): starts the server for the data folder. `send` is called on any thread with what the shell
/// has to do: "line", "close" (id: a client), "events", "menu" (id: a page), "listen", "state", "pill", "log" (id 0),
/// and the requests it answers with argo_core_agents_answer (id: the request): "approve", "tabs", "open", "show",
/// "closeTab", "update", "page", "cdp". Nothing listens until the person has turned agents on.
@_cdecl("argo_core_agents_start")
public func argo_core_agents_start(_ folder: UnsafePointer<CChar>?, _ command: UnsafePointer<CChar>?, _ pipe: UnsafePointer<CChar>?,
                                   _ send: @escaping @convention(c) (UnsafePointer<CChar>?, Int64, UnsafePointer<CChar>?) -> Void) {
    let folder = URL(fileURLWithPath: string(folder), isDirectory: true), command = string(command), pipe = string(pipe)
    AgentLine.shared.add {
        guard AgentLine.shared.server == nil else { return }
        let host = AgentHost(folder: folder, command: command, pipe: pipe) { op, id, json in
            op.withCString { op in json.withCString { send(op, id, $0) } }
        }
        AgentLine.shared.server = AgentServer(host: host, settings: AgentSettings(folder: folder, command: command, pipe: pipe))
    }
}

/// An agent connected: the program that started its bridge (its signer or path) and the app that runs in.
@_cdecl("argo_core_agents_connected")
public func argo_core_agents_connected(_ client: Int64, _ signer: UnsafePointer<CChar>?, _ via: UnsafePointer<CChar>?) {
    let signer = string(signer), via = string(via)
    AgentLine.shared.add { AgentLine.shared.server?.connected(Int(client), signer: signer, via: via) }
}

/// A line from an agent, or an empty one once it has nothing more to say.
@_cdecl("argo_core_agents_received")
public func argo_core_agents_received(_ client: Int64, _ line: UnsafePointer<CChar>?) {
    let line = string(line)
    AgentLine.shared.add { AgentLine.shared.server?.received(Int(client), line) }
}

@_cdecl("argo_core_agents_disconnected")
public func argo_core_agents_disconnected(_ client: Int64) {
    AgentLine.shared.add { AgentLine.shared.server?.disconnected(Int(client)) }
}

@_cdecl("argo_core_agents_answer")
public func argo_core_agents_answer(_ id: Int64, _ ok: Int32, _ json: UnsafePointer<CChar>?) {
    let json = string(json)
    AgentLine.shared.add { AgentLine.shared.server?.host.answer(id, ok: ok != 0, json: json) }
}

/// A DevTools event of a page, or "Argo.address" (its URL) and "Argo.closed".
@_cdecl("argo_core_agents_event")
public func argo_core_agents_event(_ page: Int64, _ method: UnsafePointer<CChar>?, _ params: UnsafePointer<CChar>?) {
    let method = string(method), params = string(params)
    AgentLine.shared.add { AgentLine.shared.server?.host.event(page: Int(page), method: method, params: params) }
}

/// The Agents page's changes ("enabled", "scripts", "history", "add", "remove", "forget"), "page" to send its state
/// again, "stop" from the pill, and "listening" with what went wrong, or nothing, once the pipe was opened.
@_cdecl("argo_core_agents_change")
public func argo_core_agents_change(_ key: UnsafePointer<CChar>?, _ value: UnsafePointer<CChar>?) {
    let key = string(key), value = string(value)
    AgentLine.shared.add { AgentLine.shared.server?.change(key, value) }
}
