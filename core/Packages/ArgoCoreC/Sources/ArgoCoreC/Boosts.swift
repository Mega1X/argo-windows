import ArgoCore
import Foundation

/// Boosts on Windows (the Mac's BoostStore and BoostEditor, with ArgoCore's Boost): a site's own restyle, kept per host
/// in boosts.json, the Mac's file. New Boost opens the site's boost, made when it has none; its editor is Argo's own
/// page, whose changes come back as `key=value` with whole numbers (and code as hex), and every page on the site takes
/// the change at once. A page gets its boosts' stylesheet from Argo's own world and their script in its own world.
///
/// The engine on Windows draws no tint of its own (the Mac's Chromium engine does, #602), so the tint is the
/// stylesheet's filter, as on the Mac's WebKit and CEF pages. The editor's fonts are Windows' own in the Mac's 20 slots
/// (`fonts`). Zap is the Mac's, with what it hid listed in the editor in place of the Mac's shelf under the page. Not on
/// Windows yet: the code panel's picker, and sharing a boost.
public enum WindowsBoosts {
    /// The Mac's 20 font slots (Boost.fonts) as Windows draws them: a font every Windows has, or Office's with one
    /// that is everywhere after it.
    public static let fonts: [[String]] = [
        ["Segoe UI"], ["Bahnschrift"], ["Cambria"], ["Cascadia Mono", "Consolas"], ["Arial"],
        ["Franklin Gothic Medium", "Arial"], ["Century Gothic", "Segoe UI"], ["Calibri"], ["Candara"], ["Georgia"],
        ["Palatino Linotype"], ["Constantia"], ["Sitka Heading", "Georgia"], ["Courier New"], ["Consolas"],
        ["Segoe Script"], ["Copperplate Gothic Light", "Sylfaen"], ["Ink Free"], ["Rockwell", "Corbel"], ["Segoe Print"],
    ]

    /// The name the editor shows for a slot.
    public static func fontName(_ slot: Int) -> String { fonts.indices.contains(slot) ? fonts[slot][0] : "" }

    public static func read(_ json: String?) -> [Boost] {
        guard let json, let boosts = try? Store.decoder.decode([Boost].self, from: Data(json.utf8)) else { return [] }
        return boosts
    }

    public static func write(_ boosts: [Boost]) -> String {
        (try? Store.encoder.encode(boosts)).flatMap { String(data: $0, encoding: .utf8) } ?? "[]"
    }

    /// Whether a page can have a boost: a website (BoostStore.canBoost).
    public static func canBoost(_ url: String) -> Bool { URL(string: url)?.host != nil && url.hasPrefix("http") }

    /// The site's boost, and the boosts with it made when the site had none (BoostStore.boostForSite); nil for a page
    /// that isn't a website.
    public static func forSite(of url: String, in boosts: [Boost]) -> (boosts: [Boost], boost: Boost)? {
        guard canBoost(url), let host = URL(string: url)?.host else { return nil }
        if let b = boosts.first(where: { $0.host == Boost.siteHost(host) }) { return (boosts, b) }
        let b = Boost(host: host)
        return (boosts + [b], b)
    }

    /// What a page on `url` gets: its boosts' stylesheet and script, joined as the Mac's boostFor joins them; nil
    /// with Boosts off in settings, or none on the site that changes anything.
    public static func page(_ url: String, boosts: [Boost], settings: AppSettings) -> (css: String, js: String)? {
        guard settings.boostsEnabled else { return nil }
        let on = Boost.applying(to: url, from: boosts)
        guard !on.isEmpty else { return nil }
        let css = on.map(stylesheet).filter { !$0.isEmpty }.joined(separator: "\n")
        let js = on.map(\.js).filter { !$0.isEmpty }.joined(separator: ";\n")
        return css.isEmpty && js.isEmpty ? nil : (css, js)
    }

    /// A boost's stylesheet on Windows: the Mac's, its font one of Windows' own.
    public static func stylesheet(_ boost: Boost) -> String {
        var plain = boost
        plain.font = nil
        var css = plain.stylesheet(engineTints: false)
        if let slot = boost.font, fonts.indices.contains(slot) {
            let family = fonts[slot].map { "\"\($0)\"" }.joined(separator: ", ")
            let rule = "body, body * { font-family: \(family), sans-serif !important; }"
            css = css.isEmpty ? rule : css + "\n" + rule
        }
        return css
    }

    /// What the editor page shows: the boost's fields in the page's whole numbers, and the font slots' names.
    public static func editorState(_ boost: Boost) -> String {
        let state: [String: Any] = [
            "id": boost.id.uuidString, "name": boost.name, "host": boost.host, "enabled": boost.enabled,
            "hue": Int((boost.hue * 360).rounded()), "strength": Int((boost.strength * 100).rounded()),
            "invert": boost.invert, "contrast": Int(boost.contrast.rounded()),
            "brightness": Int(boost.brightness.rounded()), "saturation": Int(boost.saturation.rounded()),
            "font": boost.font ?? -1, "size": Int((boost.textScale * 100).rounded()),
            "textCase": boost.textCase.rawValue, "cases": Boost.TextCase.allCases.map { [$0.rawValue, $0.title] },
            "zapped": boost.zapped, "css": boost.css, "js": boost.js, "fonts": fonts.indices.map(fontName),
        ]
        guard let data = try? JSONSerialization.data(withJSONObject: state, options: [.sortedKeys]) else { return "{}" }
        return String(decoding: data, as: UTF8.self)
    }

    /// Text the editor sends as hex (its code and name), back to text; nil for what isn't.
    static func unhex(_ value: String) -> String? {
        guard value.count % 2 == 0 else { return nil }
        var bytes: [UInt8] = []
        var i = value.startIndex
        while i < value.endIndex {
            let j = value.index(i, offsetBy: 2)
            guard let byte = UInt8(value[i..<j], radix: 16) else { return nil }
            bytes.append(byte)
            i = j
        }
        return String(bytes: bytes, encoding: .utf8)
    }

    /// The boosts after the editor's change to boost `id`: `key` one of the editor's controls (name, enabled, hue,
    /// strength, invert, contrast, brightness, saturation, resetColors, font, size, textCase, css, js, code, zapped, unzap, delete), `value`
    /// its whole number ("none" for the site's own font), case name or hex text. nil for no change, or a key or value
    /// it doesn't take.
    public static func changing(_ boosts: [Boost], id: String, key: String, value: String) -> [Boost]? {
        guard let i = boosts.firstIndex(where: { $0.id.uuidString.lowercased() == id.lowercased() }) else { return nil }
        if key == "delete" {
            var left = boosts
            left.remove(at: i)
            return left
        }
        var b = boosts[i]
        let number = Int(value)
        func within(_ low: Int, _ high: Int) -> Double? { number.flatMap { (low...high).contains($0) ? Double($0) : nil } }
        switch key {
        case "name":
            guard let text = unhex(value) else { return nil }
            let name = text.trimmingCharacters(in: .whitespacesAndNewlines)
            b.name = name.isEmpty ? "My Boost" : String(name.prefix(80))
        case "enabled": guard let n = within(0, 1) else { return nil }; b.enabled = n == 1
        case "hue": guard let n = within(0, 360) else { return nil }; b.hue = n / 360
        case "strength": guard let n = within(0, 100) else { return nil }; b.strength = n / 100
        case "invert": guard let n = within(0, 1) else { return nil }; b.invert = n == 1
        case "contrast": guard let n = within(0, 100) else { return nil }; b.contrast = n
        case "brightness": guard let n = within(0, 100) else { return nil }; b.brightness = n
        case "saturation": guard let n = within(0, 100) else { return nil }; b.saturation = n
        case "resetColors":
            b.hue = 0; b.strength = 0; b.invert = false
            b.contrast = 50; b.brightness = 50; b.saturation = 50
        case "font":
            if value == "none" {
                b.font = nil
            } else {
                guard let n = number, fonts.indices.contains(n) else { return nil }
                b.font = n
            }
        case "size": guard let n = within(50, 200) else { return nil }; b.textScale = n / 100
        case "textCase": guard let c = Boost.TextCase(rawValue: value) else { return nil }; b.textCase = c
        case "zapped":
            // What Zap's popover hid, as the page answered it: only plain selectors pass.
            for selector in BoostZap.parseTaken(value) { b.zap(selector) }
        case "unzap":
            guard let n = number, b.zapped.indices.contains(n) else { return nil }
            b.unzap(b.zapped[n])
        case "css": guard let text = unhex(value) else { return nil }; b.css = text
        case "js": guard let text = unhex(value) else { return nil }; b.js = text
        case "code":
            // Apply code: the stylesheet and the script at once, as hex either side of an "x".
            let parts = value.split(separator: "x", omittingEmptySubsequences: false).map(String.init)
            guard parts.count == 2, let css = unhex(parts[0]), let js = unhex(parts[1]) else { return nil }
            b.css = css
            b.js = js
        default: return nil
        }
        guard b != boosts[i] else { return nil }
        var changed = boosts
        changed[i] = b
        return changed
    }

    /// Zap's script for a page (BoostZap.script), which runs in a world of Argo's own there, so the page can't answer
    /// for it. A site's content policy drops a <style> and, with trusted types, refuses innerHTML from any world: here
    /// the styles are adopted and the popover is made element by element. Its text is in Windows' font.
    static let zapScript: String = {
        let script = BoostZap.script.replacingOccurrences(of: "-apple-system,BlinkMacSystemFont", with: "'Segoe UI',system-ui")
        guard let open = script.range(of: "root.innerHTML=`<style>"), let styled = script.range(of: "</style>"),
              let end = script.range(of: "</div></div>`;", range: styled.upperBound..<script.endIndex) else { return script }
        let made = """
        const make=(tag,name,...inside)=>{const e=document.createElement(tag);if(name)e.className=name;e.append(...inside);return e};
        root.append(make('div','dim'),make('div','hls'),make('div','pop',make('div','row',make('button','this','\(BoostZap.zapThis)'),
        make('button','rel',make('i'),make('span','','\(BoostZap.zapRelated)')),make('button','cancel','\(BoostZap.cancel)')),
        make('div','foot',make('b'),make('span'))));
        """
        return script[..<open.lowerBound] + "const sheet=new CSSStyleSheet();sheet.replaceSync(`"
            + script[open.upperBound..<styled.lowerBound] + "`);root.adoptedStyleSheets=[sheet];" + made + script[end.upperBound...]
    }()

    /// What the shell runs in the page: 0 every little while with Zap on (the script, which stays once it is there, then
    /// what the popover hid since the last time), 1 Zap ends, 2 and 3 the pointer is on or off something it hid, 4 what
    /// it shows, for the checks.
    public static func zapExpression(_ step: Int) -> String {
        switch step {
        case 0: return zapScript + ";" + BoostZap.takeExpression
        case 1: return BoostZap.stopExpression
        case 2: return BoostZap.dimExpression(true)
        case 3: return BoostZap.dimExpression(false)
        case 4: return "window.__argoZap?window.__argoZap.state():''"
        default: return ""
        }
    }

    /// The Library's Boosts: "id\tname\thost\ton (1/0)" a line, by host.
    public static func list(_ boosts: [Boost]) -> String {
        boosts.sorted { ($0.host, $0.name) < ($1.host, $1.name) }
            .map { [$0.id.uuidString, $0.name, $0.host, $0.enabled ? "1" : "0"].joined(separator: "\t") }
            .joined(separator: "\n")
    }
}

/// Boosts (ABI 67): what a page on `url` gets by boosts.json's and settings.json's text (either NULL: none), as its
/// stylesheet, a unit separator (0x1F), then its script; "" for nothing.
@_cdecl("argo_core_boosts_page")
public func argo_core_boosts_page(_ boosts: UnsafePointer<CChar>?, _ settings: UnsafePointer<CChar>?,
                                  _ url: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let read = WindowsBoosts.read(boosts.map { String(cString: $0) })
    guard let page = WindowsBoosts.page(string(url), boosts: read,
                                        settings: settingsLoaded(settings.map { String(cString: $0) }).settings) else {
        return returned("")
    }
    return returned(page.css + "\u{1F}" + page.js)
}

/// New Boost: the boost of the site of `url`, as "id\n" then boosts.json's text with it (made when the site had none);
/// "" for a page that isn't a website.
@_cdecl("argo_core_boosts_for_site")
public func argo_core_boosts_for_site(_ boosts: UnsafePointer<CChar>?, _ url: UnsafePointer<CChar>?)
    -> UnsafeMutablePointer<CChar> {
    guard let made = WindowsBoosts.forSite(of: string(url), in: WindowsBoosts.read(boosts.map { String(cString: $0) }))
    else { return returned("") }
    return returned(made.boost.id.uuidString + "\n" + WindowsBoosts.write(made.boosts))
}

/// The editor page's state of boost `id` (a JSON object), "" for none.
@_cdecl("argo_core_boosts_editor")
public func argo_core_boosts_editor(_ boosts: UnsafePointer<CChar>?, _ id: UnsafePointer<CChar>?)
    -> UnsafeMutablePointer<CChar> {
    let wanted = string(id).lowercased()
    guard let b = WindowsBoosts.read(boosts.map { String(cString: $0) }).first(where: { $0.id.uuidString.lowercased() == wanted })
    else { return returned("") }
    return returned(WindowsBoosts.editorState(b))
}

/// boosts.json's text after the editor's change (WindowsBoosts.changing), "" for none.
@_cdecl("argo_core_boosts_change")
public func argo_core_boosts_change(_ boosts: UnsafePointer<CChar>?, _ id: UnsafePointer<CChar>?,
                                    _ key: UnsafePointer<CChar>?, _ value: UnsafePointer<CChar>?)
    -> UnsafeMutablePointer<CChar> {
    guard let changed = WindowsBoosts.changing(WindowsBoosts.read(boosts.map { String(cString: $0) }), id: string(id),
                                               key: string(key), value: string(value)) else { return returned("") }
    return returned(WindowsBoosts.write(changed))
}

/// Zap's expressions for the page, as WindowsBoosts.zapExpression.
@_cdecl("argo_core_boost_zap")
public func argo_core_boost_zap(_ step: Int32) -> UnsafeMutablePointer<CChar> {
    returned(WindowsBoosts.zapExpression(Int(step)))
}

/// The Library's Boosts, as WindowsBoosts.list.
@_cdecl("argo_core_boosts_list")
public func argo_core_boosts_list(_ boosts: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(WindowsBoosts.list(WindowsBoosts.read(boosts.map { String(cString: $0) })))
}
