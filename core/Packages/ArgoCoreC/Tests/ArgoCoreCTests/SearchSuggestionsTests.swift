import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// The search engine's own suggestions, as the Mac's command bar takes and lists them.
@Suite(.serialized) struct SearchSuggestionsTests {
    static let google = #"["argo",["argo browser","argo movie","https://argo.example/"],["","",""],[],{"google:suggesttype":["QUERY","QUERY","NAVIGATION"]}]"#

    @Test func theAnswerIsReadAsTheMacReadsIt() {
        let items = SearchSuggestions.parse(Data(Self.google.utf8))
        #expect(items.map(\.text) == ["argo browser", "argo movie", "argo.example"])
        #expect(items.last?.url == "https://argo.example/")
        let plain = SearchSuggestions.parse(Data(#"["argo",["argo browser","argo ship"]]"#.utf8))
        #expect(plain.map(\.text) == ["argo browser", "argo ship"])
        #expect(plain.allSatisfy { $0.url == nil })
        let sums = SearchSuggestions.parse(Data(#"["2+2",["= 4","2+2 meaning"],[],[],{"google:suggesttype":["CALCULATOR","QUERY"]}]"#.utf8))
        #expect(sums.map(\.text) == ["2+2 meaning"])
        #expect(SearchSuggestions.parse(Data("<html>".utf8)).isEmpty)
    }

    @Test func onlyTextIsAskedAboutAndOnlyWhileTheSwitchIsOn() {
        SearchSuggestions.reset()
        #expect(SearchSuggestions.ask("argo", engine: .google, on: true)
            == "https://www.google.com/complete/search?client=chrome&ie=utf-8&oe=utf-8&q=argo")
        #expect(SearchSuggestions.ask("argo ship", engine: .duckduckgo, on: true) == "https://duckduckgo.com/ac/?type=list&q=argo%20ship")
        #expect(SearchSuggestions.ask("argo", engine: .google, on: false) == nil)
        #expect(SearchSuggestions.ask("   ", engine: .google, on: true) == nil)
        #expect(SearchSuggestions.ask("https://example.com/a", engine: .google, on: true) == nil)
        SearchSuggestions.answered("argo", engine: .google, body: Self.google)
        #expect(SearchSuggestions.ask("argo", engine: .google, on: true) == nil)
        SearchSuggestions.reset()
    }

    @Test func theyFillTheBarUpToFiveRows() {
        SearchSuggestions.reset()
        _ = SearchSuggestions.ask("argo", engine: .google, on: true)
        SearchSuggestions.answered("argo", engine: .google, body: Self.google)
        let result = CommandBar.rows(for: "argo", tabs: [], shown: nil, history: [], engine: .google, suggestions: true)
        #expect(result.rows.first?.id == "typed")
        #expect(result.rows.dropFirst().map(\.title) == ["argo browser", "argo movie", "argo.example"])
        #expect(result.rows[1].kind == .search)
        #expect(result.rows[1].url == "https://www.google.com/search?q=argo%20browser")
        #expect(result.rows[3].kind == .history)
        #expect(result.rows[3].url == "https://argo.example/")
        #expect(result.rows.count <= CommandBarRowWindow.visibleRows)
        // Off: none.
        let off = CommandBar.rows(for: "argo", tabs: [], shown: nil, history: [], engine: .google, suggestions: false)
        #expect(off.rows.map(\.id) == ["typed"])
        SearchSuggestions.reset()
    }

    @Test func theLastAnswerHoldsTheBarWhileTheNextLoads() {
        SearchSuggestions.reset()
        _ = SearchSuggestions.ask("argo", engine: .google, on: true)
        SearchSuggestions.answered("argo", engine: .google, body: Self.google)
        _ = SearchSuggestions.ask("argo m", engine: .google, on: true)
        #expect(SearchSuggestions.items(for: "argo m", engine: .google).first?.text == "argo movie")
        // An answer that never came stops holding it.
        SearchSuggestions.answered("argo m", engine: .google, body: nil)
        #expect(SearchSuggestions.items(for: "argo m", engine: .google).isEmpty)
        SearchSuggestions.reset()
    }

    @Test func aPageAlreadyListedIsntListedAgain() {
        SearchSuggestions.reset()
        _ = SearchSuggestions.ask("argo", engine: .google, on: true)
        SearchSuggestions.answered("argo", engine: .google, body: Self.google)
        let tabs = [CommandBar.Tab(title: "Argo", url: "https://argo.example/", age: 10),
                    CommandBar.Tab(title: "Other", url: "https://other.example/", age: 10)]
        let result = CommandBar.rows(for: "argo", tabs: tabs, shown: 1, history: [], engine: .google, suggestions: true)
        #expect(result.rows.filter { $0.url == "https://argo.example/" }.count == 1)
        SearchSuggestions.reset()
    }

    @Test func throughTheCFunctions() {
        SearchSuggestions.reset()
        let url = argo_core_search_suggest_url("argo", "google", 1)
        defer { argo_core_free(url) }
        #expect(String(cString: url).hasPrefix("https://www.google.com/complete/search"))
        #expect(argo_core_search_suggestions_answered("argo", "google", Self.google) == 3)
        let rows = argo_core_command_bar("argo", "", -1, "google", nil, nil, 1, nil)
        defer { argo_core_free(rows) }
        #expect(String(cString: rows).contains("search\t-1\thttps://www.google.com/search?q=argo%20movie\targo movie\t"))
        argo_core_search_suggestions_reset()
        #expect(SearchSuggestions.items(for: "argo", engine: .google).isEmpty)
    }
}
