import ArgoCore
import Foundation
import Testing

@testable import ArgoCoreC

struct WindowSessionsTests {
    let a = UUID(uuidString: "A0000000-0000-0000-0000-000000000001")!
    let b = UUID(uuidString: "A0000000-0000-0000-0000-000000000002")!
    let c = UUID(uuidString: "A0000000-0000-0000-0000-000000000003")!
    let w1 = UUID(uuidString: "F0000000-0000-0000-0000-000000000001")!
    let w2 = UUID(uuidString: "F0000000-0000-0000-0000-000000000002")!

    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    /// The Mac's own windows.json (ArgoCore's Fixtures/Model/input/windows.json).
    var macFile: String {
        #"""
        {
          "sidebarWidth": 280, "expandedFolders": ["D0000000-0000-0000-0000-000000000002"],
          "windows": [
            {"id": "F0000000-0000-0000-0000-000000000001", "focusedSpaceID": "A0000000-0000-0000-0000-000000000001",
             "selectedTabPerSpace": ["A0000000-0000-0000-0000-000000000001", "D0000000-0000-0000-0000-000000000009"],
             "frame": "{{100, 100}, {1400, 880}}", "sidebarVisible": false, "fullScreen": true},
            {"id": "F0000000-0000-0000-0000-000000000002", "focusedSpaceID": "A0000000-0000-0000-0000-000000000002"}
          ]
        }
        """#
    }

    @Test func everyWindowOfTheMacsFileComesBackOnItsSpace() {
        let windows = WindowSessions.restore(windowsJSON: macFile, settingsJSON: nil, spaces: [a, b], primaryHeight: 1080)
        #expect(windows.map(\.id) == [w1, w2])
        #expect(windows.map(\.space) == [a, b])
        // AppKit's y counts up from the bottom of the main display: 1080 - 100 - 880 from the top.
        #expect(windows[0].frame == WindowSessions.Frame(x: 100, y: 100, width: 1400, height: 880))
        #expect(windows[0].sidebarVisible == false)
        #expect(windows[1].frame == nil && windows[1].sidebarVisible)
    }

    @Test func framesGoBackAsTheMacWritesThem() {
        let frame = WindowSessions.Frame(x: 40, y: 60, width: 1280, height: 820)
        let text = WindowSessions.macFrame(frame, primaryHeight: 1440)
        #expect(text == "{{40, 560}, {1280, 820}}")
        #expect(WindowSessions.frame(text, primaryHeight: 1440) == frame)
        #expect(WindowSessions.frame("{{1, 2}, {0, 0}}", primaryHeight: 900) == nil)
        #expect(WindowSessions.frame("nonsense", primaryHeight: 900) == nil)
    }

    @Test func aSpaceShowsInOneWindowOnly() {
        let json = #"{"windows": [{"id": "\#(w1)", "focusedSpaceID": "\#(a)"}, {"id": "\#(w2)", "focusedSpaceID": "\#(a)"}]}"#
        // The second window takes the first space no window has.
        #expect(WindowSessions.restore(windowsJSON: json, settingsJSON: nil, spaces: [a, b, c], primaryHeight: 900).map(\.space) == [a, b])
        // With none free, it stays closed.
        #expect(WindowSessions.restore(windowsJSON: json, settingsJSON: nil, spaces: [a], primaryHeight: 900).map(\.id) == [w1])
    }

    @Test func aWindowWhoseSpaceWentShowsAnother() {
        let json = #"{"windows": [{"id": "\#(w1)", "focusedSpaceID": "\#(c)"}]}"#
        #expect(WindowSessions.restore(windowsJSON: json, settingsJSON: nil, spaces: [a, b], primaryHeight: 900).map(\.space) == [a])
    }

    @Test func withRestoreOffOneWindowComesBack() {
        let windows = WindowSessions.restore(windowsJSON: macFile, settingsJSON: #"{"restoreWindows": false}"#, spaces: [a, b],
                                             primaryHeight: 1080)
        #expect(windows.map(\.id) == [w1])
    }

    @Test func noFileOpensOneWindowOnTheFirstSpace() {
        let windows = WindowSessions.restore(windowsJSON: nil, settingsJSON: nil, spaces: [a, b], primaryHeight: 900)
        #expect(windows.count == 1 && windows[0].space == a && windows[0].frame == nil && windows[0].sidebarVisible)
        // Hidden with Ctrl+S last time: the new window opens without it, as before.
        let hidden = WindowSessions.restore(windowsJSON: #"{"sidebarVisibleInNewWindows": false}"#, settingsJSON: nil, spaces: [a],
                                            primaryHeight: 900)
        #expect(hidden.count == 1 && !hidden[0].sidebarVisible)
    }

    @Test func savingKeepsWhatWindowsDoesntManage() throws {
        let open = [WindowSessions.Window(id: w2, space: c, frame: .init(x: 0, y: 0, width: 800, height: 600), maximized: true),
                    WindowSessions.Window(id: w1, space: a, frame: .init(x: 100, y: 100, width: 1400, height: 880), sidebarVisible: false)]
        let saved = WindowSessions.setting(open, primaryHeight: 1080, in: macFile)
        let object = try #require(try JSONSerialization.jsonObject(with: Data(saved.utf8)) as? [String: Any])
        #expect(object["sidebarWidth"] as? Int == 280)
        #expect(object["expandedFolders"] as? [String] == ["D0000000-0000-0000-0000-000000000002"])
        let windows = try #require(object["windows"] as? [[String: Any]])
        #expect(windows.map { $0["id"] as? String } == [w2.uuidString, w1.uuidString])
        #expect(windows[0]["frame"] as? String == "{{0, 480}, {800, 600}}" && windows[0]["maximized"] as? Bool == true)
        #expect(windows[1]["fullScreen"] as? Bool == true && (windows[1]["selectedTabPerSpace"] as? [String])?.count == 2)
        #expect(windows[1]["frame"] as? String == "{{100, 100}, {1400, 880}}")
        // The Mac reads it back.
        let prefs = try Store.decoder.decode(WindowPrefs.self, from: Data(saved.utf8))
        #expect(prefs.windows.map(\.id) == [w2, w1])
        #expect(prefs.windows.map(\.focusedSpaceID) == [c, a])
        #expect(prefs.windows[1].sidebarVisible == false && prefs.windows[1].fullScreen)
        // And Windows does: the maximized window first, on its space.
        let back = WindowSessions.restore(windowsJSON: saved, settingsJSON: nil, spaces: [a, b, c], primaryHeight: 1080)
        #expect(back == open)
    }

    @Test func aNewFileTheMacReads() throws {
        let saved = WindowSessions.setting([WindowSessions.Window(id: w1, space: a)], primaryHeight: 900, in: nil)
        let prefs = try Store.decoder.decode(WindowPrefs.self, from: Data(saved.utf8))
        #expect(prefs.windows.map(\.id) == [w1] && prefs.windows[0].focusedSpaceID == a && prefs.windows[0].frame == nil)
    }

    @Test func theCInterfaceRoundTrips() {
        let lines = take(argo_core_windows_restore(macFile, nil, "\(a)\n\(b)\n", 1080))
        #expect(lines == "\(w1)\t\(a)\t100\t100\t1400\t880\t0\t0\n\(w2)\t\(b)\t\t\t\t\t1\t0")
        let saved = take(argo_core_windows_set_open(macFile, lines, 1080))
        #expect(WindowSessions.restore(windowsJSON: saved, settingsJSON: nil, spaces: [a, b], primaryHeight: 1080)
            == WindowSessions.parse(lines))
    }

    @Test func theSettingsPageHasTheSwitch() throws {
        let row = try #require(SettingsPage.rows(nil).first { $0.key == "restoreWindows" })
        #expect(row.value == "1" && row.kind == .toggle)
        let off = try #require(SettingsPage.setting("restoreWindows", to: "0", in: "{}"))
        #expect(settingsLoaded(off).settings.restoreWindows == false)
    }
}
