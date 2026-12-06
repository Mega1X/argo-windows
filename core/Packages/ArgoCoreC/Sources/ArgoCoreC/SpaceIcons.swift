import ArgoCore
import Foundation

/// A space's symbol or picture on Windows. The Mac's symbols are SF Symbols, which only Apple's systems draw, so
/// Windows shows each with the nearest glyph of its own icon font (Segoe Fluent Icons, Segoe MDL2 Assets on Windows
/// 10); a symbol without one shows no icon. A picture is the PNG the Mac keeps in `iconImage`.
public enum SpaceIcons {
    /// SF Symbol name → the icon font's code point, in the Mac picker's order, for the symbols that have a glyph of
    /// the same thing.
    public static let glyphs: [(symbol: String, code: UInt32)] = [
        ("star.fill", 0xE735), ("bookmark.fill", 0xE8A4), ("flag.fill", 0xE7C1), ("square.grid.2x2.fill", 0xE8A9),
        ("square.on.square.fill", 0xE8C8), ("folder.fill", 0xE8B7), ("calendar", 0xE787), ("envelope.fill", 0xE715),
        ("checkmark.square.fill", 0xE73A), ("doc.fill", 0xE8A5), ("ellipsis.bubble.fill", 0xE8BD),
        ("person.2.fill", 0xE716), ("apple.terminal.fill", 0xE756), ("globe.americas.fill", 0xE774),
        ("leaf.fill", 0xE8BE), ("cloud.fill", 0xE753), ("basket.fill", 0xE719), ("video.fill", 0xE714),
        ("cloud", 0xE753), ("map.fill", 0xE707), ("house.fill", 0xE80F), ("graduationcap.fill", 0xE7BE),
        ("cart.fill", 0xE7BF), ("creditcard.fill", 0xE8C7), ("lock.fill", 0xE72E), ("wifi", 0xE701),
        ("desktopcomputer", 0xE772), ("iphone", 0xE717), ("headphones", 0xE7F6), ("camera.fill", 0xE722),
        ("photo.fill", 0xE8B9), ("mic.fill", 0xE720), ("speaker.wave.2.fill", 0xE767), ("tv.fill", 0xE7F4),
        ("gamecontroller.fill", 0xE7FC), ("car.fill", 0xE804), ("bus.fill", 0xE806), ("ferry.fill", 0xE7E3),
        ("figure.walk", 0xE805), ("location.fill", 0xE81D), ("link", 0xE71B), ("paperplane.fill", 0xE724),
        ("printer.fill", 0xE749), ("scissors", 0xE8C6), ("pencil", 0xE70F), ("magnifyingglass", 0xE721),
    ]

    /// How many of `glyphs` the editor offers: three rows of eight.
    public static let offered = 24

    /// The glyph for an SF Symbol name, as UTF-8 text; nil when Windows has none.
    public static func glyph(for symbol: String?) -> String? {
        guard let symbol, let code = glyphs.first(where: { $0.symbol == symbol })?.code,
              let scalar = UnicodeScalar(code) else { return nil }
        return String(Character(scalar))
    }

    /// The space with symbol `symbol` (one Windows has a glyph for) as its icon, in place of an emoji or picture.
    public static func settingSymbol(_ space: UUID, to symbol: String, in document: SidebarDocument) -> SidebarDocument {
        var document = document
        guard glyph(for: symbol) != nil, let i = document.spaces.firstIndex(where: { $0.id == space }) else { return document }
        document.spaces[i].icon = .symbol(symbol)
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
    returned(SpaceIcons.glyphs.prefix(SpaceIcons.offered).map { "\($0.symbol)\t\(SpaceIcons.glyph(for: $0.symbol) ?? "")" }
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
