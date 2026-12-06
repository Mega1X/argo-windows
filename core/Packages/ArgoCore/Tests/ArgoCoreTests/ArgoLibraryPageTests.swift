import Foundation
import Testing
@testable import ArgoCore

@Test func argoLibraryDestinationsAndFilteredCounts() {
    #expect(LibraryPage.destinations == [.downloads, .media, .archive, .spaces, .boosts])
    #expect(LibraryPage(rawValue: "easels") == .easels)
    #expect(LibraryPage.downloads.itemSummary(shown: 0, total: 0) == "0 downloads")
    #expect(LibraryPage.downloads.itemSummary(shown: 1, total: 1) == "1 download")
    #expect(LibraryPage.downloads.itemSummary(shown: 1, total: 8) == "1 of 8")
    #expect(LibraryPage.archive.itemSummary(shown: 2, total: 2) == "2 tabs")
    #expect(LibraryPage.media.searchPrompt == "Search media")
    let now = Date(timeIntervalSince1970: 200_000)
    let relative = RelativeDateTimeFormatter()
    relative.locale = Locale(identifier: "en_US")
    #expect(LibraryPage.downloadAge(now, relativeTo: now, formatter: relative) == "Just now")
    #expect(LibraryPage.downloadAge(now.addingTimeInterval(30), relativeTo: now, formatter: relative) == "Just now")
    #expect(LibraryPage.downloadAge(now.addingTimeInterval(-59), relativeTo: now, formatter: relative) == "Just now")
    #expect(LibraryPage.downloadAge(now.addingTimeInterval(-900), relativeTo: now, formatter: relative) == "15 minutes ago")
}
