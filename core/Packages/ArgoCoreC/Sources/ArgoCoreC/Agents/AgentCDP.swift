import ArgoCore
import Foundation

/// The Mac's MCPCDP (Sources/Argo/Services/MCPPage.swift there), on Windows' AgentBrowser.
/// Bounded CDP calls shared by page inspection and native input. No DevTools port is opened.
@AgentActor
final class MCPCDP {
    struct Failure: LocalizedError {
        let message: String
        /// Set when the call failed because a JavaScript dialog opened (or was open).
        var dialog: [String: Any]? = nil
        var errorDescription: String? { message }
    }
    let browser: AgentBrowser
    let canContinue: () -> Bool
    init(_ browser: AgentBrowser, canContinue: @escaping () -> Bool) {
        self.browser = browser; self.canContinue = canContinue
    }
    func check() throws {
        guard !Task.isCancelled, canContinue() else { throw Failure(message: "Operation cancelled: tab, connection or server changed.") }
    }
    func call(_ method: String, _ params: [String: Any] = [:], timeout: Double = 2, cleanup: Bool = false) async throws -> [String: Any] {
        if !cleanup { try check() }
        // An open JavaScript dialog blocks the renderer: fail now rather than after the timeout.
        let answersDialog = method == "Page.handleJavaScriptDialog"
        if !answersDialog, let dialog = MCPPage.dialog(of: browser) {
            throw Failure(message: MCPPage.dialogMessage(dialog), dialog: dialog)
        }
        let data = try JSONSerialization.data(withJSONObject: AgentHost.plain(params))
        let result: [String: Any] = try await withCheckedThrowingContinuation { continuation in
            let reply = Reply(continuation)
            if !answersDialog {
                let browser = browser
                let token = MCPPage.onDialog(browser) { [weak reply] in
                    let dialog = MCPPage.dialog(of: browser) ?? [:]
                    reply?.finish(.failure(Failure(message: MCPPage.dialogMessage(dialog), dialog: dialog)))
                }
                reply.onFinish = { MCPPage.removeDialogWaiter(browser, token) }
            }
            reply.timer = Task { @AgentActor in
                do {
                    try await Task.sleep(for: .seconds(timeout))
                    reply.finish(.failure(Failure(message: "Chromium did not acknowledge \(method). Outcome may be unknown; inspect before repeating an action.")))
                } catch {}
            }
            browser.sendDevToolsMethod(method, params: String(decoding: data, as: UTF8.self)) { value, error in
                Task { @AgentActor in
                    if let error { reply.finish(.failure(Failure(message: error))); return }
                    guard let data = value?.data(using: .utf8), let object = (try? JSONSerialization.jsonObject(with: data)) as? [String: Any] else {
                        reply.finish(.failure(Failure(message: "Invalid Chromium response."))); return
                    }
                    if reply.continuation == nil {
                        self.discardResource(method, result: object)
                        return
                    }
                    if let exception = object["exceptionDetails"] as? [String: Any] {
                        let detail = exception["exception"] as? [String: Any]
                        reply.finish(.failure(Failure(message: detail?["description"] as? String ?? "Page inspection failed.")))
                    } else { reply.finish(.success(object)) }
                }
            }
        }
        if !cleanup {
            do { try check() }
            catch { discardResource(method, result: result); throw error }
        }
        return result
    }
    /// A timed-out or cancelled print can still create a Chromium stream later.
    /// Release that orphan even though no caller remains to consume the response.
    private func discardResource(_ method: String, result: [String: Any]) {
        guard method == "Page.printToPDF", let stream = result["stream"] as? String,
              let data = try? JSONSerialization.data(withJSONObject: ["handle": stream]) else { return }
        browser.sendDevToolsMethod("IO.close", params: String(decoding: data, as: UTF8.self)) { _, _ in }
    }
    func frame() async throws -> [String: Any] {
        let tree = try await call("Page.getFrameTree")
        guard let tree = tree["frameTree"] as? [String: Any], var frame = tree["frame"] as? [String: Any] else {
            throw Failure(message: "Main document unavailable.")
        }
        // CDP splits the fragment from Frame.url. Preserve it for reads and same-document waits.
        if let fragment = frame["urlFragment"] as? String, let url = frame["url"] as? String {
            frame["url"] = url + fragment
        }
        return frame
    }
    func context() async throws -> Int {
        let frame = try await frame()
        let world = try await call("Page.createIsolatedWorld", ["frameId": frame["id"] ?? "", "worldName": "argo-mcp-input"])
        guard let context = world["executionContextId"] as? Int else { throw Failure(message: "Inspection context unavailable.") }
        return context
    }
    func inspect(_ expression: String) async throws -> Any {
        let context = try await context()
        let response = try await call("Runtime.evaluate", ["expression": expression, "contextId": context, "returnByValue": true, "timeout": 1000])
        guard let result = response["result"] as? [String: Any], let value = result["value"] else {
            throw Failure(message: "Inspection returned no value.")
        }
        return value
    }
    static func content(_ value: Any) throws -> [String: Any] {
        MCPProtocol.content(String(decoding: try JSONSerialization.data(withJSONObject: AgentHost.plain(value)), as: UTF8.self))
    }
    @AgentActor
    private final class Reply {
        var continuation: CheckedContinuation<[String: Any], Error>?
        var timer: Task<Void, Never>?
        var onFinish: (() -> Void)?
        init(_ continuation: CheckedContinuation<[String: Any], Error>) { self.continuation = continuation }
        func finish(_ result: Result<[String: Any], Error>) {
            guard let continuation else { return }
            self.continuation = nil; timer?.cancel(); timer = nil
            onFinish?(); onFinish = nil
            continuation.resume(with: result)
        }
    }
}

