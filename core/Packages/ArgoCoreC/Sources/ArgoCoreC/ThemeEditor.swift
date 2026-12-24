import ArgoCore
import Foundation

/// Edit Theme Color… on Windows: any colour for a space, from the Mac's pad and its preset swatches, and how strongly
/// the sidebar shows it. The editor is Argo's own page beside the window; each change comes back as `key=value` with
/// whole numbers and is kept in sidebar.json as the theme the Mac's editor would make of it (SpaceThemeVariants), so
/// the space has its colour there too. Windows' sidebar is one colour, light or dark (DarkSpaces): a theme's second and
/// third colour and its grain are kept, and shown on the Mac.
public enum ThemeEditor {
    /// The presets offered: the Mac's four groups of nine, one colour each.
    public static let presets: [[String]] = [SpaceColorPresets.brand, SpaceColorPresets.pastel, SpaceColorPresets.drab,
                                             SpaceColorPresets.greyscale]

    /// The pad's colours for a theme: the editor's own, else the theme's (one when it stores the same twice).
    static func key(of theme: SpaceTheme) -> [String] {
        theme.key ?? (theme.solid || Set(theme.colors).count == 1 ? Array(theme.colors.prefix(1)) : theme.colors)
    }

    /// What the page shows, as JSON: the space's name, its colour ("" for none), where that is on the pad (hue in
    /// degrees, distance from the centre in hundredths), the strength in hundredths and the presets.
    public static func state(_ space: Space) -> String {
        let key = key(of: space.theme)
        let color = key.first?.uppercased() ?? ""
        let state: [String: Any] = [
            "name": space.title, "color": color,
            "hue": color.isEmpty ? 0 : Int(SpaceColorWheel.padHSB(color).hue.rounded()) % 360,
            "distance": color.isEmpty ? 0 : Int((SpaceColorWheel.padDistance(color) / SpaceColorWheel.padFade * 100).rounded()),
            "strength": Int((max(0, min(1, space.theme.intensity)) * 100).rounded()), "presets": presets,
            "appearance": DarkSpaces.appearance(of: space.theme),
        ]
        guard let data = try? JSONSerialization.data(withJSONObject: state, options: [.sortedKeys]) else { return "{}" }
        return String(decoding: data, as: UTF8.self)
    }

    /// The theme after the page's change; nil for none, or a key or value it doesn't take. `pad` is "<hue>x<distance>",
    /// `preset` "<group>x<index>" `strength` 0 to 100 and
    /// `appearance` "light", "dark" or "auto".
    public static func changing(_ theme: SpaceTheme, key: String, value: String) -> SpaceTheme? {
        let numbers = value.split(separator: "x", omittingEmptySubsequences: false).map { Int($0) ?? -1 }
        var pad = self.key(of: theme)
        var wheel = theme.wheel ?? SpaceColorPresets.wheel(of: pad)
        var intensity = theme.intensity
        var appearance = DarkSpaces.appearance(of: theme)
        switch key {
        case "pad":
            guard numbers.count == 2, (0...360).contains(numbers[0]), (0...100).contains(numbers[1]) else { return nil }
            let saturation = SpaceColorWheel.padSaturation(distance: Double(numbers[1]) / 100 * SpaceColorWheel.padFade)
            pad = SpaceColorWheel.placed(pad, handle: 0, hue: Double(numbers[0]), saturation: saturation, wheel: wheel)
        case "preset":
            guard numbers.count == 2, presets.indices.contains(numbers[0]), presets[numbers[0]].indices.contains(numbers[1])
            else { return nil }
            pad = [presets[numbers[0]][numbers[1]]]
            wheel = .complimentary
        case "strength":
            guard numbers.count == 1, (0...100).contains(numbers[0]) else { return nil }
            intensity = Double(numbers[0]) / 100
        case "appearance":
            guard ["light", "dark", "auto"].contains(value), value != appearance else { return nil }
            appearance = value
        default: return nil
        }
        let made = SpaceThemeVariants.theme(key: pad, intensity: intensity, noise: theme.noise, appearance: appearance, wheel: wheel)
        return made == theme ? nil : made
    }

    /// The strength a new space's colour has (SpaceColorPresets.newSpaceTheme), where the sidebar is the light tint
    /// Windows has always given it.
    static let usual = 0.8

    /// The sidebar's colour for a theme made in an editor: the light tint at the usual strength, paler toward white
    /// below it and a little of the colour itself above. Never so much that the sidebar's text is hard to read.
    static func tint(_ theme: SpaceTheme) -> RGB {
        let light = theme.tintedLight
        guard let first = theme.key?.first, let c = HexColor.components(first) else { return light }
        let strength = max(0, min(1, theme.intensity))
        if strength <= usual { return RGB.white.mixed(with: light, 0.2 + 0.8 * strength / usual) }
        return light.mixed(with: RGB(c.r, c.g, c.b), 0.2 * (strength - usual) / (1 - usual))
    }
}

/// The theme editor's state for the space (ThemeEditor.state), "" for none.
@_cdecl("argo_core_space_theme")
public func argo_core_space_theme(_ json: UnsafePointer<CChar>?, _ space: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let id = UUID(uuidString: string(space))
    return returned(document(json).spaces.first { $0.id == id }.map(ThemeEditor.state) ?? "")
}

/// sidebar.json's text after the theme editor's change to the space; as it was for none.
@_cdecl("argo_core_sidebar_space_theme")
public func argo_core_sidebar_space_theme(_ json: UnsafePointer<CChar>?, _ space: UnsafePointer<CChar>?,
                                          _ key: UnsafePointer<CChar>?, _ value: UnsafePointer<CChar>?)
    -> UnsafeMutablePointer<CChar> {
    var document = document(json)
    let id = UUID(uuidString: string(space))
    if let i = document.spaces.firstIndex(where: { $0.id == id }),
       let theme = ThemeEditor.changing(document.spaces[i].theme, key: string(key), value: string(value)) {
        document.spaces[i].theme = theme
    }
    return encoded(document)
}
