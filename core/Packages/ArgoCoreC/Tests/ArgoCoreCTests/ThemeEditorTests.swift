import ArgoCore
import Foundation
import Testing
@testable import ArgoCoreC

/// Edit Theme Color…: a space's colour from the pad, a preset or the strength.
@Suite struct ThemeEditorTests {
    private func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    private func luminance(_ c: RGB) -> Double {
        func linear(_ v: Double) -> Double { v <= 0.04045 ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4) }
        return 0.2126 * linear(min(1, max(0, c.r))) + 0.7152 * linear(min(1, max(0, c.g))) + 0.0722 * linear(min(1, max(0, c.b)))
    }

    /// Spaces keep the look they had: a new space's colour, and a theme no editor made.
    @Test func nothingChangesUntilEdited() {
        for i in SpaceColorPresets.brand.indices {
            let theme = SpaceColorPresets.newSpaceTheme(index: i)
            #expect(Spaces.style(theme).sidebar == Spaces.hex(theme.tintedLight))
        }
        for theme in SpaceTheme.presets { #expect(Spaces.style(theme).sidebar == Spaces.hex(theme.tintedLight)) }
    }

    @Test func aPresetIsTheMacsTheme() throws {
        let made = try #require(ThemeEditor.changing(SpaceTheme.graphite, key: "preset", value: "2x7"))
        #expect(made.key == ["#226149"] && made.appearance == "dark" && made.solid)
        #expect(made == SpaceThemeVariants.theme(key: ["#226149"], intensity: 0.9, noise: 0, appearance: "dark"))
        #expect(ThemeEditor.changing(made, key: "preset", value: "2x7") == nil)
        #expect(ThemeEditor.presets.allSatisfy { $0.count == 9 })
    }

    @Test func thePadTurnsTheColour() throws {
        let theme = SpaceColorPresets.newSpaceTheme(index: 7)
        let made = try #require(ThemeEditor.changing(theme, key: "pad", value: "30x50"))
        let place = SpaceColorWheel.padHSB(try #require(made.key?.first))
        // Halfway out, where the screen has every hue.
        #expect(abs(place.hue - 30) < 3 && made.appearance == "auto" && made.dark != nil)
        // Three colours from the Mac turn together.
        let three = SpaceThemeVariants.theme(key: SpaceColorPresets.pages[1].swatches[3], intensity: 0.5, noise: 0.3, appearance: "auto", wheel: .analogous)
        let turned = try #require(ThemeEditor.changing(three, key: "pad", value: "200x40"))
        #expect(turned.key?.count == 3 && turned.wheel == .analogous && turned.noise == 0.3 && turned.intensity == 0.5)
    }

    @Test func theStrengthIsReadable() throws {
        let ink = luminance(RGB(0x4B / 255, 0x55 / 255, 0x63 / 255))  // the sidebar's quieter text
        for color in ThemeEditor.presets.joined() {
            var before = 2.0
            for strength in [0, 40, 80, 100] {
                let theme = SpaceThemeVariants.theme(key: [color], intensity: Double(strength) / 100, noise: 0, appearance: "auto")
                let light = luminance(ThemeEditor.tint(theme))
                #expect(light <= before + 0.001, "\(color) gets no lighter at \(strength)")
                #expect((light + 0.05) / (ink + 0.05) >= 3.5, "\(color) at \(strength)")
                before = light
            }
        }
    }

    @Test func whatIsntTheEditorsIsRefused() {
        let theme = SpaceTheme.graphite
        for (key, value) in [("pad", "400x3"), ("pad", "12"), ("pad", "ax3"), ("preset", "4x0"), ("preset", "0x9"), ("strength", "101"),
                             ("strength", ""), ("noise", "3")] {
            #expect(ThemeEditor.changing(theme, key: key, value: value) == nil)
        }
    }

    @Test func theBoundaryKeepsIt() throws {
        let fresh = Spaces.adding(to: SidebarDocument.fresh())
        let json = take(encoded(fresh.document))
        let id = fresh.id.uuidString
        let changed = take(argo_core_sidebar_space_theme(json, id, "preset", "0x5"))
        let state = try #require(try JSONSerialization.jsonObject(with: Data(take(argo_core_space_theme(changed, id)).utf8)) as? [String: Any])
        #expect(state["color"] as? String == "#F8D558" && (state["presets"] as? [[String]])?.count == 4)
        #expect((state["distance"] as? Int).map { (0...100).contains($0) } == true)
        #expect(document(take(argo_core_sidebar_space_theme(changed, id, "preset", "9x9"))) == document(changed))
        #expect(take(argo_core_space_theme(json, UUID().uuidString)).isEmpty)
        #expect(CommandBar.rows(for: "theme", tabs: [], shown: nil, history: [], engine: .google).rows.first?.url == "editTheme")
        #expect(!IncognitoWindow.allows(command: "editTheme"))
    }
}
