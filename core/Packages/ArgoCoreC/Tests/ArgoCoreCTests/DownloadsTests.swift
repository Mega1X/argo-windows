import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// Finished downloads in downloads.json, as the Mac keeps them, and the rows of its downloads tray.
struct DownloadsTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    let now = Date(timeIntervalSince1970: 1_800_000_000)

    /// What the Mac's DownloadHistory wrote (JSONStore: ISO 8601 dates), one entry from before profiles were kept.
    let mac = """
    [{"date": "2026-11-01T09:00:00Z", "id": "E0000000-0000-0000-0000-000000000001", "path": "/Users/a/Downloads/old.zip"},
     {"date": "2026-12-01T09:00:00Z", "id": "E0000000-0000-0000-0000-000000000002", "path": "/Users/a/Downloads/new.pdf",
      "profile": "Profile 2"}]
    """

    @Test func theMacsListIsReadAndAddedTo() throws {
        #expect(Downloads.entries(mac).map(\.path) == ["/Users/a/Downloads/old.zip", "/Users/a/Downloads/new.pdf"])
        let written = Downloads.adding(path: #"C:\Users\a\Downloads\report.pdf"#, profile: "Default", to: mac, now: now)
        let read = try Store.decoder.decode([DownloadList.Entry].self, from: Data(written.utf8))
        #expect(read.count == 3)
        #expect(read.last?.path == #"C:\Users\a\Downloads\report.pdf"#)
        #expect(read.last?.profile == "Default")
        #expect(read.last?.date == now)
        #expect(read.first?.profile == nil)  // older entries stay as they were
        #expect(Downloads.entries(nil).isEmpty)
        #expect(Downloads.entries("not json").isEmpty)
        #expect(Downloads.entries(Downloads.adding(path: "/a", profile: "Default", to: nil)).count == 1)
    }

    @Test func onlyTheNewestTwoHundredAreKept() {
        var json: String? = nil
        for i in 0..<205 { json = Downloads.adding(path: "/d/\(i)", profile: "Default", to: json, now: now) }
        let list = Downloads.entries(json)
        #expect(list.count == 200)
        #expect(list.first?.path == "/d/5")
        #expect(list.last?.path == "/d/204")
    }

    @Test func hidingKeepsTheFileAndTheOthers() {
        let left = Downloads.hiding(UUID(uuidString: "E0000000-0000-0000-0000-000000000001")!, in: mac)
        #expect(Downloads.entries(left).map(\.path) == ["/Users/a/Downloads/new.pdf"])
        #expect(Downloads.entries(take(argo_core_downloads_hide(mac, "not an id"))).count == 2)
    }

    @Test func theTrayListsTheNewestFilesStillThere() {
        var json: String? = nil
        for i in 0..<7 { json = Downloads.adding(path: "/d/\(i)", profile: "Default", to: json, now: now.addingTimeInterval(Double(i))) }
        let gone: Set<String> = ["/d/6"]
        let lines = Downloads.tray(json, limit: 5, now: now.addingTimeInterval(121), fileExists: { !gone.contains($0) })
            .split(separator: "\n").map { $0.split(separator: "\t", omittingEmptySubsequences: false).map(String.init) }
        #expect(lines.map { $0[1] } == ["/d/1", "/d/2", "/d/3", "/d/4", "/d/5"])  // oldest first, a deleted file left out
        #expect(lines.allSatisfy { UUID(uuidString: $0[0]) != nil })
        #expect(lines.first?[2] == "2 minutes ago")
        #expect(Downloads.tray(json, limit: 0, fileExists: { _ in true }).isEmpty)
    }

    @Test func aRunningDownloadSaysHowFarItIs() {
        #expect(take(argo_core_download_subtitle(0, 1_200_000, 3_000_000, 400_000)) == "1.2 MB of 3 MB — 400 KB/s")
        #expect(take(argo_core_download_subtitle(0, 980, 0, 0)) == "980 bytes")
        #expect(take(argo_core_download_subtitle(1, 0, 0, 0)) == "Paused")
        #expect(take(argo_core_download_subtitle(2, 0, 0, 0)) == "Failed to Download")
        #expect(take(argo_core_download_subtitle(3, 0, 0, 0)) == "Cancelled")
    }

    @Test func viewDownloadsIsACommand() {
        let r = CommandBar.rows(for: "downloads", tabs: [], shown: nil, history: [], engine: .google)
        #expect(r.rows.contains { $0.kind == .command && $0.url == "viewDownloads" && $0.title == "View Downloads…" })
    }

    @Test func theCFunctionsAddAndList() throws {
        let file = FileManager.default.temporaryDirectory.appendingPathComponent("argo-downloads-\(UUID().uuidString).txt")
        try Data("hello".utf8).write(to: file)
        defer { try? FileManager.default.removeItem(at: file) }
        let json = take(argo_core_downloads_add(nil, file.path, nil))
        #expect(Downloads.entries(json).first?.profile == "Default")
        let line = take(argo_core_downloads_tray(json, 5))
        #expect(line.split(separator: "\t").dropFirst().first.map(String.init) == file.path)
        let missing = take(argo_core_downloads_add(nil, file.path + ".gone", "Profile 3"))
        #expect(take(argo_core_downloads_tray(missing, 5)).isEmpty)
    }
}
