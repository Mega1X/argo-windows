import ArgoCore
import Foundation

/// The Mac's tools as Windows offers them: the ones it can't do yet left out, and the rest described with Windows' keys.
enum AgentTools {
    /// Not on Windows yet: windowless pages and what needs them, and choosing files.
    static let missing: Set<String> = ["page_download", "download_status", "download_cancel", "page_upload"]
    /// Arguments Windows doesn't take, by tool: those that belong to these, and a tab's move to another space, which
    /// opens its page again there under another id.
    static let missingArguments: [String: Set<String>] = ["tab_open": ["windowless", "splitWith"], "tab_move": ["space"]]

    private static let words: [(String, String)] = [
        (" Pass splitWith to tab_open to add a pane beside an existing tab; the returned tabId works with the page tools.", ""),
        (", plus this connection's windowless pages", ""),
        (" splitWith (a tabId from tabs_list) creates or extends a split beside that tab; the new pane inherits its space, and the returned tabId works with page tools. If the target is currently visible in a window, select=true is required before its view changes. select=true focuses the new tab or pane;", " select=true shows the new tab;"),
        (" windowless=true instead makes a hidden 1280x800 page outside the sidebar (max eight) that closes on disconnect, has no extensions and is needed only for page_download; it cannot be combined with splitWith. Returns tabId; with splitWith, also splitId and paneTabIds.", " Returns tabId."),
        (" like a drag: to another space (space name), to its favorites", " like a drag: to its space's favorites"),
        ("⌘-clicked", "Ctrl-clicked"),
        ("modifiers like Meta or Shift+Alt", "modifiers like Control or Shift+Alt"),
        ("so key k with Meta is ⌘K. Editing shortcuts (⌘A, ⌘Z, ⌥⌫) run as the Mac does.", "so key k with Control is Ctrl+K. This is Windows: shortcuts use Control, not Meta."),
        (" No local file drag; use page_upload.", " No local file drag."),
        ("Settings ▸ Advanced ▸", "Settings ▸ Agents in Argo ▸"),
    ]

    static func reworded(_ text: String) -> String { words.reduce(text) { $0.replacingOccurrences(of: $1.0, with: $1.1) } }

    /// An answer to `initialize` or `tools/list` as Windows gives it.
    static func adapted(_ reply: Data) -> Data {
        guard var object = (try? JSONSerialization.jsonObject(with: reply)) as? [String: Any], var result = object["result"] as? [String: Any] else { return reply }
        if let text = result["instructions"] as? String { result["instructions"] = reworded(text) }
        if let tools = result["tools"] as? [[String: Any]] {
            result["tools"] = tools.map { tool -> [String: Any] in
                var tool = tool
                tool["description"] = reworded(tool["description"] as? String ?? "")
                if let missing = missingArguments[tool["name"] as? String ?? ""], var schema = tool["inputSchema"] as? [String: Any],
                   let properties = schema["properties"] as? [String: Any] {
                    schema["properties"] = properties.filter { !missing.contains($0.key) }
                    tool["inputSchema"] = schema
                }
                return tool
            }
        }
        object["result"] = result
        return (try? JSONSerialization.data(withJSONObject: object, options: [.sortedKeys])) ?? reply
    }

    /// The pill's words, keys written as Windows does.
    static func activity(agent: String, tool: String, arguments: [String: Any], target: String?, site: String?) -> String {
        let text = MCPAgentPresence.activity(agent: agent, tool: tool, arguments: arguments, target: target, site: site)
        guard tool == "page_press" else { return text }
        return [("⌃", "Ctrl+"), ("⌥", "Alt+"), ("⇧", "Shift+"), ("⌘", "Win+")].reduce(text) { $0.replacingOccurrences(of: $1.0, with: $1.1) }
    }
}
