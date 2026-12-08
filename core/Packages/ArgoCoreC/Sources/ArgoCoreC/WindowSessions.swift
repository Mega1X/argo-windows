import ArgoCore
import Foundation

/// The open windows, kept as the Mac keeps them: windows.json's `windows` (WindowPrefs, one WindowSession each), and
/// reopened at launch while Settings ▸ Advanced ▸ "When opening Argo, restore windows from previous session" is on
/// (AppSettings.restoreWindows, on by default; off, one window comes back, as SidebarStore.keepOnlyActiveWindow
/// leaves it). The first window is the one in front, as the Mac shows them (AppDelegate: the first comes up last).
///
/// The Mac's frame is AppKit's, "{{x, y}, {width, height}}" with y measured up from the bottom of the main display;
/// Windows' is measured down from its top. `primaryHeight` is the main display's height, which turns one into the
/// other. A space shows in one window at a time on Windows, so a window whose space an earlier one has takes the
/// first space no window has, and is left out when there is none.
public enum WindowSessions {
    /// A frame on Windows' screen: the top left corner and the size, in the units the shell lays windows out in.
    public struct Frame: Equatable, Sendable {
        public var x: Double
        public var y: Double
        public var width: Double
        public var height: Double

        public init(x: Double, y: Double, width: Double, height: Double) {
            self.x = x
            self.y = y
            self.width = width
            self.height = height
        }
    }

    public struct Window: Equatable, Sendable {
        public var id: UUID
        /// The space it shows; nil when windows.json named none the sidebar still has.
        public var space: UUID?
        public var frame: Frame?
        public var sidebarVisible: Bool
        /// Windows' own: the window filled the screen. The Mac doesn't read it, and keeps it while it saves the file.
        public var maximized: Bool

        public init(id: UUID = UUID(), space: UUID?, frame: Frame? = nil, sidebarVisible: Bool = true, maximized: Bool = false) {
            self.id = id
            self.space = space
            self.frame = frame
            self.sidebarVisible = sidebarVisible
            self.maximized = maximized
        }
    }

    /// The windows to open at launch, the one in front first: never none. `spaces` are the sidebar's, in order.
    public static func restore(windowsJSON: String?, settingsJSON: String?, spaces: [UUID], primaryHeight: Double) -> [Window] {
        let prefs = windowsJSON.flatMap { try? Store.decoder.decode(WindowPrefs.self, from: Data($0.utf8)) }
        let raw = rawWindows(windowsJSON)
        var saved = (prefs?.windows ?? []).filter { !$0.isIncognito }
        if !settingsLoaded(settingsJSON).settings.restoreWindows { saved = Array(saved.prefix(1)) }
        var taken = Set<UUID>()
        var out: [Window] = []
        for session in saved {
            var space = session.focusedSpaceID.flatMap { spaces.contains($0) && !taken.contains($0) ? $0 : nil }
            if space == nil { space = spaces.first { !taken.contains($0) } }
            guard let space else { continue }
            taken.insert(space)
            let maximized = raw.first { ($0["id"] as? String).flatMap(UUID.init(uuidString:)) == session.id }?["maximized"] as? Bool
            // A file from before windows were kept (Hide Sidebar's alone) has the sidebar as new windows open.
            let sidebar = raw.isEmpty ? prefs?.sidebarVisibleInNewWindows ?? session.sidebarVisible : session.sidebarVisible
            out.append(Window(id: session.id, space: space, frame: session.frame.flatMap { frame($0, primaryHeight: primaryHeight) },
                              sidebarVisible: sidebar, maximized: maximized ?? false))
        }
        if out.isEmpty {
            out.append(Window(space: spaces.first, sidebarVisible: prefs?.sidebarVisibleInNewWindows ?? true))
        }
        return out
    }

    /// `json` (nil: none yet) with `windows` holding these, the one in front first, and every other key kept. A
    /// window the file already has keeps what Windows doesn't manage (its selected tab in each space, full screen).
    public static func setting(_ windows: [Window], primaryHeight: Double, in json: String?) -> String {
        var object: [String: Any] = [:]
        if let json, let read = try? JSONSerialization.jsonObject(with: Data(json.utf8)) as? [String: Any] { object = read }
        let raw = rawWindows(json)
        object["windows"] = windows.map { window -> [String: Any] in
            var entry = raw.first { ($0["id"] as? String).flatMap(UUID.init(uuidString:)) == window.id }
                ?? ["selectedTabPerSpace": [Any](), "fullScreen": false, "isIncognito": false]
            entry["id"] = window.id.uuidString
            if let space = window.space { entry["focusedSpaceID"] = space.uuidString } else { entry.removeValue(forKey: "focusedSpaceID") }
            if let frame = window.frame { entry["frame"] = macFrame(frame, primaryHeight: primaryHeight) }
            entry["sidebarVisible"] = window.sidebarVisible
            entry["maximized"] = window.maximized
            return entry
        }
        guard let data = try? JSONSerialization.data(withJSONObject: object, options: [.prettyPrinted, .sortedKeys]) else {
            return json ?? "{}"
        }
        return String(decoding: data, as: UTF8.self)
    }

    static func rawWindows(_ json: String?) -> [[String: Any]] {
        guard let json, let object = try? JSONSerialization.jsonObject(with: Data(json.utf8)) as? [String: Any] else { return [] }
        return object["windows"] as? [[String: Any]] ?? []
    }

    /// AppKit's "{{x, y}, {width, height}}" on Windows' screen; nil for text that isn't one, or no size.
    public static func frame(_ text: String, primaryHeight: Double) -> Frame? {
        let numbers = text.split(whereSeparator: { !"0123456789.-eE".contains($0) }).compactMap { Double($0) }
        guard numbers.count == 4, numbers[2] > 0, numbers[3] > 0 else { return nil }
        return Frame(x: numbers[0], y: primaryHeight - numbers[1] - numbers[3], width: numbers[2], height: numbers[3])
    }

    /// The frame as the Mac writes it (NSStringFromRect).
    public static func macFrame(_ frame: Frame, primaryHeight: Double) -> String {
        func n(_ v: Double) -> String { v == v.rounded() ? String(Int(v)) : String(v) }
        return "{{\(n(frame.x)), \(n(primaryHeight - frame.y - frame.height))}, {\(n(frame.width)), \(n(frame.height))}}"
    }

    /// One line per window, "id<TAB>space<TAB>x<TAB>y<TAB>width<TAB>height<TAB>sidebar<TAB>maximized" (the frame's four
    /// empty for none; sidebar and maximized "1" or "0"): the C interface's form.
    public static func lines(_ windows: [Window]) -> String {
        func n(_ v: Double) -> String { v == v.rounded() ? String(Int(v)) : String(v) }
        return windows.map { w in
            let frame = w.frame.map { [n($0.x), n($0.y), n($0.width), n($0.height)] } ?? ["", "", "", ""]
            return ([w.id.uuidString, w.space?.uuidString ?? ""] + frame + [w.sidebarVisible ? "1" : "0", w.maximized ? "1" : "0"])
                .joined(separator: "\t")
        }.joined(separator: "\n")
    }

    /// The windows in `lines`' form; a line without an id is skipped.
    public static func parse(_ text: String) -> [Window] {
        text.split(whereSeparator: { $0 == "\n" || $0 == "\r\n" }).compactMap { line in
            let p = line.split(separator: "\t", omittingEmptySubsequences: false).map(String.init)
            guard p.count >= 8, let id = UUID(uuidString: p[0]) else { return nil }
            let numbers = p[2...5].compactMap { Double($0) }
            let frame = numbers.count == 4 && numbers[2] > 0 && numbers[3] > 0
                ? Frame(x: numbers[0], y: numbers[1], width: numbers[2], height: numbers[3]) : nil
            return Window(id: id, space: UUID(uuidString: p[1]), frame: frame, sidebarVisible: p[6] != "0", maximized: p[7] == "1")
        }
    }
}

/// The windows to open at launch (ABI 36), as WindowSessions.lines: windows.json's and settings.json's text (NULL:
/// none), the sidebar's space ids one a line, and the main display's height.
@_cdecl("argo_core_windows_restore")
public func argo_core_windows_restore(_ windows: UnsafePointer<CChar>?, _ settings: UnsafePointer<CChar>?,
                                      _ spaces: UnsafePointer<CChar>?, _ primaryHeight: Double) -> UnsafeMutablePointer<CChar> {
    let ids = string(spaces).split(whereSeparator: { $0 == "\n" }).compactMap { UUID(uuidString: String($0)) }
    return returned(WindowSessions.lines(WindowSessions.restore(windowsJSON: windows.map { String(cString: $0) },
                                                                 settingsJSON: settings.map { String(cString: $0) },
                                                                 spaces: ids, primaryHeight: primaryHeight)))
}

/// windows.json's text (NULL: none) with the open windows, given as WindowSessions.lines, the one in front first.
@_cdecl("argo_core_windows_set_open")
public func argo_core_windows_set_open(_ json: UnsafePointer<CChar>?, _ windows: UnsafePointer<CChar>?,
                                       _ primaryHeight: Double) -> UnsafeMutablePointer<CChar> {
    returned(WindowSessions.setting(WindowSessions.parse(string(windows)), primaryHeight: primaryHeight,
                                    in: json.map { String(cString: $0) }))
}
