import ArgoCore
import Foundation

/// Settings ▸ Shortcuts on Windows: the Mac's keybindings.json editor (KeyBindingOverrides) for keys a PC has. The
/// shell names its actions with the keys they come with; every command of the bar can have keys too. What the person
/// changed is in shortcuts.json beside settings.json, on this PC only: the Mac's file holds the Mac's keys.
public enum ShortcutEditor {
    /// One press: a key by its Windows virtual-key code, with the modifiers held.
    public struct Chord: Hashable, Sendable {
        public var ctrl = false, shift = false, alt = false
        public var key: Int

        /// Ctrl 1, Shift 2, Alt 4: how the page and the shell give them.
        var modifiers: Int { (ctrl ? 1 : 0) | (shift ? 2 : 0) | (alt ? 4 : 0) }

        init(modifiers: Int, key: Int) {
            ctrl = modifiers & 1 != 0
            shift = modifiers & 2 != 0
            alt = modifiers & 4 != 0
            self.key = key
        }

        /// The keys as a keyboard names them, in the order they're pressed.
        var caps: [String] {
            (ctrl ? ["Ctrl"] : []) + (alt ? ["Alt"] : []) + (shift ? ["Shift"] : []) + [ShortcutEditor.names[key] ?? "?"]
        }
        /// "Ctrl+Shift+T": how shortcuts.json holds it.
        var text: String { caps.joined(separator: "+") }

        init?(text: String) {
            var rest = Substring(text)
            var modifiers = 0
            var found = true
            while found {
                found = false
                for (word, bit) in [("Ctrl+", 1), ("Shift+", 2), ("Alt+", 4)] where rest.hasPrefix(word) {
                    rest = rest.dropFirst(word.count)
                    modifiers |= bit
                    found = true
                }
            }
            guard let key = ShortcutEditor.keys[String(rest)] else { return nil }
            self.init(modifiers: modifiers, key: key)
        }
    }

    static let names: [Int: String] = {
        var names: [Int: String] = [
            8: "Backspace", 9: "Tab", 13: "Enter", 32: "Space", 33: "Page Up", 34: "Page Down", 35: "End", 36: "Home",
            37: "Left", 38: "Up", 39: "Right", 40: "Down", 45: "Insert", 46: "Delete", 106: "Num *", 107: "Num +",
            109: "Num -", 110: "Num .", 111: "Num /", 186: ";", 187: "=", 188: ",", 189: "-", 190: ".", 191: "/", 192: "`",
            219: "[", 220: "\\", 221: "]", 222: "'",
        ]
        for code in Array(48...57) + Array(65...90) { names[code] = String(UnicodeScalar(UInt8(code))) }
        for n in 0...9 { names[96 + n] = "Num \(n)" }
        for n in 1...24 { names[111 + n] = "F\(n)" }
        return names
    }()
    static let keys = Dictionary(names.map { ($0.value, $0.key) }, uniquingKeysWith: { a, _ in a })

    /// Why Argo can't have these keys, nil when it can.
    static func refusal(_ chord: Chord) -> String? {
        guard names[chord.key] != nil else { return "That key can’t be used in a shortcut." }
        let function = (112...135).contains(chord.key)
        if !chord.ctrl && !chord.alt && !function { return "Hold Ctrl or Alt with that key." }
        let windows: Set<Chord> = Set([(4, 115), (4, 9), (6, 9), (5, 9), (7, 9), (4, 32), (5, 46), (4, 13)].map { Chord(modifiers: $0.0, key: $0.1) })
        if windows.contains(chord) { return "Windows keeps \(chord.text) for itself." }
        if chord.modifiers == 1, [65, 67, 86, 88, 90].contains(chord.key) { return "\(chord.text) edits text in every app." }
        return nil
    }

    public struct Action: Equatable, Sendable {
        public var id: String
        public var name: String
        public var defaults: [Chord]
        public var chords: [Chord]
        public var custom = false
        /// The page has its keys first, and Argo takes them only when it leaves them (ShortcutPriority.preferWebsites).
        public var websites = false
    }

    struct Stored: Codable, Equatable {
        /// Nil: the keys it comes with.
        var keys: [String]?
        var websites: Bool?
    }

    static func stored(_ json: String?) -> [String: Stored] {
        json.flatMap { try? JSONDecoder().decode([String: Stored].self, from: Data($0.utf8)) } ?? [:]
    }

    /// `shell`'s actions, "id<TAB>name<TAB>modifiers,key modifiers,key" to a line, then the bar's commands they lack,
    /// with the person's keys. Keys the person gave one action are taken from any other that came with them.
    static func actions(_ shell: String, _ stored: [String: Stored]) -> [Action] {
        var list = shell.split(whereSeparator: { $0 == "\n" }).compactMap { line -> Action? in
            let parts = line.split(separator: "\t", omittingEmptySubsequences: false).map(String.init)
            guard parts.count == 3 else { return nil }
            let chords = parts[2].split(separator: " ").compactMap { pair -> Chord? in
                let n = pair.split(separator: ",").compactMap { Int($0) }
                return n.count == 2 ? Chord(modifiers: n[0], key: n[1]) : nil
            }
            return Action(id: parts[0], name: parts[1], defaults: chords, chords: chords)
        }
        let had = Set(list.map(\.id))
        list += CommandBar.commands.filter { !had.contains($0.id) }.map { Action(id: $0.id, name: $0.name, defaults: [], chords: []) }
        var taken = Set<Chord>()
        for i in list.indices {
            guard let own = stored[list[i].id] else { continue }
            list[i].websites = own.websites == true
            guard let keys = own.keys else { continue }
            list[i].custom = true
            list[i].chords = keys.compactMap(Chord.init(text:)).filter { refusal($0) == nil && taken.insert($0).inserted }
        }
        for i in list.indices where !list[i].custom { list[i].chords.removeAll { taken.contains($0) } }
        return list
    }

    /// "id<TAB>modifiers,key modifiers,key<TAB>1 when websites come first<TAB>Ctrl|T" (the first keys' caps) for each
    /// action with keys: what the shell listens for and names in its hints.
    public static func lines(shell: String, json: String?) -> String {
        actions(shell, stored(json)).filter { !$0.chords.isEmpty }.map { a in
            "\(a.id)\t\(a.chords.map { "\($0.modifiers),\($0.key)" }.joined(separator: " "))\t\(a.websites ? "1" : "")\t\(a.chords[0].caps.joined(separator: "|"))"
        }.joined(separator: "\n")
    }

    /// What the page shows: each action's place in the list, its name, its keys, whether they were changed, and who has
    /// them first.
    public static func state(shell: String, json: String?, note: String = "") -> String {
        let rows = actions(shell, stored(json)).enumerated().map { i, a -> [String: Any] in
            ["i": i, "name": a.name, "keys": a.chords.map(\.caps), "custom": a.custom, "websites": a.websites]
        }
        let state: [String: Any] = ["actions": rows, "note": note]
        guard let data = try? JSONSerialization.data(withJSONObject: state, options: [.sortedKeys]) else { return "{}" }
        return String(decoding: data, as: UTF8.self)
    }

    /// shortcuts.json after the page's change, nil for none, and what to tell the person. `value` begins with the
    /// action's place: "set" "<i>x<modifiers>x<key>", "remove" and "reset" "<i>", "websites" "<i>x<0 or 1>"; "resetAll".
    public static func changing(_ key: String, _ value: String, shell: String, json: String?) -> (json: String?, note: String) {
        var stored = stored(json)
        if key == "resetAll" { return (written([:]), "Every shortcut is back as it was.") }
        let list = actions(shell, stored)
        let numbers = value.split(separator: "x", omittingEmptySubsequences: false).map { Int($0) ?? -1 }
        guard let at = numbers.first, list.indices.contains(at) else { return (nil, "") }
        let action = list[at]
        var own = stored[action.id] ?? Stored()
        var note = ""
        /// The keys leave the other actions the person gave them to; the ones that came with them lose them in `actions`.
        func take(_ chords: [Chord]) {
            for other in list where other.id != action.id && other.custom {
                guard other.chords.contains(where: chords.contains) else { continue }
                stored[other.id]?.keys = other.chords.filter { !chords.contains($0) }.map(\.text)
            }
        }
        switch key {
        case "set":
            guard numbers.count == 3, (0...7).contains(numbers[1]) else { return (nil, "") }
            let chord = Chord(modifiers: numbers[1], key: numbers[2])
            if let why = refusal(chord) { return (nil, why) }
            if let other = list.first(where: { $0.id != action.id && $0.chords.contains(chord) }) {
                note = "\(chord.text) was \(other.name)’s."
            }
            take([chord])
            own.keys = [chord.text]
        case "remove": own.keys = []
        case "reset":
            take(action.defaults)
            own = Stored()
        case "websites":
            guard numbers.count == 2, numbers[1] == 0 || numbers[1] == 1 else { return (nil, "") }
            own.websites = numbers[1] == 1 ? true : nil
        default: return (nil, "")
        }
        stored[action.id] = own == Stored() ? nil : own
        return (written(stored), note)
    }

    private static func written(_ stored: [String: Stored]) -> String? {
        let encoder = JSONEncoder()
        encoder.outputFormatting = [.prettyPrinted, .sortedKeys, .withoutEscapingSlashes]
        return (try? encoder.encode(stored)).map { String(decoding: $0, as: UTF8.self) }
    }
}

/// The keys the shell listens for (ABI 99), from its own actions and shortcuts.json's text (NULL: none).
@_cdecl("argo_core_shortcuts")
public func argo_core_shortcuts(_ shell: UnsafePointer<CChar>?, _ json: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(ShortcutEditor.lines(shell: string(shell), json: json.map { String(cString: $0) }))
}

/// The editor page's state, with `note` to show.
@_cdecl("argo_core_shortcuts_state")
public func argo_core_shortcuts_state(_ shell: UnsafePointer<CChar>?, _ json: UnsafePointer<CChar>?,
                                      _ note: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(ShortcutEditor.state(shell: string(shell), json: json.map { String(cString: $0) }, note: string(note)))
}

/// A change from the page: the note's text, a line break, then shortcuts.json's new text (empty when nothing changed).
@_cdecl("argo_core_shortcuts_change")
public func argo_core_shortcuts_change(_ shell: UnsafePointer<CChar>?, _ json: UnsafePointer<CChar>?, _ key: UnsafePointer<CChar>?,
                                       _ value: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let change = ShortcutEditor.changing(string(key), string(value), shell: string(shell), json: json.map { String(cString: $0) })
    return returned("\(change.note)\n\(change.json ?? "")")
}
