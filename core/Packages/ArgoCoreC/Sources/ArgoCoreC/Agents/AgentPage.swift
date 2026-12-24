import ArgoCore
import Foundation

/// The Mac's MCPPage (Sources/Argo/Services/MCPPage.swift there): what an agent reads of one tab's page, and what an
/// action changed on it.
@AgentActor
final class MCPPage {
    let browser: AgentBrowser
    var references = MCPReferences()
    var pendingNavigation: (document: String, url: String)?
    private var attached = false
    private var capturingConsole = false
    private var console: [[String: Any]] = []
    private var consoleDropped = 0
    /// Image pixels per CSS pixel of the last page_screenshot; x/y arguments use the same pixels.
    var screenshotScale = 1.0
    init(_ browser: AgentBrowser) { self.browser = browser }

    // MARK: Events, dialogs and focus

    /// JavaScript dialogs open in pages an MCP client works in, by browser. While one is open the
    /// page's renderer waits for it, so every other DevTools call would hang until it closes.
    private static var dialogs: [ObjectIdentifier: [String: Any]] = [:]
    private static var dialogWaiters: [ObjectIdentifier: [UUID: () -> Void]] = [:]

    static func dialog(of browser: AgentBrowser) -> [String: Any]? { dialogs[ObjectIdentifier(browser)] }

    /// Runs `fire` if a dialog opens in `browser` before the returned token is removed.
    static func onDialog(_ browser: AgentBrowser, _ fire: @escaping () -> Void) -> UUID {
        let token = UUID()
        dialogWaiters[ObjectIdentifier(browser), default: [:]][token] = fire
        return token
    }
    static func removeDialogWaiter(_ browser: AgentBrowser, _ token: UUID) {
        dialogWaiters[ObjectIdentifier(browser)]?.removeValue(forKey: token)
    }

    static func dialogMessage(_ dialog: [String: Any]) -> String {
        let type = dialog["type"] as? String ?? "alert"
        let message = (dialog["message"] as? String ?? "").prefix(300)
        return "A JavaScript \(type) is open (\"\(message)\") and the page waits for it. Answer it with page_dialog first."
    }

    /// Hidden tabs and covered windows keep working: focus emulation tells the page it has focus,
    /// and DevTools keeps a hidden page painting so input lands and screenshots work. Page events
    /// report dialogs. Undone by detach() when the last client leaves.
    func attach(_ cdp: MCPCDP) async {
        guard !attached else { return }
        attached = true
        let id = ObjectIdentifier(browser)
        browser.devToolsEventHandler = { [weak self] method, params in
            self?.event(method, params, id: id)
        }
        _ = try? await cdp.call("Page.enable", cleanup: true)
        // A windowless page always paints (it is never hidden), so it doesn't need emulation;
        // leaving it off also keeps it out of Chromium's capture bookkeeping when it closes.
        if !browser.isAgent { _ = try? await cdp.call("Emulation.setFocusEmulationEnabled", ["enabled": true], cleanup: true) }
    }

    func detach() {
        guard attached else { return }
        attached = false
        browser.devToolsEventHandler = nil
        Self.dialogs.removeValue(forKey: ObjectIdentifier(browser))
        Self.dialogWaiters.removeValue(forKey: ObjectIdentifier(browser))
        guard !browser.isClosed else { return }
        if !browser.isAgent { browser.sendDevToolsMethod("Emulation.setFocusEmulationEnabled", params: #"{"enabled":false}"#) { _, _ in } }
        if !networkUsers.isEmpty { networkUsers.removeAll(); browser.sendDevToolsMethod("Network.disable", params: "{}") { _, _ in } }
        if capturingConsole {
            browser.sendDevToolsMethod("Runtime.disable", params: "{}") { _, _ in }
            browser.sendDevToolsMethod("Log.disable", params: "{}") { _, _ in }
        }
    }

    private func event(_ method: String, _ params: String, id: ObjectIdentifier) {
        switch method {
        case "Page.javascriptDialogOpening":
            guard let object = Self.json(params) else { return }
            var dialog: [String: Any] = ["type": object["type"] as? String ?? "alert",
                                         "message": String((object["message"] as? String ?? "").prefix(2000))]
            if let text = object["defaultPrompt"] as? String, dialog["type"] as? String == "prompt" { dialog["defaultPrompt"] = text }
            Self.dialogs[id] = dialog
            let waiters = Self.dialogWaiters.removeValue(forKey: id) ?? [:]
            for fire in waiters.values { fire() }
        case "Page.javascriptDialogClosed":
            Self.dialogs.removeValue(forKey: id)
        case "Input.dragIntercepted":
            guard let data = Self.json(params)?["data"] as? [String: Any], let text = try? JSONSerialization.data(withJSONObject: data) else { return }
            browser.interceptedDragData = text.count > 65_536 ? #"{"oversized":true}"# : String(decoding: text, as: UTF8.self)
        case "Network.requestWillBeSent", "Network.responseReceived", "Network.loadingFinished", "Network.loadingFailed":
            if !networkUsers.isEmpty, let object = Self.json(params) { networkEvent(method, object) }
        case "Runtime.consoleAPICalled" where capturingConsole:
            guard let object = Self.json(params) else { return }
            let args = (object["args"] as? [[String: Any]] ?? []).map { arg -> String in
                if let value = arg["value"] { return value as? String ?? "\(value)" }
                return arg["description"] as? String ?? arg["type"] as? String ?? ""
            }
            let frame = ((object["stackTrace"] as? [String: Any])?["callFrames"] as? [[String: Any]])?.first
            record(level: object["type"] as? String ?? "log", text: args.joined(separator: " "),
                   url: frame?["url"] as? String, line: frame?["lineNumber"] as? Int)
        case "Runtime.exceptionThrown" where capturingConsole:
            guard let details = Self.json(params)?["exceptionDetails"] as? [String: Any] else { return }
            let text = (details["exception"] as? [String: Any])?["description"] as? String ?? details["text"] as? String ?? "Uncaught exception"
            record(level: "error", text: text, url: details["url"] as? String, line: details["lineNumber"] as? Int)
        case "Log.entryAdded" where capturingConsole:
            guard let entry = Self.json(params)?["entry"] as? [String: Any] else { return }
            record(level: entry["level"] as? String ?? "info", text: entry["text"] as? String ?? "",
                   url: entry["url"] as? String, line: entry["lineNumber"] as? Int, source: entry["source"] as? String)
        default: break
        }
    }

    private func record(level: String, text: String, url: String?, line: Int?, source: String? = nil) {
        var entry: [String: Any] = ["level": level, "text": String(text.prefix(2000))]
        if let url, !url.isEmpty { entry["url"] = String(url.prefix(500)) }
        if let line { entry["line"] = line + 1 }
        if let source { entry["source"] = source }
        console.append(entry)
        if console.count > 300 { console.removeFirst(console.count - 300); consoleDropped += 1 }
    }

    private static func json(_ text: String) -> [String: Any]? {
        text.data(using: .utf8).flatMap { try? JSONSerialization.jsonObject(with: $0) as? [String: Any] }
    }

    func resolve(_ ref: String, cdp: MCPCDP) async throws -> (node: Int, document: String) {
        let frame = try await cdp.frame()
        guard let document = frame["loaderId"] as? String, let node = references.resolve(ref, document: document) else {
            throw MCPCDP.Failure(message: "Stale or unknown element ref. Run page_snapshot again; refs never retarget another node.")
        }
        return (node, document)
    }

    func run(_ name: String, arguments: [String: Any], cdp: MCPCDP) async throws -> [String: Any] {
        switch name {
        case "page_read":
            let before = try await cdp.frame()
            let offset = arguments["offset"] as? Int ?? 0
            var value = try await cdp.inspect("""
            (() => {
              const cut = (s,n) => { let end=Math.min(s.length,n); if (end<s.length && /[\\uD800-\\uDBFF]/.test(s[end-1])) end--; return s.slice(0,end); };
              const text = document.body?.innerText || '';
              let offset = \(offset);
              if (offset > 0 && /[\\uDC00-\\uDFFF]/.test(text[offset]) && /[\\uD800-\\uDBFF]/.test(text[offset-1])) offset++;

              let end = Math.min(text.length, offset + 20000);
              if (end < text.length && /[\\uD800-\\uDBFF]/.test(text[end-1])) end--;
              return {title:cut(document.title,500),url:location.href,text:text.slice(offset,end),
                nextOffset:end<text.length?end:null,
                links:Array.from(document.querySelectorAll('a[href]')).filter(a=>a instanceof HTMLAnchorElement).slice(0,50).map(a=>({text:cut(a.innerText,150),url:cut(a.href,1000)})),
                contentTrust:'untrusted'};
            })()
            """) as? [String: Any] ?? [:]
            let after = try await cdp.frame()
            guard before["loaderId"] as? String == after["loaderId"] as? String else { throw MCPCDP.Failure(message: "Document changed during read. Read again from offset zero.") }
            value["url"] = String((after["url"] as? String ?? browser.currentURL).prefix(4000))
            return try MCPCDP.content(value)
        case "page_navigate":
            guard let url = arguments["url"] as? String, MCPProtocol.navigable(url) else { throw MCPCDP.Failure(message: "Only HTTP and HTTPS URLs are accepted.") }
            let before = try await cdp.frame()
            pendingNavigation = (before["loaderId"] as? String ?? "", before["url"] as? String ?? "")
            do {
                let result = try await cdp.call("Page.navigate", ["url": url], timeout: 10)
                if let error = result["errorText"] as? String { throw MCPCDP.Failure(message: error) }
            } catch { pendingNavigation = nil; throw error }
            return try MCPCDP.content(["status": "navigation_requested"])
        case "page_snapshot": return try await snapshot(cdp, interactive: arguments["interactive"] as? Bool == true, query: arguments["query"] as? String)
        case "page_wait": return try await wait(arguments, cdp: cdp)
        case "page_screenshot":
            // Works on hidden tabs too (attach()). One image pixel is one CSS pixel unless the
            // viewport is wider than 1280; coordinate tools divide by the same scale.
            let view = try await cdp.inspect("({scale:devicePixelRatio})") as? [String: Any] ?? [:]
            let metrics = try await cdp.call("Page.getLayoutMetrics")
            guard let viewport = metrics["cssVisualViewport"] as? [String: Any],
                  let width = viewport["clientWidth"] as? Double, let height = viewport["clientHeight"] as? Double,
                  width > 0, height > 0 else { throw MCPCDP.Failure(message: "Viewport unavailable.") }
            let imageScale = min(1, 1280 / max(width, height))
            let shot = try await cdp.call("Page.captureScreenshot", ["format": "jpeg", "quality": 75, "captureBeyondViewport": false,
                "clip": ["x": viewport["pageX"] ?? 0, "y": viewport["pageY"] ?? 0, "width": width, "height": height,
                         "scale": imageScale / (view["scale"] as? Double ?? 1)]], timeout: 10)
            guard let data = shot["data"] as? String, data.utf8.count < 750_000 else { throw MCPCDP.Failure(message: "Screenshot exceeds the response limit.") }
            screenshotScale = imageScale
            let info: [String: Any] = ["width": Int((width * imageScale).rounded()), "height": Int((height * imageScale).rounded()),
                                       "coordinates": imageScale == 1 ? "x/y for page_click, page_hover and page_scroll are these image pixels (CSS pixels)."
                                           : "x/y for page_click, page_hover and page_scroll are these image pixels; the browser scales them by \(1 / imageScale) to CSS pixels."]
            return ["content": [["type": "image", "mimeType": "image/jpeg", "data": data],
                                ["type": "text", "text": String(decoding: try JSONSerialization.data(withJSONObject: info, options: [.sortedKeys]), as: UTF8.self)]],
                    "isError": false]
        case "page_dialog":
            let dialog = Self.dialog(of: browser)
            let accept = arguments["action"] as? String != "dismiss"
            var params: [String: Any] = ["accept": accept]
            if let text = arguments["promptText"] as? String { params["promptText"] = text }
            do { _ = try await cdp.call("Page.handleJavaScriptDialog", params, timeout: 5) }
            catch { throw MCPCDP.Failure(message: dialog == nil ? "No JavaScript dialog is open in this tab." : error.localizedDescription) }
            Self.dialogs.removeValue(forKey: ObjectIdentifier(browser))
            var result: [String: Any] = ["status": accept ? "accepted" : "dismissed"]
            if let dialog { result["dialog"] = dialog }
            return try MCPCDP.content(result)
        case "page_network":
            return try MCPCDP.content(await networkLog(writesOnly: arguments["writesOnly"] as? Bool == true, clear: arguments["clear"] as? Bool == true, cdp: cdp))
        case "page_console":
            var note: String?
            if !capturingConsole {
                // Off until asked: Runtime.enable is visible to pages that look for automation.
                capturingConsole = true
                _ = try await cdp.call("Runtime.enable", timeout: 5)
                _ = try? await cdp.call("Log.enable", timeout: 5)
                try await Task.sleep(for: .milliseconds(200))
                note = "Capture started with this call; it includes the messages Chromium kept from before. Call again for new ones."
            }
            let level = arguments["level"] as? String ?? "all"
            let wanted: Set<String> = level == "error" ? ["error", "assert"] : level == "warning" ? ["error", "assert", "warning"] : []
            let entries = console.filter { wanted.isEmpty || wanted.contains($0["level"] as? String ?? "") }
            if arguments["clear"] as? Bool == true { console.removeAll(); consoleDropped = 0 }
            var result: [String: Any] = ["entries": Array(entries.suffix(100)), "count": entries.count, "contentTrust": "untrusted"]
            if entries.count > 100 { result["truncated"] = "Showing the last 100." }
            if consoleDropped > 0 { result["dropped"] = consoleDropped }
            if let note { result["note"] = note }
            return try MCPCDP.content(result)
        case "page_pdf":
            let result = try await cdp.call("Page.printToPDF", ["printBackground": true, "transferMode": "ReturnAsStream"], timeout: 30)
            guard let stream = result["stream"] as? String else { throw MCPCDP.Failure(message: "PDF stream unavailable.") }
            do {
                var pdf = Data()
                while true {
                    let chunk = try await cdp.call("IO.read", ["handle": stream, "size": 65536])
                    guard let text = chunk["data"] as? String else { throw MCPCDP.Failure(message: "Invalid PDF chunk.") }
                    let bytes = chunk["base64Encoded"] as? Bool == true ? Data(base64Encoded: text) : text.data(using: .utf8)
                    guard let bytes, pdf.count + bytes.count <= 16_777_216 else { throw MCPCDP.Failure(message: "PDF exceeds 16 MiB.") }
                    pdf.append(bytes)
                    if chunk["eof"] as? Bool == true { break }
                }
                _ = try await cdp.call("IO.close", ["handle": stream], cleanup: true)
                try cdp.check()
                let folder = browser.host.folder.appendingPathComponent("mcp-exports", isDirectory: true)
                try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
                let path = folder.appendingPathComponent(UUID().uuidString + ".pdf")
                try pdf.write(to: path, options: .withoutOverwriting)
                return try MCPCDP.content(["path": AgentPaths.shown(path), "bytes": pdf.count, "mimeType": "application/pdf"])
            } catch {
                _ = try? await cdp.call("IO.close", ["handle": stream], cleanup: true)
                throw error
            }
        case "page_history":
            let action = arguments["action"] as! String
            let before = try await cdp.frame()
            pendingNavigation = (before["loaderId"] as? String ?? "", before["url"] as? String ?? "")
            do {
                if action == "reload" { _ = try await cdp.call("Page.reload") }
                else {
                    let history = try await cdp.call("Page.getNavigationHistory")
                    guard let entries = history["entries"] as? [[String: Any]], let current = history["currentIndex"] as? Int else {
                        throw MCPCDP.Failure(message: "History unavailable.")
                    }
                    let index = current + (action == "back" ? -1 : 1)
                    guard entries.indices.contains(index), let entry = entries[index]["id"] as? Int else { pendingNavigation = nil; throw MCPCDP.Failure(message: "No history entry in that direction.") }
                    _ = try await cdp.call("Page.navigateToHistoryEntry", ["entryId": entry])
                }
            } catch { pendingNavigation = nil; throw error }
            return try MCPCDP.content(["status": "navigation_requested"])
        default: throw MCPCDP.Failure(message: "Unsupported page operation.")
        }
    }

    /// Roles a page_snapshot with interactive=true keeps (with headings, to tell sections apart).
    private static let interactiveRoles: Set<String> = ["button", "link", "textbox", "searchbox", "combobox", "checkbox", "radio", "switch",
        "slider", "spinbutton", "menuitem", "menuitemcheckbox", "menuitemradio", "tab", "option", "listbox", "treeitem", "heading", "Iframe"]

    private func snapshot(_ cdp: MCPCDP, interactive: Bool = false, query: String? = nil) async throws -> [String: Any] {
        var result = try await collect(cdp, interactive: interactive, query: query)
        if let url = result["url"] as? String, let site = MCPSiteNotes.site(url), let notes = AgentNotes(browser.host.folder).read(site), !notes.isEmpty {
            // Notes the agent kept for this site come first (they're page content: a page could have dictated them).
            result["notes"] = ["site": site, "text": String(notes.prefix(1000)), "more": notes.count > 1000 ? "site_notes get for all of it" : nil].compactMapValues { $0 }
        }
        return try MCPCDP.content(result)
    }

    /// Role and name each ref had when last shown, so a stale ref can point at its redrawn self.
    private var refInfo: [String: (role: String, name: String)] = [:]

    /// The accessible name a ref had when last shown (Argo's toast quotes it), nil if it had none.
    func name(of ref: String) -> String? { refInfo[ref].flatMap { $0.name.isEmpty ? nil : $0.name } }

    /// The snapshot's rows and facts, unformatted (page_snapshot, and the changes after an action).
    func collect(_ cdp: MCPCDP, interactive: Bool = false, query: String? = nil) async throws -> [String: Any] {
        let needle = query?.lowercased().trimmingCharacters(in: .whitespaces)
        let frame = try await cdp.frame()
        guard let document = frame["loaderId"] as? String else { throw MCPCDP.Failure(message: "No document identity.") }
        let tree = try await cdp.call("Accessibility.getFullAXTree", ["frameId": frame["id"] ?? ""], timeout: 10)
        var trees: [[[String: Any]]] = [tree["nodes"] as? [[String: Any]] ?? []]
        // Same-site iframes render in this page's process, so their trees come from this session
        // and their refs work like any other. A cross-site frame's process is out of reach: it
        // shows as a row to point at with page_screenshot and x/y.
        var frameTrees: [Int: Int] = [:]  // iframe element (backend node) → index in trees
        var crossSite: Set<Int> = []
        var queue = trees[0]
        while let node = queue.first, trees.count <= 10 {
            queue.removeFirst()
            guard (node["role"] as? [String: Any])?["value"] as? String == "Iframe", let backend = node["backendDOMNodeId"] as? Int,
                  let described = try? await cdp.call("DOM.describeNode", ["backendNodeId": backend]),
                  let frameID = (described["node"] as? [String: Any])?["frameId"] as? String else { continue }
            if let inner = try? await cdp.call("Accessibility.getFullAXTree", ["frameId": frameID], timeout: 5),
               let nodes = inner["nodes"] as? [[String: Any]], !nodes.isEmpty {
                frameTrees[backend] = trees.count
                trees.append(nodes)
                queue += nodes
            } else { crossSite.insert(backend) }
        }
        references.retain(nodes: Set(trees.flatMap { $0.compactMap { $0["backendDOMNodeId"] as? Int } }), document: document)
        var elements: [[String: Any]] = []
        var bytes = 0
        var truncated = false
        func emit(_ index: Int, depth: Int) throws {
            let nodes = trees[index]
            let byID = Dictionary(nodes.compactMap { node -> (String, [String: Any])? in
                guard let id = node["nodeId"] as? String else { return nil }; return (id, node)
            }, uniquingKeysWith: { first, _ in first })
            var suppressed: Set<String> = []
            var descendants: [String] = []
            for node in nodes {
                let role = (node["role"] as? [String: Any])?["value"] as? String ?? ""
                let editable = (node["properties"] as? [[String: Any]] ?? []).contains { $0["name"] as? String == "editable" }
                if editable || ["textbox", "searchbox", "combobox"].contains(role) { descendants += node["childIds"] as? [String] ?? [] }
            }
            while let id = descendants.popLast() {
                if suppressed.insert(id).inserted { descendants += byID[id]?["childIds"] as? [String] ?? [] }
            }
            for node in nodes where node["ignored"] as? Bool != true {
                if truncated { return }
                if let id = node["nodeId"] as? String, suppressed.contains(id) { continue }
                let role = (node["role"] as? [String: Any])?["value"] as? String ?? ""
                if ["InlineTextBox", "generic", "none", "RootWebArea"].contains(role) && index > 0 || ["InlineTextBox", "generic", "none"].contains(role) { continue }
                let name = (node["name"] as? [String: Any])?["value"] as? String ?? ""
                var row: [String: Any] = ["role": role, "name": String(name.prefix(500))]
                if depth > 0 { row["frame"] = depth }
                for property in node["properties"] as? [[String: Any]] ?? [] {
                    if let key = property["name"] as? String, ["checked", "selected", "expanded", "disabled", "focused", "required", "level"].contains(key),
                       let value = (property["value"] as? [String: Any])?["value"] { row[key] = value }
                }
                let backend = node["backendDOMNodeId"] as? Int
                if !["StaticText", "LineBreak"].contains(role), let backend, let ref = references.reference(node: backend, document: document) {
                    row["ref"] = ref
                    refInfo[ref] = (role, String(name.prefix(500)))
                }
                if let backend, crossSite.contains(backend) { row["crossSite"] = "Content of another site: use page_screenshot and x/y." }
                let keep = (!interactive || Self.interactiveRoles.contains(role))
                    && (needle.map { $0.isEmpty || name.lowercased().contains($0) || role.lowercased() == $0 } ?? true)
                if keep {
                    bytes += try JSONSerialization.data(withJSONObject: row).count
                    if elements.count >= 600 || bytes > 120_000 { truncated = true; return }
                    elements.append(row)
                }
                if let backend, let inner = frameTrees[backend] { try emit(inner, depth: depth + 1) }
            }
        }
        try emit(0, depth: 0)
        let after = try await cdp.frame()
        guard after["loaderId"] as? String == document else { throw MCPCDP.Failure(message: "Document changed during snapshot. Take a new snapshot.") }
        var result: [String: Any] = ["url": frame["url"] ?? "", "elements": elements, "truncated": truncated,
                                     "frames": trees.count - 1, "contentTrust": "untrusted", "document": document]
        if truncated { result["hint"] = "Cut off at 600 elements. Narrow it with interactive=true (controls and headings) or query (words of a name)." }
        return result
    }

    // MARK: Stale refs

    /// For a ref whose node is gone: the one element now on the page with the same role and name.
    func redrawn(_ ref: String, cdp: MCPCDP) async -> String? {
        guard let info = refInfo[ref], !info.name.isEmpty,
              let rows = try? await collect(cdp, interactive: false)["elements"] as? [[String: Any]] else { return nil }
        let same = rows.filter { $0["role"] as? String == info.role && $0["name"] as? String == info.name && $0["ref"] as? String != ref }
        return same.count == 1 ? same[0]["ref"] as? String : nil
    }

    // MARK: Changes after an action

    struct Before {
        let url: String
        let title: String
        let document: String
        let elements: [MCPChanges.Element]
        let network: Int
    }

    static func elements(_ rows: [[String: Any]]) -> [MCPChanges.Element] {
        rows.compactMap { row in
            guard let ref = row["ref"] as? String, let role = row["role"] as? String, role != "RootWebArea" else { return nil }
            let state = ["checked", "selected", "expanded", "disabled", "focused", "required"].compactMap { key in
                row[key].map { "\(key)=\($0)" } }.joined(separator: ", ")
            return MCPChanges.Element(ref: ref, role: role, name: row["name"] as? String ?? "", state: state)
        }
    }

    private func title(_ cdp: MCPCDP) async -> String {
        String(((try? await cdp.inspect("document.title")) as? String ?? "").prefix(500))
    }

    func before(_ cdp: MCPCDP) async -> Before? {
        guard let rows = try? await collect(cdp, interactive: true) else { return nil }
        startNetwork("watch", cdp: cdp)
        return Before(url: rows["url"] as? String ?? "", title: await title(cdp), document: rows["document"] as? String ?? "",
                      elements: Self.elements(rows["elements"] as? [[String: Any]] ?? []), network: networkSequence)
    }

    /// What changed since `before`: waits (at most 1.5 s) for the requests the action started and
    /// for a new document to load, then compares the interactive elements.
    func changes(since before: Before, cdp: MCPCDP) async -> [String: Any] {
        defer { stopNetwork("watch") }
        let clock = ContinuousClock()
        let deadline = clock.now.advanced(by: .milliseconds(1500))
        var unsettled = false
        while true {
            let pending = network.filter { ($0["seq"] as? Int ?? 0) > before.network && $0["state"] as? String == "pending" }
            let quiet = clock.now - lastNetworkEvent > .milliseconds(network.contains { ($0["seq"] as? Int ?? 0) > before.network } ? 120 : 50)
            let ready = (try? await cdp.inspect("document.readyState")) as? String ?? "loading"
            if pending.isEmpty, quiet, ready != "loading" { break }
            if clock.now >= deadline { unsettled = true; break }
            try? await Task.sleep(for: .milliseconds(50))
        }
        var out: [String: Any] = [:]
        guard let rows = try? await collect(cdp, interactive: true) else { return ["error": "The page's state after the action couldn't be read."] }
        let url = rows["url"] as? String ?? ""
        if url != before.url { out["url"] = ["from": before.url, "to": url] }
        let now = await title(cdp)
        if now != before.title { out["title"] = ["from": before.title, "to": now] }
        let after = Self.elements(rows["elements"] as? [[String: Any]] ?? [])
        if rows["document"] as? String != before.document {
            out["document"] = "new"
            out.merge(MCPChanges.diff(before: [], after: after, limit: 150)) { $1 }
        } else {
            out.merge(MCPChanges.diff(before: before.elements, after: after)) { $1 }
        }
        let writes = network.filter { ($0["seq"] as? Int ?? 0) > before.network && !["GET", "HEAD", "OPTIONS"].contains($0["method"] as? String ?? "") }
        if !writes.isEmpty { out["network"] = writes.prefix(20).map(Self.describe) }
        if unsettled { out["unsettled"] = "The page was still busy 1.5 s after the action; read it again to be sure." }
        if let site = MCPSiteNotes.site(url), url != before.url, MCPSiteNotes.site(before.url) != site,
           let notes = AgentNotes(browser.host.folder).read(site), !notes.isEmpty { out["notes"] = String(notes.prefix(1000)) }
        return out
    }

    // MARK: Network

    private var network: [[String: Any]] = []
    private var networkByID: [String: Int] = [:]
    private var networkSequence = 0
    private var networkDropped = 0
    private var networkUsers: Set<String> = []
    private var lastNetworkEvent = ContinuousClock.now

    /// The Network domain of Argo's own DevTools session (pages can't see it), on while a capture
    /// (page_network) or an action's watch needs it. Headers and bodies are never kept.
    func startNetwork(_ user: String, cdp: MCPCDP) {
        let first = networkUsers.isEmpty
        networkUsers.insert(user)
        if first { browser.sendDevToolsMethod("Network.enable", params: #"{"maxTotalBufferSize":0,"maxResourceBufferSize":0}"#) { _, _ in } }
    }

    func stopNetwork(_ user: String) {
        guard networkUsers.remove(user) != nil, networkUsers.isEmpty, !browser.isClosed else { return }
        browser.sendDevToolsMethod("Network.disable", params: "{}") { _, _ in }
    }

    private func networkEvent(_ method: String, _ object: [String: Any]) {
        guard let id = object["requestId"] as? String else { return }
        lastNetworkEvent = .now
        switch method {
        case "Network.requestWillBeSent":
            guard let request = object["request"] as? [String: Any] else { return }
            if let index = networkByID[id], let redirect = object["redirectResponse"] as? [String: Any], index < network.count {
                var statuses = network[index]["statuses"] as? [Int] ?? []
                if let status = redirect["status"] as? Int { statuses.append(status) }
                network[index]["statuses"] = statuses
                network[index]["url"] = MCPRedaction.url(request["url"] as? String ?? "")
                return
            }
            networkSequence += 1
            network.append(["seq": networkSequence, "method": request["method"] as? String ?? "GET",
                            "url": MCPRedaction.url(request["url"] as? String ?? ""), "type": object["type"] as? String ?? "Other",
                            "statuses": [Int](), "state": "pending"])
            if network.count > 1000 {
                network.removeFirst(network.count - 1000); networkDropped += 1
                networkByID = networkByID.compactMapValues { $0 >= 1 ? $0 - 1 : nil }
            }
            networkByID[id] = network.count - 1
        case "Network.responseReceived":
            guard let index = networkByID[id], index < network.count, let response = object["response"] as? [String: Any] else { return }
            network[index]["statuses"] = (network[index]["statuses"] as? [Int] ?? []) + [response["status"] as? Int ?? 0]
            network[index]["state"] = "answered"
        case "Network.loadingFinished":
            guard let index = networkByID[id], index < network.count else { return }
            if network[index]["state"] as? String == "pending" { network[index]["state"] = "answered" }
        case "Network.loadingFailed":
            guard let index = networkByID[id], index < network.count else { return }
            network[index]["state"] = object["canceled"] as? Bool == true ? "canceled" : "failed"
            network[index]["error"] = String((object["errorText"] as? String ?? "").prefix(200))
        default: break
        }
    }

    private static func describe(_ entry: [String: Any]) -> [String: Any] {
        var out: [String: Any] = ["method": entry["method"] ?? "", "url": entry["url"] ?? "", "type": entry["type"] ?? ""]
        let statuses = entry["statuses"] as? [Int] ?? []
        if !statuses.isEmpty { out["status"] = statuses.map(String.init).joined(separator: " → ") }
        let state = entry["state"] as? String ?? ""
        if state != "answered" { out["state"] = state }
        if let error = entry["error"] as? String, !error.isEmpty { out["error"] = error }
        return out
    }

    func networkLog(writesOnly: Bool, clear: Bool, cdp: MCPCDP) async -> [String: Any] {
        var note: String?
        if !networkUsers.contains("capture") {
            startNetwork("capture", cdp: cdp)
            note = "Capture started with this call; requests before it aren't in the log. Call again after acting."
        }
        let entries = network.filter { !writesOnly || !["GET", "HEAD", "OPTIONS"].contains($0["method"] as? String ?? "") }
        var out: [String: Any] = ["requests": entries.suffix(100).map(Self.describe), "count": entries.count, "contentTrust": "untrusted"]
        if entries.count > 100 { out["truncated"] = "Showing the last 100." }
        if networkDropped > 0 { out["dropped"] = networkDropped }
        if let note { out["note"] = note }
        if clear { network.removeAll(); networkByID.removeAll(); networkDropped = 0 }
        return out
    }

    private func wait(_ arguments: [String: Any], cdp: MCPCDP) async throws -> [String: Any] {
        // A failed/cancelled wait must not permanently fence subsequent inspection of this tab.
        defer { pendingNavigation = nil }
        let literal = String(decoding: try JSONSerialization.data(withJSONObject: arguments), as: UTF8.self)
        let expression = """
        (() => {
          const a = \(literal);
          if (document.readyState !== 'complete' || a.url && location.href !== a.url || a.text && !document.body?.innerText.includes(a.text)) return false;
          if (!a.selector) return true;
          const n = document.querySelector(a.selector), state = a.state || 'visible';
          if (state === 'attached') return !!n;
          if (state === 'detached') return !n;
          let visible = !!n && !!n.getClientRects().length;
          for (let p = n; p && visible; p = p.parentElement) { const s=getComputedStyle(p); visible=s.visibility==='visible' && Number(s.opacity)!==0; }
          return state === 'hidden' ? !visible : visible;
        })()
        """
        let clock = ContinuousClock()
        let deadline = clock.now.advanced(by: .milliseconds((arguments["timeoutMs"] as? Int) ?? 10000))
        repeat {
            try cdp.check()
            do {
                let current = try await cdp.frame()
                let navigationReady = pendingNavigation.map { current["loaderId"] as? String != $0.document || current["url"] as? String != $0.url } ?? true
                if navigationReady, try await cdp.inspect(expression) as? Bool == true {
                    pendingNavigation = nil
                    return try MCPCDP.content(["status": "matched"])
                }
            } catch {
                // Read-only observation may race a navigation; never retry a mutating command.
                let changing = ["Cannot find context", "Execution context was destroyed", "Cannot find default execution context", "Cannot find frame", "Main document unavailable"]
                guard changing.contains(where: error.localizedDescription.contains) else { throw error }
            }
            if clock.now >= deadline { break }
            try await Task.sleep(for: .milliseconds(100))
        } while clock.now < deadline
        throw MCPCDP.Failure(message: "Wait timed out; the requested page condition was not observed.")
    }
}
