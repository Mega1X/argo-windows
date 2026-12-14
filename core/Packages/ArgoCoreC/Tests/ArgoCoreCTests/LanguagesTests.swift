import Foundation
import Testing

@testable import ArgoCoreC

/// Language Settings: the codes typed, cleaned as Chromium keeps them, and their names.
struct LanguagesTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    @Test func typedCodesBecomeChromiumsList() {
        #expect(take(argo_core_languages_clean("da, en-GB")) == "da,en-GB")
        #expect(take(argo_core_languages_clean("fr;de  en")) == "fr,de,en")
        #expect(take(argo_core_languages_clean("en, EN, en-US")) == "en,en-US")
        #expect(take(argo_core_languages_clean("<script>, en")) == "en")
        #expect(take(argo_core_languages_clean("  ")) == "")
    }

    @Test func theirNamesAreEnglish() {
        #expect(take(argo_core_languages_summary("da,en-GB")) == "Danish, English (United Kingdom)")
    }

    @Test func theBarOpensIt() {
        #expect(CommandBar.rows(for: "language settings", tabs: [], shown: nil, history: [], engine: .google).rows.first?.url == "languageSettings")
    }
}

/// Share…: Windows' Share window, from the bar.
struct ShareCommandTests {
    @Test func theBarOffersIt() {
        #expect(CommandBar.rows(for: "send link", tabs: [], shown: nil, history: [], engine: .google).rows.first?.url == "share")
        #expect(CommandBar.rows(for: "share", tabs: [], shown: nil, history: [], engine: .google).rows.contains { $0.url == "share" })
        #expect(IncognitoWindow.allows(command: "share"))
    }
}
