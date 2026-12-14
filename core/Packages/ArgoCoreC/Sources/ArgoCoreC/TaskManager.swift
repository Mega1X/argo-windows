import ArgoCore
import Foundation

/// Open Task Manager (the Mac's Help ▸ Troubleshooting, which opens the engine's own task manager): what each of
/// Argo's processes is doing, with its memory and processor use, and End Process for one that can end. Windows has no
/// window of the engine's for it, so the window's page shows the engine's tasks (CefTaskManager) as these rows.
public enum TaskManager {
    /// A task as the engine reports it.
    public struct Task: Equatable, Sendable {
        public var id: Int64
        public var type: Int  // cef_task_type_t
        public var title: String
        public var cpu: Double  // percent of one processor
        public var processors: Int
        public var memory: Int64  // bytes, -1 for not known yet
        public var killable: Bool
    }

    /// A row of the page.
    public struct Row: Equatable, Sendable {
        public var id: Int64
        public var kind: String
        public var title: String
        public var memory: String
        public var cpu: String
        public var killable: Bool
    }

    /// cef_task_type_t's names, as the page shows them.
    static func kind(_ type: Int) -> String {
        switch type {
        case 1: "Browser"
        case 2: "GPU"
        case 4: "Utility"
        case 5: "Page"
        case 6: "Extension"
        case 7: "Guest"
        case 9: "Plugin"
        case 10: "Sandbox helper"
        case 11, 12, 13: "Worker"
        default: "Other"
        }
    }

    /// The engine's title without its kind in front ("Tab: Example Domain" is "Example Domain").
    static func title(_ title: String, kind: String) -> String {
        for prefix in ["Tab: ", "Subframe: ", "Utility: ", "Extension: ", "App: ", "Incognito Tab: ", "Service Worker: ",
                       "Dedicated Worker: ", "Shared Worker: ", "Prerender: ", "Back/Forward Cache: "]
        where title.hasPrefix(prefix) {
            let rest = String(title.dropFirst(prefix.count))
            return rest.isEmpty ? kind : rest
        }
        return title.isEmpty ? kind : title
    }

    /// Memory as the Mac's Activity Monitor writes it, 1000-based: "84.2 MB", "1.3 GB".
    static func memory(_ bytes: Int64) -> String {
        guard bytes >= 0 else { return "–" }
        let mb = Double(bytes) / 1_000_000
        if mb >= 1000 { return String(format: "%.1f GB", mb / 1000) }
        return String(format: "%.1f MB", mb)
    }

    static func cpu(_ percent: Double) -> String {
        String(format: "%.1f%%", max(0, percent))
    }

    /// The rows: the browser first, then the rest by memory, most first, then by title.
    public static func rows(_ tasks: [Task]) -> [Row] {
        tasks.sorted { a, b in
            if (a.type == 1) != (b.type == 1) { return a.type == 1 }
            if a.memory != b.memory { return a.memory > b.memory }
            return a.title < b.title
        }.map { t in
            let kind = kind(t.type)
            return Row(id: t.id, kind: kind, title: title(t.title, kind: kind), memory: memory(t.memory), cpu: cpu(t.cpu),
                       killable: t.killable && t.type != 1)
        }
    }

    /// The line under the heading: "6 processes, 412.0 MB".
    public static func summary(_ tasks: [Task]) -> String {
        let total = tasks.reduce(Int64(0)) { $0 + max(0, $1.memory) }
        return "\(tasks.count) \(tasks.count == 1 ? "process" : "processes"), \(memory(total))"
    }

    /// Tasks from "id\ttype\ttitle\tcpu\tprocessors\tmemory\tkillable" lines; lines that don't read are left out.
    public static func tasks(_ lines: String) -> [Task] {
        lines.split(separator: "\n").compactMap { line in
            let p = line.split(separator: "\t", omittingEmptySubsequences: false).map(String.init)
            guard p.count == 7, let id = Int64(p[0]), let type = Int(p[1]), let cpu = Double(p[3]),
                  let processors = Int(p[4]), let memory = Int64(p[5]) else { return nil }
            return Task(id: id, type: type, title: p[2].replacingOccurrences(of: "\r", with: ""), cpu: cpu,
                        processors: processors, memory: memory, killable: p[6] == "1")
        }
    }

    /// The summary, then a row a line: "id\tkind\ttitle\tmemory\tcpu\tkillable (1/0)".
    public static func lines(_ input: String) -> String {
        let read = tasks(input)
        return ([summary(read)] + rows(read).map { r in
            "\(r.id)\t\(r.kind)\t\(r.title)\t\(r.memory)\t\(r.cpu)\t\(r.killable ? 1 : 0)"
        }).joined(separator: "\n")
    }
}

/// Open Task Manager (ABI 65): the page's summary and rows for the engine's tasks, as TaskManager.lines.
@_cdecl("argo_core_task_manager_rows")
public func argo_core_task_manager_rows(_ tasks: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(TaskManager.lines(string(tasks)))
}
