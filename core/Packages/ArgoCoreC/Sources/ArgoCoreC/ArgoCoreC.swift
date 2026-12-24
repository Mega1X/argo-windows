import ArgoCore
import Foundation

// The functions declared in include/argo_core.h. Each takes and gives plain C types and calls ArgoCore; nothing
// decides anything here. A returned string is allocated here and freed by argo_core_free, so callers built with
// another C runtime (the shell links it statically) never free memory they didn't allocate.

let abi: Int32 = 100
let upstream = "7780b48"

/// JSONStore's coders on the Mac (Sources/Argo/Services/Persistence.swift): what Argo writes and reads.
enum Store {
    static let encoder: JSONEncoder = {
        let e = JSONEncoder()
        e.outputFormatting = [.prettyPrinted, .sortedKeys]
        e.dateEncodingStrategy = .iso8601
        return e
    }()
    static let decoder: JSONDecoder = {
        let d = JSONDecoder()
        d.dateDecodingStrategy = .iso8601
        return d
    }()
}

func string(_ p: UnsafePointer<CChar>?) -> String { p.map { String(cString: $0) } ?? "" }

func returned(_ s: String) -> UnsafeMutablePointer<CChar> {
    let bytes = Array(s.utf8CString)
    let p = UnsafeMutablePointer<CChar>.allocate(capacity: bytes.count)
    p.initialize(from: bytes, count: bytes.count)
    return p
}

func engine(_ p: UnsafePointer<CChar>?) -> SearchEngine { SearchEngine(rawValue: string(p).lowercased()) ?? .google }

/// What argo_core_navigation_for answers, in Swift.
public func navigation(typed: String, engine: SearchEngine) -> String {
    let t = typed.trimmingCharacters(in: .whitespaces)
    guard !t.isEmpty else { return "" }
    return TypedURL.navigation(typed: t, rowURL: nil, rowIsForTyped: false) ?? engine.searchURL(t)
}

/// What argo_core_close_successor answers, in Swift.
public func closeSuccessor(closing: Int, previous: Int?, count: Int) -> Int? {
    guard count > 0 else { return nil }
    let list = Array(0..<count)
    return CloseSuccessor.next(closing: closing, previous: previous, hasPage: { list.contains($0) }, list: list)
}

/// What argo_core_sidebar_normalized answers, in Swift: the text and whether it read.
public func sidebarNormalized(_ json: String?) -> (text: String, ok: Bool) {
    var ok = false
    var document = SidebarDocument.fresh()
    if let json, let read = try? Store.decoder.decode(SidebarDocument.self, from: Data(json.utf8)) { document = read; ok = true }
    let data = (try? Store.encoder.encode(document)) ?? Data("{}".utf8)
    return (String(decoding: data, as: UTF8.self), ok)
}

/// settings.json as the Mac loads it (SidebarStore: decode, then the one-time toolbar migration, which has no Arc to
/// ask on Windows) and saves it.
public func settingsLoaded(_ json: String?) -> (settings: AppSettings, ok: Bool) {
    guard let json, var read = try? Store.decoder.decode(AppSettings.self, from: Data(json.utf8)) else { return (AppSettings(), false) }
    read.migrateToolbarDefault(arcShowsToolbar: nil)
    return (read, true)
}

@_cdecl("argo_core_abi")
public func argo_core_abi() -> Int32 { abi }

@_cdecl("argo_core_free")
public func argo_core_free(_ p: UnsafeMutablePointer<CChar>?) { p?.deallocate() }

@_cdecl("argo_core_upstream")
public func argo_core_upstream() -> UnsafeMutablePointer<CChar> { returned(upstream) }

@_cdecl("argo_core_navigation_for")
public func argo_core_navigation_for(_ typed: UnsafePointer<CChar>?, _ e: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(navigation(typed: string(typed), engine: engine(e)))
}

@_cdecl("argo_core_looks_like_url")
public func argo_core_looks_like_url(_ typed: UnsafePointer<CChar>?) -> Int32 {
    TypedURL.looksLikeURL(string(typed)) ? 1 : 0
}

@_cdecl("argo_core_search_url")
public func argo_core_search_url(_ e: UnsafePointer<CChar>?, _ query: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(engine(e).searchURL(string(query)))
}

@_cdecl("argo_core_close_successor")
public func argo_core_close_successor(_ closing: Int, _ previous: Int, _ count: Int) -> Int {
    closeSuccessor(closing: closing, previous: previous >= 0 && previous < count ? previous : nil, count: count) ?? -1
}

@_cdecl("argo_core_clean_url")
public func argo_core_clean_url(_ url: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(CleanURL.withoutTrackers(string(url)))
}

@_cdecl("argo_core_lookout_is_safe")
public func argo_core_lookout_is_safe(_ url: UnsafePointer<CChar>?) -> Int32 {
    Lookout.isSafe(string(url)) ? 1 : 0
}

@_cdecl("argo_core_sidebar_normalized")
public func argo_core_sidebar_normalized(_ json: UnsafePointer<CChar>?, _ ok: UnsafeMutablePointer<Int32>?) -> UnsafeMutablePointer<CChar> {
    let result = sidebarNormalized(json.map { String(cString: $0) })
    ok?.pointee = result.ok ? 1 : 0
    return returned(result.text)
}

@_cdecl("argo_core_settings_normalized")
public func argo_core_settings_normalized(_ json: UnsafePointer<CChar>?, _ ok: UnsafeMutablePointer<Int32>?) -> UnsafeMutablePointer<CChar> {
    let result = settingsLoaded(json.map { String(cString: $0) })
    ok?.pointee = result.ok ? 1 : 0
    let data = (try? Store.encoder.encode(result.settings)) ?? Data("{}".utf8)
    return returned(String(decoding: data, as: UTF8.self))
}

@_cdecl("argo_core_settings_search_engine")
public func argo_core_settings_search_engine(_ json: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(settingsLoaded(json.map { String(cString: $0) }).settings.searchEngine.rawValue)
}

/// Settings ▸ Privacy's switches the shell applies itself, as "name=0|1" lines, and the most panes a split holds
/// (splitPanes, SplitPaneLimit: four, eight with splitMorePanes), and the websites' appearance as Chromium's colour mode
/// (websiteAppearance, WebsiteAppearance.chromiumMode: 0 Windows', 1 light, 2 dark), and the sidebar's side (sidebarRight): httpsOnly ("Always use secure
/// connections", Chrome's HTTPS-Only Mode), blockCookieBanners and blockAdsAndTrackers. The Mac's defaults when
/// settings.json is missing or unreadable.
public func privacySwitches(_ json: String?) -> String {
    let s = settingsLoaded(json).settings
    func bit(_ on: Bool) -> String { on ? "1" : "0" }
    return ["httpsOnly=\(bit(s.httpsOnly))", "blockCookieBanners=\(bit(s.blockCookieBanners))",
            "blockAdsAndTrackers=\(bit(s.blockAdsAndTrackers))", "searchSuggestions=\(bit(s.searchSuggestions))",
            "splitPanes=\(SplitPaneLimit.maximum(morePanes: s.splitMorePanes))",
            "linksInFront=\(bit(s.openLinksInForeground))",
            "websiteAppearance=\(s.websiteAppearance.chromiumMode)",
            "sidebarRight=\(bit(s.sidebarSide == .right))"].joined(separator: "\n")
}

@_cdecl("argo_core_settings_privacy")
public func argo_core_settings_privacy(_ json: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(privacySwitches(json.map { String(cString: $0) }))
}

/// Settings ▸ Privacy ▸ "Block cookie banners" (off by default), as the Mac app applies it: CookieBanners' stylesheet
/// adopted by each page from Argo's own isolated world, never the page's, except on a site whose filtering was paused.
/// The script the shell has the engine run at the start of every document; empty when the switch is off.
public func cookieBannerScript(_ json: String?) -> String {
    let settings = settingsLoaded(json).settings
    guard settings.blockCookieBanners else { return "" }
    func literal(_ value: Any) -> String {
        let data = (try? JSONSerialization.data(withJSONObject: value, options: [.sortedKeys])) ?? Data("[]".utf8)
        return String(decoding: data, as: UTF8.self)
    }
    let paused = (settings.pausedFilterHosts ?? []).sorted()
    return "(()=>{const paused=\(literal(paused));if(paused.includes(location.hostname))return;"
        + "const s=new CSSStyleSheet();s.replaceSync(\(literal([CookieBanners.css]))[0]);"
        + "document.adoptedStyleSheets=[...document.adoptedStyleSheets,s];})()"
}

@_cdecl("argo_core_cookie_banner_script")
public func argo_core_cookie_banner_script(_ json: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(cookieBannerScript(json.map { String(cString: $0) }))
}
