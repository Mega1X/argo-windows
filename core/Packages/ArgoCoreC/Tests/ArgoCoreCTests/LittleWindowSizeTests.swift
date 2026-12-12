@testable import ArgoCoreC
import Foundation
import Testing

/// Little Window's size in windows.json, as the Mac keeps it.
struct LittleWindowSizeTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    @Test func theMacsSizeReadsBack() {
        #expect(LittleWindowSize.size(#"{"littleWindowSize": "{1200, 800}"}"#)! == (1200, 800))
        #expect(LittleWindowSize.size(#"{"littleWindowSize": "{1200.6,799.5}"}"#)! == (1201, 800))
    }

    @Test func noneTheOldDefaultOrNonsenseIsNone() {
        #expect(LittleWindowSize.size(nil) == nil)
        #expect(LittleWindowSize.size("{}") == nil)
        #expect(LittleWindowSize.size(#"{"littleWindowSize": "{1000, 700}"}"#) == nil)
        #expect(LittleWindowSize.size(#"{"littleWindowSize": "wide"}"#) == nil)
        #expect(LittleWindowSize.size("not json") == nil)
    }

    @Test func tooSmallIsTheSmallest() {
        #expect(LittleWindowSize.size(#"{"littleWindowSize": "{200, 100}"}"#)! == (480, 360))
    }

    @Test func savingKeepsTheRestOfTheFile() throws {
        let before = #"{"collapsedPinnedSpaces": ["A"], "sidebarVisibleInNewWindows": false}"#
        let after = LittleWindowSize.setting(width: 1100, height: 760, in: before)
        let object = try #require(JSONSerialization.jsonObject(with: Data(after.utf8)) as? [String: Any])
        #expect(object["littleWindowSize"] as? String == "{1100, 760}")
        #expect(object["collapsedPinnedSpaces"] as? [String] == ["A"])
        #expect(object["sidebarVisibleInNewWindows"] as? Bool == false)
        #expect(LittleWindowSize.size(after)! == (1100, 760))
    }

    @Test func throughTheCFunctions() {
        let json = take(argo_core_windows_set_little_size(nil, 900, 600))
        #expect(take(json.withCString { argo_core_windows_little_size($0) }) == "900\t600")
        #expect(take(argo_core_windows_little_size(nil)) == "")
    }
}
