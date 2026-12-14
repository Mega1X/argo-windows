import Foundation
import Testing

@testable import ArgoCoreC

/// Open Library… and View Media…: the pages Windows has, Media's files and Hide from Library.
struct LibraryTests {
    func text(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    @Test func itHasTheMacsPagesWindowsHas() {
        let lines = text(argo_core_library_pages()).split(separator: "\n").map(String.init)
        #expect(lines == ["downloads\tDownloads\tdownload\tdownloads\tSearch downloads",
                          "media\tMedia\tfile\tfiles\tSearch media",
                          "archive\tArchived tabs\ttab\ttabs\tSearch archived tabs",
                          "spaces\tSpaces\tspace\tspaces\tSearch spaces",
                          "boosts\tBoosts\tsite\tsites\tSearch boosts"])
    }

    @Test func everyFolderUntilSettingsPickSome() {
        #expect(text(argo_core_library_folders(nil)) == "documents\ndesktop\nscreenshots\ndownloads")
        #expect(text(argo_core_library_folders("{\"mediaFolders\": [\"desktop\"]}")) == "desktop")
    }

    @Test func mediaIsPicturesAndVideosNewestFirst() {
        let files = ["C:\\Users\\a\\Desktop\\notes.txt\t500", "C:\\Users\\a\\Desktop\\old.png\t100",
                     "C:\\Users\\a\\Desktop\\clip.MP4\t300", "C:\\Users\\a\\Desktop\\.hidden.png\t400",
                     "C:\\Users\\a\\Desktop\\old.png\t100", "C:\\Users\\a\\Desktop\\gone.jpg\t200"].joined(separator: "\n")
        let settings = "{\"mediaHidden\": [\"C:\\\\Users\\\\a\\\\Desktop\\\\gone.jpg\"]}"
        #expect(text(argo_core_library_media(files, settings, 10)) ==
            "C:\\Users\\a\\Desktop\\clip.MP4\t300\t1\nC:\\Users\\a\\Desktop\\old.png\t100\t0")
        #expect(text(argo_core_library_media(files, nil, 1)) == "C:\\Users\\a\\Desktop\\clip.MP4\t300\t1")
    }

    @Test func hideFromLibraryKeepsThePath() {
        let path = "C:\\Users\\a\\Pictures\\Screenshots\\shot.png"
        let written = text(argo_core_settings_set("{\"httpsOnly\": true}", "mediaHide", path))
        #expect(written.contains("\"mediaHidden\""))
        let again = text(argo_core_settings_set(written, "mediaHide", path))
        let object = try? JSONSerialization.jsonObject(with: Data(again.utf8)) as? [String: Any]
        #expect(object?["mediaHidden"] as? [String] == [path])
        #expect(object?["httpsOnly"] as? Bool == true)
        #expect(text(argo_core_library_media("\(path)\t5", again, 10)).isEmpty)
    }

    @Test func theBarOpensThem() {
        #expect(CommandBar.rows(for: "library", tabs: [], shown: nil, history: [], engine: .google).rows.first?.url == "openLibrary")
        #expect(CommandBar.rows(for: "view media", tabs: [], shown: nil, history: [], engine: .google).rows.first?.url == "viewMedia")
    }
}
