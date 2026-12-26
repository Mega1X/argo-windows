import ArgoCore
import Foundation
import Testing

@testable import ArgoCoreC

struct SpaceIconsTests {
    private func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    /// A 1×1 PNG.
    static let png = Data(base64Encoded:
        "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mNk+M9QDwADhgGAWjR9awAAAABJRU5ErkJggg==")!

    @Test func everyGlyphIsOneOfTheMacPickersSymbols() {
        let picker = Set(SpaceIcon.pickerSymbols)
        #expect(SpaceIcons.glyphs.allSatisfy { picker.contains($0.symbol) })
        #expect(Set(SpaceIcons.glyphs.map(\.symbol)).count == SpaceIcons.glyphs.count)
        #expect(SpaceIcons.glyphs.allSatisfy { (0xE700...0xF8FF).contains($0.code) })  // the font's private use area
        #expect(SpaceIcons.glyph(for: "star.fill") == "\u{E735}")
        #expect(SpaceIcons.glyph(for: "theatermasks.fill") == nil && SpaceIcons.glyph(for: nil) == nil)
        #expect(take(argo_core_space_symbols()).split(separator: "\n").count == SpaceIcons.offered)
    }

    /// The space editor's picker showed a box with a question mark for every symbol: Argo's controls can't draw
    /// Windows' icon font, so what they're given is an emoji, never a private-use code point.
    @Test func thePickerAndTheSidebarShowEmojiNotTheIconFont() {
        let privateUse = 0xE000...0xF8FF
        for row in take(argo_core_space_symbols()).split(separator: "\n") {
            let fields = row.split(separator: "\t", omittingEmptySubsequences: false)
            #expect(fields.count == 2 && !fields[1].isEmpty)
            #expect(fields[1].unicodeScalars.allSatisfy { !privateUse.contains(Int($0.value)) }, "\(row)")
            #expect(fields[1].unicodeScalars.contains { $0.properties.isEmoji && $0.value > 0xFF }, "\(row)")
        }
        #expect(SpaceIcons.glyphs.allSatisfy { SpaceIcons.emoji(for: $0.symbol) == $0.emoji })
        #expect(SpaceIcons.emoji(for: "house.fill") == "\u{1F3E0}" && SpaceIcons.emoji(for: "theatermasks.fill") == nil)
    }

    @Test func aSymbolOrAPictureTakesThePlaceOfTheEmoji() throws {
        var d = Spaces.adding(to: SidebarDocument.fresh()).document
        let id = try #require(Spaces.ordered(d).last?.id)
        d = SpaceIcons.settingSymbol(id, to: "house.fill", in: d)
        var space = try #require(d.spaces.first { $0.id == id })
        #expect(space.symbol == "house.fill" && space.emoji.isEmpty)
        let fields = try #require(Spaces.lines(d).split(separator: "\n").last)
            .split(separator: "\t", omittingEmptySubsequences: false)
        #expect(fields[8] == "house.fill" && fields[9] == "\u{1F3E0}" && fields[10] == "0")
        // A symbol Windows has no glyph for isn't offered, so it isn't taken.
        #expect(SpaceIcons.settingSymbol(id, to: "theatermasks.fill", in: d) == d)
        // Letting go of the chosen one leaves no icon.
        let none = try #require(SpaceIcons.settingSymbol(id, to: "", in: d).spaces.first { $0.id == id })
        #expect(none.symbol == nil && none.emoji.isEmpty && none.iconImage == nil)
        d = SpaceIcons.settingPicture(id, to: Self.png, in: d)
        space = try #require(d.spaces.first { $0.id == id })
        #expect(space.iconImage == Self.png && space.symbol == nil)
        #expect(Spaces.lines(d).hasSuffix("\t1"))
        #expect(SpaceIcons.pixelSize(Self.png)! == (1, 1))
        // Not a PNG, or past the Mac's size, changes nothing.
        #expect(SpaceIcons.settingPicture(id, to: Data("GIF89a".utf8), in: d) == d)
        #expect(SpaceIcons.settingPicture(id, to: Self.png + Data(count: Space.maxIconImageBytes), in: d) == d)
        // An emoji typed in the editor takes over again.
        d = Spaces.styling(id, emoji: "🌊", swatch: -1, in: d)
        space = try #require(d.spaces.first { $0.id == id })
        #expect(space.emoji == "🌊" && space.iconImage == nil && space.symbol == nil)
    }

    @Test func throughTheCFunctions() {
        let json = take(argo_core_sidebar_add_space(nil))
        let second = String(take(argo_core_sidebar_spaces(json)).split(separator: "\n")[1].prefix(36))
        let symbol = take(argo_core_sidebar_space_symbol(json, second, "star.fill"))
        #expect(take(argo_core_sidebar_spaces(symbol)).split(separator: "\n")[1].contains("\tstar.fill\t\u{2B50}\t0"))
        let picture = take(argo_core_sidebar_set_space_picture(symbol, second, Self.png.base64EncodedString()))
        #expect(take(argo_core_sidebar_space_picture(picture, second)) == Self.png.base64EncodedString())
        #expect(take(argo_core_sidebar_space_picture(json, second)).isEmpty)
    }
}
