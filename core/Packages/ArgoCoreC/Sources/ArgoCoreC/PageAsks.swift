import ArgoCore
import Foundation

/// What a page asks its browser for (the Mac's docs/web-features.md): the camera, a location and the other permissions,
/// a sign-in from its server, a link to another app and full screen. The engine draws none of these for Argo's tabs, so
/// Argo asks in a small window under the address field. This is what it asks, in the Mac's words where it has them.
public enum PageAsks {
    /// A question: its title, a line of detail ("" for none), and its two buttons.
    public struct Question: Equatable, Sendable {
        public var title: String
        public var detail: String
        public var yes: String
        public var no: String
        var text: String { [title, detail, yes, no].joined(separator: "\n") }
    }

    /// An origin or host as a question names it: https without its scheme, and a long one by its end, which is the part
    /// that says whose it is.
    static func name(_ origin: String) -> String {
        var shown = AppLinks.displayOrigin(origin.filter { !$0.isNewline })
        while shown.hasSuffix("/") { shown.removeLast() }
        return shown.count > 60 ? "…" + shown.suffix(59) : shown
    }

    /// cef_permission_request_types_t's bits as the Mac's kinds (PermissionPrompt.requests).
    static let promptKinds: [(bit: UInt32, kind: UInt)] = [
        (0, 1 << 19), (1, 1), (2, 1), (3, 1 << 25), (4, 1 << 5), (5, 1 << 10), (6, 1 << 23), (7, 1 << 11), (8, 4),
        (9, 1 << 21), (10, 1 << 24), (11, 1 << 12), (12, 2), (13, 1 << 13), (14, 1 << 14), (15, 8), (16, 1 << 15),
        (17, 1 << 16), (18, 1 << 17), (19, 1 << 18), (20, 1 << 9), (21, 1 << 20), (22, 1 << 26), (23, 1 << 6),
        (24, 1 << 27), (25, 1 << 7), (26, 1 << 7), (27, 1 << 8), (28, 1 << 22), (29, 1 << 28),
    ]

    static func kinds(prompt bits: UInt32) -> UInt {
        var kinds = promptKinds.reduce(UInt(0)) { bits & (1 << $1.bit) != 0 ? $0 | $1.kind : $0 }
        // A type a newer engine has and Argo can't name.
        if bits >> 30 != 0 { kinds |= 16 }
        return kinds
    }

    /// The question for a permission prompt.
    public static func permission(origin: String, prompt bits: UInt32) -> Question {
        Question(title: PermissionPrompt.message(origin: name(origin), kinds: kinds(prompt: bits)), detail: "",
                 yes: "Allow", no: "Block")
    }

    /// The question for the camera, the microphone or the screen (cef_media_access_permission_types_t: 1 microphone,
    /// 2 camera, 4 the PC's sound, 8 its screen). Nothing for no bits.
    public static func media(origin: String, bits: UInt32) -> Question? {
        guard bits & 15 != 0 else { return nil }
        if bits & 12 != 0 {
            let sound = bits & 4 != 0 ? " and what this PC plays" : ""
            return Question(title: "\(name(origin)) wants to share your screen",
                            detail: "It gets everything on your screens\(sound) until the page stops sharing or closes.",
                            yes: "Share Screen", no: "Don’t Share")
        }
        let kinds: UInt = (bits & 2 != 0 ? 1 : 0) | (bits & 1 != 0 ? 2 : 0)
        return Question(title: PermissionPrompt.message(origin: name(origin), kinds: kinds), detail: "", yes: "Allow", no: "Block")
    }

    /// The question for a server's own sign-in (HTTP Basic, Digest, NTLM), or nil when it isn't asked: only the server
    /// of the page being opened may ask, or a proxy, so a picture from another site can't put up a sign-in over a page.
    public static func signIn(host: String, port: Int, isProxy: Bool, navigated: String, origin: String) -> Question? {
        guard !host.isEmpty else { return nil }
        let shown = name([80, 443].contains(port) ? host : "\(host):\(port)")
        if isProxy {
            return Question(title: "The proxy \(shown) asks for a user name and password", detail: "", yes: "Sign In", no: "Cancel")
        }
        guard let page = URL(string: navigated), page.host(percentEncoded: false)?.lowercased() == host.lowercased() else { return nil }
        let plain = page.scheme?.lowercased() != "https"
        return Question(title: "\(shown) asks for a user name and password",
                        detail: plain ? "Your connection to this site isn’t private." : "", yes: "Sign In", no: "Cancel")
    }

    /// Schemes never handed to Windows, beside the Mac's: ones whose own app has let a web page run something.
    static let refusedOnWindows: Set<String> = [
        "ms-msdt", "ms-appinstaller", "ms-officecmd", "search-ms", "search", "ms-search", "argo", "cra", "ms-cxh", "ms-cxh-full",
    ]

    /// What an address a page asks for is: "page" (the engine loads it), "ask", "open" (mail) or "refuse".
    public static func appLink(_ url: String) -> String {
        let scheme = url.prefix { $0 != ":" }.lowercased()
        if refusedOnWindows.contains(scheme) { return "refuse" }
        switch AppLinks.kind(of: url) {
        case .page: return "page"
        case .asksFirst: return "ask"
        case .opens: return "open"
        case .refused: return "refuse"
        }
    }

    /// The Mac's "Open Spotify?" for the page `page`.
    public static func openApp(_ app: String, page: String) -> Question {
        let host = URL(string: page)?.host(percentEncoded: false) ?? "This site"
        let ask = AppLinks.ask(app: app.filter { !$0.isNewline }, initiator: nil, rememberable: false, pageHost: name(host))
        return Question(title: ask.title, detail: ask.message, yes: "Open", no: "Cancel")
    }

    /// The address Windows gets: characters a command line could read as its own are %-encoded, as Chrome does. nil for
    /// one too long, which some apps cut short.
    public static func handedOver(_ url: String) -> String? {
        guard url.utf8.count <= 2048, appLink(url) == "ask" || appLink(url) == "open" else { return nil }
        var out = ""
        for byte in url.utf8 {
            switch byte {
            case 0x21, 0x23...0x26, 0x28...0x3B, 0x3D, 0x3F...0x5B, 0x5D, 0x5F, 0x61...0x7A, 0x7E: out.append(Character(UnicodeScalar(byte)))
            default: out += String(format: "%%%02X", byte)
            }
        }
        return out
    }

    /// What shows for a moment over a page that filled the screen.
    public static func fullScreenNotice(_ page: String) -> String {
        let host = URL(string: page)?.host(percentEncoded: false) ?? ""
        return host.isEmpty ? "Press Esc to leave full screen" : "\(name(host)) is full screen. Press Esc to leave"
    }
}

/// What a page asks for (ABI 85). Each question is "<title>\n<detail>\n<yes>\n<no>". A permission prompt's, by the
/// engine's bits.
@_cdecl("argo_core_ask_permission")
public func argo_core_ask_permission(_ origin: UnsafePointer<CChar>?, _ bits: UInt32) -> UnsafeMutablePointer<CChar> {
    returned(PageAsks.permission(origin: string(origin), prompt: bits).text)
}

/// The camera's, microphone's or screen's question, or "".
@_cdecl("argo_core_ask_media")
public func argo_core_ask_media(_ origin: UnsafePointer<CChar>?, _ bits: UInt32) -> UnsafeMutablePointer<CChar> {
    returned(PageAsks.media(origin: string(origin), bits: bits)?.text ?? "")
}

/// A server's sign-in, or "" when it isn't asked. `navigated`: the page last being opened in the tab.
@_cdecl("argo_core_ask_sign_in")
public func argo_core_ask_sign_in(_ host: UnsafePointer<CChar>?, _ port: Int32, _ isProxy: Int32,
                                  _ navigated: UnsafePointer<CChar>?, _ origin: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(PageAsks.signIn(host: string(host), port: Int(port), isProxy: isProxy != 0, navigated: string(navigated),
                             origin: string(origin))?.text ?? "")
}

/// "page", "ask", "open" or "refuse" for an address a page asks for.
@_cdecl("argo_core_app_link")
public func argo_core_app_link(_ url: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(PageAsks.appLink(string(url)))
}

/// "Open <app>?" for a page.
@_cdecl("argo_core_ask_app")
public func argo_core_ask_app(_ app: UnsafePointer<CChar>?, _ page: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(PageAsks.openApp(string(app), page: string(page)).text)
}

/// Another app's address as Windows gets it, or "".
@_cdecl("argo_core_app_link_handed")
public func argo_core_app_link_handed(_ url: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(PageAsks.handedOver(string(url)) ?? "")
}

/// The words over a page that filled the screen.
@_cdecl("argo_core_full_screen_notice")
public func argo_core_full_screen_notice(_ page: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(PageAsks.fullScreenNotice(string(page)))
}
