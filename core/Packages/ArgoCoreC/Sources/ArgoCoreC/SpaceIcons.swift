import ArgoCore
import Foundation

/// A space's symbol or picture on Windows. The Mac's symbols are SF Symbols, which only Apple's systems draw, so
/// Windows shows each as the nearest emoji, which its controls draw in colour from Segoe UI Emoji; a symbol without
/// one shows no icon. A picture is the PNG the Mac keeps in `iconImage`.
public enum SpaceIcons {
    /// SF Symbol name → the icon font's code point and the emoji shown for it, in the Mac picker's order, for the
    /// symbols that have a glyph of the same thing. Argo's own controls show the emoji: Windows' icon fonts draw
    /// as boxes there. Web pages, such as the link preview, can still use the icon font's glyph.
    public static let glyphs: [(symbol: String, code: UInt32, emoji: String)] = [
        ("star.fill", 0xE735, "\u{2B50}"),
        ("bookmark.fill", 0xE8A4, "\u{1F516}"),
        ("flag.fill", 0xE7C1, "\u{1F6A9}"),
        ("square.grid.2x2.fill", 0xE8A9, "\u{1F533}"),
        ("square.on.square.fill", 0xE8C8, "\u{1F4D1}"),
        ("folder.fill", 0xE8B7, "\u{1F4C1}"),
        ("calendar", 0xE787, "\u{1F4C5}"),
        ("envelope.fill", 0xE715, "\u{1F4E8}"),
        ("checkmark.square.fill", 0xE73A, "\u{2705}"),
        ("doc.fill", 0xE8A5, "\u{1F4C4}"),
        ("ellipsis.bubble.fill", 0xE8BD, "\u{1F4AC}"),
        ("person.2.fill", 0xE716, "\u{1F465}"),
        ("apple.terminal.fill", 0xE756, "\u{1F4BB}"),
        ("globe.americas.fill", 0xE774, "\u{1F30E}"),
        ("leaf.fill", 0xE8BE, "\u{1F343}"),
        ("cloud.fill", 0xE753, "\u{2601}\u{FE0F}"),
        ("basket.fill", 0xE719, "\u{1F9FA}"),
        ("video.fill", 0xE714, "\u{1F3A5}"),
        ("cloud", 0xE753, "\u{26C5}"),
        ("map.fill", 0xE707, "\u{1F5FA}\u{FE0F}"),
        ("house.fill", 0xE80F, "\u{1F3E0}"),
        ("graduationcap.fill", 0xE7BE, "\u{1F393}"),
        ("cart.fill", 0xE7BF, "\u{1F6D2}"),
        ("creditcard.fill", 0xE8C7, "\u{1F4B3}"),
        ("lock.fill", 0xE72E, "\u{1F512}"),
        ("wifi", 0xE701, "\u{1F4F6}"),
        ("desktopcomputer", 0xE772, "\u{1F5A5}\u{FE0F}"),
        ("iphone", 0xE717, "\u{1F4F1}"),
        ("headphones", 0xE7F6, "\u{1F3A7}"),
        ("camera.fill", 0xE722, "\u{1F4F7}"),
        ("photo.fill", 0xE8B9, "\u{1F5BC}\u{FE0F}"),
        ("mic.fill", 0xE720, "\u{1F3A4}"),
        ("speaker.wave.2.fill", 0xE767, "\u{1F50A}"),
        ("tv.fill", 0xE7F4, "\u{1F4FA}"),
        ("gamecontroller.fill", 0xE7FC, "\u{1F3AE}"),
        ("car.fill", 0xE804, "\u{1F697}"),
        ("bus.fill", 0xE806, "\u{1F68C}"),
        ("ferry.fill", 0xE7E3, "\u{26F4}\u{FE0F}"),
        ("figure.walk", 0xE805, "\u{1F6B6}"),
        ("location.fill", 0xE81D, "\u{1F4CD}"),
        ("link", 0xE71B, "\u{1F517}"),
        ("paperplane.fill", 0xE724, "\u{2708}\u{FE0F}"),
        ("printer.fill", 0xE749, "\u{1F5A8}\u{FE0F}"),
        ("scissors", 0xE8C6, "\u{2702}\u{FE0F}"),
        ("pencil", 0xE70F, "\u{270F}\u{FE0F}"),
        ("magnifyingglass", 0xE721, "\u{1F50D}"),
    ]

    /// How many of `glyphs` the editor offers: four rows of six.
    public static let offered = 24

    /// The glyph for an SF Symbol name, as UTF-8 text; nil when Windows has none.
    public static func glyph(for symbol: String?) -> String? {
        guard let symbol, let code = glyphs.first(where: { $0.symbol == symbol })?.code,
              let scalar = UnicodeScalar(code) else { return nil }
        return String(Character(scalar))
    }

    /// The emoji Argo's controls show for an SF Symbol name; nil when Windows has none.
    public static func emoji(for symbol: String?) -> String? {
        guard let symbol else { return nil }
        return glyphs.first(where: { $0.symbol == symbol })?.emoji
    }

    /// The space with symbol `symbol` (one Windows has a glyph for) as its icon, in place of an emoji or picture;
    /// "" takes its icon away.
    public static func settingSymbol(_ space: UUID, to symbol: String, in document: SidebarDocument) -> SidebarDocument {
        var document = document
        guard symbol.isEmpty || glyph(for: symbol) != nil,
              let i = document.spaces.firstIndex(where: { $0.id == space }) else { return document }
        document.spaces[i].icon = symbol.isEmpty ? .none : .symbol(symbol)
        return document
    }

    /// The space with a picture: PNG bytes no larger than the Mac keeps (`Space.maxIconImageBytes`). Anything
    /// else changes nothing.
    public static func settingPicture(_ space: UUID, to png: Data, in document: SidebarDocument) -> SidebarDocument {
        var document = document
        let signature: [UInt8] = [0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A]
        guard png.count <= Space.maxIconImageBytes, png.starts(with: signature),
              let i = document.spaces.firstIndex(where: { $0.id == space }) else { return document }
        document.spaces[i].icon = .image(png)
        return document
    }

    /// A PNG's size in pixels, from its header; nil for anything else.
    public static func pixelSize(_ png: Data) -> (width: Int, height: Int)? {
        let bytes = [UInt8](png.prefix(24))
        guard bytes.count == 24, bytes[12...15] == [0x49, 0x48, 0x44, 0x52][...] else { return nil }
        let number = { (at: Int) in bytes[at..<at + 4].reduce(0) { $0 << 8 | Int($1) } }
        return (number(16), number(20))
    }
}

@_cdecl("argo_core_space_symbols")
public func argo_core_space_symbols() -> UnsafeMutablePointer<CChar> {
    returned(SpaceIcons.glyphs.prefix(SpaceIcons.offered).map { "\($0.symbol)\t\($0.emoji)" }
        .joined(separator: "\n"))
}

@_cdecl("argo_core_sidebar_space_symbol")
public func argo_core_sidebar_space_symbol(_ json: UnsafePointer<CChar>?, _ space: UnsafePointer<CChar>?,
                                           _ symbol: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    guard let id = UUID(uuidString: string(space)) else { return encoded(document(json)) }
    return encoded(SpaceIcons.settingSymbol(id, to: string(symbol), in: document(json)))
}

/// The space's picture as base64 PNG, empty for none.
@_cdecl("argo_core_sidebar_space_picture")
public func argo_core_sidebar_space_picture(_ json: UnsafePointer<CChar>?, _ space: UnsafePointer<CChar>?)
    -> UnsafeMutablePointer<CChar> {
    let id = UUID(uuidString: string(space))
    let picture = document(json).spaces.first { $0.id == id }?.iconImage
    return returned(picture?.base64EncodedString() ?? "")
}

@_cdecl("argo_core_sidebar_set_space_picture")
public func argo_core_sidebar_set_space_picture(_ json: UnsafePointer<CChar>?, _ space: UnsafePointer<CChar>?,
                                                _ base64: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    guard let id = UUID(uuidString: string(space)), let png = Data(base64Encoded: string(base64)) else {
        return encoded(document(json))
    }
    return encoded(SpaceIcons.settingPicture(id, to: png, in: document(json)))
}
