import Foundation

/// Library destinations are stable so older commands and saved content keep their original meaning.
public enum LibraryPage: String, CaseIterable, Sendable {
    case media, downloads, easels, spaces, boosts, archive

    public static let destinations: [Self] = [.downloads, .media, .archive, .spaces, .boosts]

    public var title: String {
        switch self {
        case .downloads: "Downloads"
        case .media: "Media"
        case .archive: "Archived tabs"
        case .spaces: "Spaces"
        case .boosts: "Boosts"
        case .easels: "Easels"
        }
    }

    public var symbol: String {
        switch self {
        case .downloads: "arrow.down.circle"
        case .media: "photo.on.rectangle"
        case .archive: "archivebox"
        case .spaces: "square.on.square"
        case .boosts: "paintbrush.pointed"
        case .easels: "pencil.and.scribble"
        }
    }

    public var searchPrompt: String { "Search " + title.lowercased() }

    public static func downloadAge(_ date: Date, relativeTo now: Date, formatter: RelativeDateTimeFormatter) -> String {
        now.timeIntervalSince(date) < 60 ? "Just now" : formatter.localizedString(for: date, relativeTo: now)
    }

    public func itemSummary(shown: Int, total: Int) -> String {
        if shown < total { return "\(shown) of \(total)" }
        let noun: (String, String)
        switch self {
        case .downloads: noun = ("download", "downloads")
        case .media: noun = ("file", "files")
        case .archive: noun = ("tab", "tabs")
        case .spaces: noun = ("space", "spaces")
        case .boosts: noun = ("site", "sites")
        case .easels: noun = ("document", "documents")
        }
        return "\(total) " + (total == 1 ? noun.0 : noun.1)
    }
}
