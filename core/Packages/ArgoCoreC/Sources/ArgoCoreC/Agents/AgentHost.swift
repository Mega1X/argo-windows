import ArgoCore
import Foundation

/// Where everything an agent does in Argo runs, one step at a time. On the Mac that is the main actor; on Windows the
/// main thread is the shell's, so agents have an actor of their own and ask the shell for what only it can do.
@globalActor
actor AgentActor {
    static let shared = AgentActor()
}

/// The shell, as the agents' code sees it: what it is asked (`ask`, answered later) and told (`tell`).
@AgentActor
final class AgentHost {
    /// One request to the shell: what it is, the request's number (or the client's, or the page's) and its JSON.
    typealias Send = @Sendable (_ op: String, _ id: Int64, _ json: String) -> Void

    let folder: URL
    /// The bridge program an agent starts, and the pipe it is told to connect to.
    let command: String
    let pipe: String
    private let send: Send
    private var next: Int64 = 1
    private var waiting: [Int64: (Bool, String) -> Void] = [:]
    private(set) var pages: [Int: AgentBrowser] = [:]

    init(folder: URL, command: String, pipe: String, send: @escaping Send) {
        self.folder = folder; self.command = command; self.pipe = pipe; self.send = send
    }

    func tell(_ op: String, id: Int = 0, _ values: [String: Any] = [:]) { send(op, Int64(id), Self.text(values)) }

    /// A line of the protocol for a client, as it is.
    func write(_ line: Data, to client: Int) { send("line", Int64(client), String(decoding: line, as: UTF8.self)) }

    func ask(_ op: String, _ json: String, answered: @escaping (_ ok: Bool, _ json: String) -> Void) {
        let id = next
        next += 1
        waiting[id] = answered
        send(op, id, json)
    }

    /// The shell's answer, an object; nil when it couldn't.
    func ask(_ op: String, _ values: [String: Any] = [:]) async -> [String: Any]? {
        await withCheckedContinuation { continuation in
            ask(op, Self.text(values)) { ok, json in continuation.resume(returning: ok ? Self.object(json) : nil) }
        }
    }

    func answer(_ id: Int64, ok: Bool, json: String) { waiting.removeValue(forKey: id)?(ok, json) }

    /// The page with the shell's number `id`, the same object for as long as it is open.
    func page(_ id: Int, url: String) -> AgentBrowser {
        if let known = pages[id] { known.currentURL = url; return known }
        let page = AgentBrowser(id: id, url: url, host: self)
        pages[id] = page
        return page
    }

    /// Something a page said: a DevTools event, or the shell's own `Argo.address` and `Argo.closed`.
    func event(page id: Int, method: String, params: String) {
        guard let page = pages[id] else { return }
        switch method {
        case "Argo.address": page.currentURL = params
        case "Argo.closed": page.isClosed = true; pages.removeValue(forKey: id)
        default: page.devToolsEventHandler?(method, params)
        }
    }

    /// `value` as JSON can hold it: off the Mac, Foundation writes no CGFloat.
    nonisolated static func plain(_ value: Any) -> Any {
        switch value {
        case let number as CGFloat: return Double(number)
        case let list as [Any]: return list.map(plain)
        case let object as [String: Any]: return object.mapValues(plain)
        default: return value
        }
    }

    nonisolated static func text(_ values: [String: Any]) -> String {
        (try? JSONSerialization.data(withJSONObject: values, options: [.sortedKeys])).map { String(decoding: $0, as: UTF8.self) } ?? "{}"
    }

    nonisolated static func object(_ json: String) -> [String: Any] {
        (try? JSONSerialization.jsonObject(with: Data(json.utf8))) as? [String: Any] ?? [:]
    }
}

/// A tab's page, in the Mac's ArgoBrowser's place: its DevTools calls go through the shell.
@AgentActor
final class AgentBrowser {
    let id: Int
    let host: AgentHost
    var currentURL: String
    var isClosed = false
    /// Windowless pages, which Windows doesn't have.
    let isAgent = false
    /// What a drag in the page would carry, once Chromium held it back (Input.setInterceptDrags).
    var interceptedDragData: String?
    /// The agent's own right click opens no menu over the person's screen.
    var suppressesContextMenu = false {
        didSet { if suppressesContextMenu != oldValue { host.tell("menu", id: id, ["quiet": suppressesContextMenu]) } }
    }
    var devToolsEventHandler: ((String, String) -> Void)? {
        didSet { if (devToolsEventHandler == nil) != (oldValue == nil), !isClosed { host.tell("events", id: id, ["on": devToolsEventHandler != nil]) } }
    }

    init(id: Int, url: String, host: AgentHost) { self.id = id; currentURL = url; self.host = host }

    /// `answered` gets the result's JSON, or what went wrong.
    func sendDevToolsMethod(_ method: String, params: String, answered: @escaping (String?, String?) -> Void) {
        guard !isClosed else { answered(nil, "The page has closed."); return }
        // `params` is JSON already, so it goes in as it is.
        host.ask("cdp", "{\"page\":\(id),\"method\":\"\(method)\",\"params\":\(params)}") { ok, json in
            if ok { answered(json, nil) } else { answered(nil, AgentHost.object(json)["message"] as? String ?? "Chromium refused \(method).") }
        }
    }
}

/// Where a face that follows the agent's pointer would draw; Windows has none yet, so nobody watches.
@AgentActor
protocol MCPPointerWatcher: AnyObject {
    var isWatched: Bool { get }
    func moved(to point: CGPoint, duration: Double)
    func pressed()
    func scrolls(at point: CGPoint, toward direction: CGVector)
}

enum AgentPaths {
    /// A file as Windows writes it (C:\Users\…), not as a URL's path.
    static func shown(_ url: URL) -> String { url.withUnsafeFileSystemRepresentation { $0.map { String(cString: $0) } } ?? url.path }
}

/// site_notes: plain-text notes agents keep per site, `<data folder>/Notes/<host[_port]>.md`.
struct AgentNotes {
    let folder: URL
    init(_ data: URL) { folder = data.appendingPathComponent("Notes", isDirectory: true) }

    private func file(_ site: String) -> URL { folder.appendingPathComponent(MCPSiteNotes.fileName(site)) }

    /// A real file of the folder, never a link to somewhere else.
    private func isPlain(_ url: URL, _ type: FileAttributeType) -> Bool {
        (try? FileManager.default.attributesOfItem(atPath: url.path))?[.type] as? FileAttributeType == type
    }

    func read(_ site: String) -> String? {
        let url = file(site)
        return isPlain(url, .typeRegular) ? try? String(contentsOf: url, encoding: .utf8) : nil
    }

    func write(_ text: String?, _ site: String) throws {
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        guard isPlain(folder, .typeDirectory) else { throw MCPCDP.Failure(message: "The notes folder isn't a plain folder.") }
        let url = file(site)
        guard let text, !text.isEmpty else { try? FileManager.default.removeItem(at: url); return }
        guard text.utf8.count <= MCPSiteNotes.limit else { throw MCPCDP.Failure(message: "Notes are at most 8 KB a site; nothing was written.") }
        try Data(text.utf8).write(to: url, options: .atomic)
    }

    func all() -> [[String: Any]] {
        let names = ((try? FileManager.default.contentsOfDirectory(atPath: folder.path)) ?? []).filter { $0.hasSuffix(".md") }.sorted()
        return names.map { name in
            let values = try? FileManager.default.attributesOfItem(atPath: folder.appendingPathComponent(name).path)
            return ["site": name.dropLast(3).replacingOccurrences(of: "_", with: ":"), "bytes": (values?[.size] as? NSNumber)?.intValue ?? 0,
                    "modified": (values?[.modificationDate] as? Date).map { ISO8601DateFormatter().string(from: $0) } ?? ""]
        }
    }
}
