import ArgoCore
import Foundation

/// The dark side of a space on Windows: a theme on Dark, or on Auto while Windows' apps are dark, gives the window a
/// near-black sidebar with a little of the space's colour in it and light text, as the Mac's sidebar is. Light and Dark
/// keep their side whatever Windows shows (SpaceTheme.isLight).
///
/// Windows showed every theme light before this. A theme no editor made that says "dark" is one of the first spaces'
/// presets, which nobody chose dark here, so it follows Windows like a new space's colour does.
public enum DarkSpaces {
    /// Light, Dark or Auto as Windows takes the theme's.
    static func appearance(of theme: SpaceTheme) -> String {
        theme.key == nil && theme.dark == nil && theme.appearance == "dark" ? "auto" : theme.appearance
    }

    static func isDark(_ theme: SpaceTheme, systemDark: Bool) -> Bool {
        !SpaceTheme.isLight(appearance(of: theme), systemDark: systemDark)
    }

    /// The window's colours for the theme's dark side: more of the colour with the theme's strength, never so much that
    /// the text is hard to read.
    static func look(_ theme: SpaceTheme) -> IncognitoWindow.Look {
        let half = theme.dark
        let hex = theme.key?.first ?? half?.colors.first ?? theme.colors.first ?? ""
        let c = HexColor.components(hex) ?? (0.18, 0.18, 0.18)
        let strength = max(0, min(1, theme.intensity))
        let sidebar = RGB(0x17 / 255, 0x18 / 255, 0x1C / 255).mixed(with: RGB(c.r, c.g, c.b), 0.06 + 0.2 * strength)
        return IncognitoWindow.Look(sidebar: Spaces.hex(sidebar), shown: Spaces.hex(sidebar.mixed(with: .white, 0.11)),
                                    ink: Spaces.hex(RGB.white.mixed(with: sidebar, 0.05)),
                                    secondary: Spaces.hex(RGB.white.mixed(with: sidebar, 0.3)),
                                    divider: Spaces.hex(sidebar.mixed(with: .white, 0.14)))
    }

    /// "id\tsidebar\tshown\tink\tsecondary\tdivider" for each space that is dark now, and for the Blank Window under
    /// the id "blank".
    static func lines(_ document: SidebarDocument, systemDark: Bool) -> String {
        let themes = document.spaces.map { ($0.id.uuidString, $0.theme) } + [("blank", BlankWindow.theme)]
        return themes.filter { isDark($0.1, systemDark: systemDark) }.map { id, theme in
            let look = look(theme)
            return [id, look.sidebar, look.shown, look.ink, look.secondary, look.divider].joined(separator: "\t")
        }.joined(separator: "\n")
    }
}

/// The spaces of sidebar.json's text that are dark now (ABI 97), as DarkSpaces.lines; `system_dark`: Windows' apps are.
@_cdecl("argo_core_dark_spaces")
public func argo_core_dark_spaces(_ json: UnsafePointer<CChar>?, _ systemDark: Int32) -> UnsafeMutablePointer<CChar> {
    returned(DarkSpaces.lines(document(json), systemDark: systemDark != 0))
}
