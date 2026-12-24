import Foundation
import Testing
@testable import ArgoCoreC

@Suite struct ShortcutEditorTests {
    typealias Chord = ShortcutEditor.Chord
    let shell = "newTab\tNew Tab\t1,84\nfind\tFind\t1,70 0,114\ndevTools\tDeveloper Tools\t0,123 5,73"

    func place(_ id: String, _ json: String? = nil) -> Int {
        ShortcutEditor.actions(shell, ShortcutEditor.stored(json)).firstIndex { $0.id == id }!
    }
    func keys(_ id: String, _ json: String?) -> [String] {
        ShortcutEditor.actions(shell, ShortcutEditor.stored(json)).first { $0.id == id }!.chords.map(\.text)
    }
    func change(_ key: String, _ value: String, _ json: String?) -> (json: String?, note: String) {
        ShortcutEditor.changing(key, value, shell: shell, json: json)
    }

    @Test func chordsReadBackAsWritten() {
        for text in ["Ctrl+T", "Ctrl+Alt+Shift+=", "F12", "Ctrl+Num +", "Alt+Page Down", "Ctrl+,", "Shift+F3", "Ctrl+\\"] {
            #expect(Chord(text: text)?.text == text)
        }
        #expect(Chord(text: "Ctrl+Shift+T") == Chord(modifiers: 3, key: 84))
        #expect(Chord(text: "Ctrl+") == nil && Chord(text: "Win+T") == nil && Chord(text: "") == nil)
    }

    @Test func untouchedTheShellsOwnKeysStand() {
        #expect(ShortcutEditor.lines(shell: shell, json: nil) == "newTab\t1,84\t\tCtrl|T\nfind\t1,70 0,114\t\tCtrl|F\ndevTools\t0,123 5,73\t\tF12")
        #expect(ShortcutEditor.lines(shell: shell, json: "{ half") == ShortcutEditor.lines(shell: shell, json: nil))
        #expect(ShortcutEditor.actions(shell, [:]).filter { $0.id == "newTab" }.count == 1)
    }

    @Test func aCommandWithoutKeysGetsSome() throws {
        let json = try #require(change("set", "\(place("newSpace"))x7x83", nil).json)
        #expect(keys("newSpace", json) == ["Ctrl+Alt+Shift+S"])
        #expect(ShortcutEditor.lines(shell: shell, json: json).contains("newSpace\t7,83\t"))
    }

    @Test func newKeysReplaceTheOldAndLeaveTheirOwner() throws {
        let set = change("set", "\(place("newTab"))x1x70", nil)
        #expect(set.note == "Ctrl+F was Find’s.")
        var json = try #require(set.json)
        #expect(keys("newTab", json) == ["Ctrl+F"] && keys("find", json) == ["F3"])
        // Given on, they leave the one that had been given them.
        json = try #require(change("set", "\(place("quit"))x1x70", json).json)
        #expect(keys("quit", json) == ["Ctrl+F"] && keys("newTab", json).isEmpty)
        // Find back as it came takes them again.
        json = try #require(change("reset", "\(place("find"))", json).json)
        #expect(keys("find", json) == ["Ctrl+F", "F3"] && keys("quit", json).isEmpty)
        json = try #require(change("reset", "\(place("newTab"))", json).json)
        #expect(keys("newTab", json) == ["Ctrl+T"])
        #expect(change("resetAll", "1", json).json == "{\n\n}" || change("resetAll", "1", json).json == "{}")
    }

    @Test func keysCanGo() throws {
        let json = try #require(change("remove", "\(place("devTools"))", nil).json)
        #expect(keys("devTools", json).isEmpty)
        #expect(!ShortcutEditor.lines(shell: shell, json: json).contains("devTools"))
    }

    @Test func keysArgoCantHave() {
        for (value, says) in [("0x84", "Hold Ctrl or Alt"), ("2x84", "Hold Ctrl or Alt"), ("4x115", "Windows keeps Alt+F4"),
                              ("5x46", "Windows keeps"), ("1x67", "edits text"), ("1x255", "can’t be used"), ("1x27", "can’t be used")] {
            let set = change("set", "0x\(value)", nil)
            #expect(set.json == nil && set.note.contains(says), "\(value): \(set.note)")
        }
        for value in ["0x112", "2x114", "1x84", "4x84", "3x67"] { #expect(change("set", "0x\(value)", nil).json != nil) }
        for (key, value) in [("set", "999x1x84"), ("set", "0x9x84"), ("set", "x"), ("nope", "0"), ("websites", "0x2")] {
            #expect(change(key, value, nil).json == nil)
        }
    }

    @Test func websitesFirst() throws {
        let json = try #require(change("websites", "\(place("find"))x1", nil).json)
        #expect(ShortcutEditor.lines(shell: shell, json: json).contains("find\t1,70 0,114\t1"))
        #expect(!ShortcutEditor.actions(shell, ShortcutEditor.stored(json)).first { $0.id == "find" }!.custom)
        #expect(try #require(change("websites", "\(place("find"))x0", json).json).contains("find") == false)
    }

    @Test func thePageAndTheBar() {
        #expect(ShortcutEditor.state(shell: shell, json: nil, note: "Hi").contains(#""note":"Hi""#))
        #expect(CommandBar.rows(for: "change keyboard shortcuts", tabs: [], shown: nil, history: [], engine: .google).rows.first?.url == "editShortcuts")
        #expect(CommandBar.rows(for: "keyboard shortcuts", tabs: [], shown: nil, history: [], engine: .google).rows.first?.url == "essentialShortcuts")
        #expect(SettingsPage.rows(nil).contains { $0.key == "shortcutsOpen" })
    }
}
