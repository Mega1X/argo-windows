import ArgoCore
import Foundation

/// Language Settings (the Mac's command, which opens Chromium's page for the space's profile; `BrowserLanguages` in
/// ArgoCore): the languages websites are asked for, most wanted first (`intl.accept_languages`, the Accept-Language
/// header and `navigator.languages`). Windows has no Chromium settings page, so the window's panel takes the codes as
/// typed ("da, en-GB") and shows their names.
public enum WebsiteLanguages {
    /// The codes in what was typed, commas, semicolons or spaces between them, each once, in order: "da,en-GB".
    public static func cleaned(_ typed: String) -> String {
        let commas = typed.replacingOccurrences(of: ";", with: ",")
            .split(whereSeparator: { $0 == " " || $0 == "\t" }).joined(separator: ",")
        return BrowserLanguages.codes(commas).joined(separator: ",")
    }

    /// "Danish, English (United Kingdom)" for "da,en-GB".
    public static func summary(_ codes: String) -> String {
        BrowserLanguages.summary(BrowserLanguages.codes(codes))
    }
}

/// Language Settings (ABI 62): the typed codes cleaned to Chromium's form, "" when none is left.
@_cdecl("argo_core_languages_clean")
public func argo_core_languages_clean(_ typed: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(WebsiteLanguages.cleaned(string(typed)))
}

/// The codes' English names, comma-separated (ABI 62).
@_cdecl("argo_core_languages_summary")
public func argo_core_languages_summary(_ codes: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(WebsiteLanguages.summary(string(codes)))
}
