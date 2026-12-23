import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// Boosts on Windows: the Mac's boosts.json, New Boost, the editor's changes and what a page gets.
struct BoostsTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    func hex(_ s: String) -> String { s.utf8.map { String(format: "%02x", $0) }.joined() }

    @Test func newBoostMakesTheSitesOneOrOpensIt() throws {
        let made = try #require(WindowsBoosts.forSite(of: "https://www.Example.com/a?b", in: []))
        #expect(made.boosts.count == 1 && made.boost.host == "example.com" && made.boost.name == "My Boost")
        let again = try #require(WindowsBoosts.forSite(of: "https://example.com/other", in: made.boosts))
        #expect(again.boosts.count == 1 && again.boost.id == made.boost.id)
        #expect(WindowsBoosts.forSite(of: "file:///C:/a.html", in: []) == nil)
        #expect(WindowsBoosts.forSite(of: "data:text/html,a", in: []) == nil)
        // Through the C function: the id, then the file with it.
        let text = take(argo_core_boosts_for_site(nil, "https://example.com/"))
        let lines = text.split(separator: "\n", maxSplits: 1).map(String.init)
        #expect(lines.count == 2 && WindowsBoosts.read(lines[1]).first?.id.uuidString == lines[0])
        #expect(take(argo_core_boosts_for_site(nil, "about:blank")).isEmpty)
    }

    @Test func theEditorsChangesAreTheMacsFields() throws {
        let boost = Boost(host: "example.com")
        let id = boost.id.uuidString
        var boosts = [boost]
        func change(_ key: String, _ value: String) -> Boost? {
            guard let changed = WindowsBoosts.changing(boosts, id: id, key: key, value: value) else { return nil }
            boosts = changed
            return changed.first
        }
        #expect(change("hue", "180")?.hue == 0.5)
        #expect(change("strength", "40")?.strength == 0.4)
        #expect(change("invert", "1")?.invert == true)
        #expect(change("contrast", "70")?.contrast == 70)
        #expect(change("brightness", "30")?.brightness == 30)
        #expect(change("saturation", "0")?.saturation == 0)
        #expect(change("resetColors", "1")?.colorsUntouched == true)
        #expect(change("font", "9")?.font == 9)
        #expect(change("font", "none")?.font == nil)
        #expect(change("font", "20") == nil)
        #expect(change("size", "125")?.textScale == 1.25)
        #expect(change("textCase", "upper")?.textCase == .upper)
        #expect(change("css", hex("p { color: red; }"))?.css == "p { color: red; }")
        #expect(change("js", hex("document.title = 'é'"))?.js == "document.title = 'é'")
        #expect(change("name", hex("  Reading  "))?.name == "Reading")
        #expect(change("name", hex(" "))?.name == "My Boost")
        #expect(change("enabled", "0")?.enabled == false)
        // What it doesn't take, and no change.
        #expect(change("hue", "400") == nil)
        #expect(change("size", "20") == nil)
        #expect(change("css", "zz") == nil)
        #expect(change("css", "")?.css == "")
        let code = try #require(change("code", hex("a{}") + "x" + hex("go()")))
        #expect(code.css == "a{}" && code.js == "go()")
        #expect(change("code", hex("b{}")) == nil)
        #expect(change("textCase", "shout") == nil)
        #expect(change("zap", "1") == nil)
        #expect(change("enabled", "0") == nil)
        #expect(WindowsBoosts.changing(boosts, id: UUID().uuidString, key: "hue", value: "1") == nil)
        // Delete takes it off.
        #expect(WindowsBoosts.changing(boosts, id: id.lowercased(), key: "delete", value: "1") == [])
    }

    @Test func aPageGetsItsSitesBoosts() throws {
        var boost = Boost(host: "example.com")
        boost.invert = true
        boost.font = 9
        boost.js = "console.log(1)"
        var off = Boost(host: "example.org")
        off.enabled = false
        off.css = "p{}"
        let boosts = [boost, off]
        let page = try #require(WindowsBoosts.page("https://news.example.com/", boosts: boosts, settings: AppSettings()))
        #expect(page.css.contains("invert(1) hue-rotate(180deg)"))
        // Windows' font in the Mac's slot (Georgia in both), with no Mac font name.
        #expect(page.css.contains("font-family: \"Georgia\", sans-serif"))
        #expect(page.js == "console.log(1)")
        #expect(WindowsBoosts.page("https://example.org/", boosts: boosts, settings: AppSettings()) == nil)
        #expect(WindowsBoosts.page("https://other.example/", boosts: boosts, settings: AppSettings()) == nil)
        // A boost that changes nothing yet gives nothing.
        #expect(WindowsBoosts.page("https://a.example/", boosts: [Boost(host: "a.example")], settings: AppSettings()) == nil)
        var settings = AppSettings()
        settings.boostsEnabled = false
        #expect(WindowsBoosts.page("https://example.com/", boosts: boosts, settings: settings) == nil)
        // A Mac font slot draws a Windows font.
        var mac = Boost(host: "a.example")
        mac.font = 0
        #expect(WindowsBoosts.stylesheet(mac).contains("\"Segoe UI\"") && !WindowsBoosts.stylesheet(mac).contains("apple"))
        #expect(WindowsBoosts.fonts.count == Boost.fonts.count)

        // Through the C function: the stylesheet, 0x1F, the script.
        let json = WindowsBoosts.write(boosts)
        let text = take(argo_core_boosts_page(json, nil, "https://example.com/"))
        let parts = text.split(separator: "\u{1F}", omittingEmptySubsequences: false)
        #expect(parts.count == 2 && parts[1] == "console.log(1)")
        #expect(take(argo_core_boosts_page(json, "{\"boostsEnabled\": false}", "https://example.com/")).isEmpty)
    }

    @Test func theEditorAndTheLibraryReadIt() throws {
        var boost = Boost(host: "example.com", name: "Calm")
        boost.hue = 0.25
        boost.textScale = 1.1
        let json = WindowsBoosts.write([boost, Boost(host: "a.example")])
        let state = take(argo_core_boosts_editor(json, boost.id.uuidString))
        let read = try #require(try JSONSerialization.jsonObject(with: Data(state.utf8)) as? [String: Any])
        #expect(read["hue"] as? Int == 90 && read["size"] as? Int == 110 && read["name"] as? String == "Calm")
        #expect((read["fonts"] as? [String])?.count == 20 && read["font"] as? Int == -1)
        #expect(take(argo_core_boosts_editor(json, UUID().uuidString)).isEmpty)
        let lines = take(argo_core_boosts_list(json)).split(separator: "\n").map(String.init)
        #expect(lines.count == 2 && lines[0].hasSuffix("\tMy Boost\ta.example\t1") && lines[1].contains("\tCalm\texample.com\t1"))
        // A change through the C function, and none.
        let changed = take(argo_core_boosts_change(json, boost.id.uuidString, "enabled", "0"))
        #expect(WindowsBoosts.read(changed).first?.enabled == false)
        #expect(take(argo_core_boosts_change(json, boost.id.uuidString, "enabled", "1")).isEmpty)
    }

    /// Zap: what the page's popover hid is kept, and one is brought back from the editor.
    @Test func zapHidesAndRestores() throws {
        let boost = Boost(host: "example.com")
        let id = boost.id.uuidString
        let hid = try #require(WindowsBoosts.changing([boost], id: id, key: "zapped", value: #"["div.ad","h1","a{}b"]"#))
        #expect(hid[0].zapped == ["div.ad", "h1"])  // never a rule of the page's own
        #expect(WindowsBoosts.stylesheet(hid[0]).contains("div.ad, h1 { display: none !important; }"))
        #expect(WindowsBoosts.changing(hid, id: id, key: "zapped", value: #"["h1"]"#) == nil)
        #expect(WindowsBoosts.changing(hid, id: id, key: "zapped", value: "") == nil)
        let back = try #require(WindowsBoosts.changing(hid, id: id, key: "unzap", value: "0"))
        #expect(back[0].zapped == ["h1"])
        #expect(WindowsBoosts.changing(back, id: id, key: "unzap", value: "1") == nil)
        let state = try #require(try JSONSerialization.jsonObject(with: Data(WindowsBoosts.editorState(back[0]).utf8)) as? [String: Any])
        #expect(state["zapped"] as? [String] == ["h1"])
    }

    /// The Mac's script without what a site's content policy refuses (a <style>, innerHTML), in Windows' font.
    @Test func zapRunsInThePage() {
        let run = take(argo_core_boost_zap(0))
        #expect(run.contains("sheet.replaceSync(`") && run.contains("root.adoptedStyleSheets=[sheet];const make="))
        #expect(!run.contains("innerHTML") && !run.contains("<style>") && !run.contains("</style>") && !run.contains("-apple-system"))
        #expect(run.hasSuffix(BoostZap.takeExpression))
        #expect(take(argo_core_boost_zap(1)) == BoostZap.stopExpression)
        #expect(take(argo_core_boost_zap(2)).contains("dim(true)") && take(argo_core_boost_zap(3)).contains("dim(false)"))
        #expect(take(argo_core_boost_zap(9)).isEmpty)
    }

    @Test func theBarHasThem() {
        #expect(CommandBar.rows(for: "new boost", tabs: [], shown: nil, history: [], engine: .google).rows.first?.url == "newBoost")
        #expect(CommandBar.rows(for: "boost", tabs: [], shown: nil, history: [], engine: .google).rows.first?.url == "newBoost")
        #expect(CommandBar.rows(for: "view boosts", tabs: [], shown: nil, history: [], engine: .google).rows.first?.url == "viewBoosts")
    }
}
