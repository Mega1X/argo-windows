import ArgoCore
import Foundation

/// Finished downloads kept in downloads.json as the Mac keeps them (DownloadHistory: `DownloadList.Entry`, newest
/// last, at most 200), the rows the Mac's downloads tray lists (`DownloadList.tray`) and the line under each
/// (`DownloadRow.subtitle`). Downloads still running are the shell's, as Chromium reports them.
public enum Downloads {
    /// The Mac's `DownloadHistory.listLimit`: the tray's rows.
    public static let trayLimit = 5
    /// DownloadHistory.add keeps the newest 200.
    public static let kept = 200

    public static func entries(_ json: String?) -> [DownloadList.Entry] {
        guard let json, let read = try? Store.decoder.decode([DownloadList.Entry].self, from: Data(json.utf8)) else { return [] }
        return read
    }

    static func text(_ entries: [DownloadList.Entry]) -> String {
        String(decoding: (try? Store.encoder.encode(entries)) ?? Data("[]".utf8), as: UTF8.self)
    }

    /// `json` (nil: no file yet) with a finished download at `path` added, as DownloadHistory.add does.
    /// `profile`: Chromium's folder of the profile it came in ("Default", "Profile <id>").
    public static func adding(path: String, profile: String, to json: String?, now: Date = Date()) -> String {
        var list = entries(json)
        list.append(DownloadList.Entry(id: UUID(), path: path, date: now, profile: profile))
        if list.count > kept { list.removeFirst(list.count - kept) }
        return text(list)
    }

    /// Tidy Downloads renamed a file, or took its old name back: the newest entry at `from` is at `to` now, as
    /// DownloadHistory.move does. Unchanged when no entry is at `from`.
    public static func moving(from: String, to: String, in json: String?) -> String {
        var list = entries(json)
        if let index = list.lastIndex(where: { $0.path == from }) {
            list[index].path = to
        }
        return text(list)
    }

    /// Hide from Library: the entry leaves the list, the file stays.
    public static func hiding(_ id: UUID, in json: String?) -> String {
        text(entries(json).filter { $0.id != id })
    }

    /// The tray's finished rows, oldest first: the newest `limit` files still on disk, each with how long ago it
    /// finished, as "id\tpath\tsubtitle" lines.
    public static func tray(_ json: String?, limit: Int, now: Date = Date(),
                            fileExists: (String) -> Bool = { FileManager.default.fileExists(atPath: $0) }) -> String {
        DownloadList.tray(entries: entries(json), live: [], limit: max(0, limit), fileExists: fileExists).compactMap { row in
            guard case .finished(let e) = row else { return nil }
            return "\(e.id.uuidString)\t\(e.path)\t\(DownloadRow.subtitle(.finished(at: e.date), now: now))"
        }.joined(separator: "\n")
    }

    /// The line under a download still listed by Chromium: state 0 running, 1 paused, 2 failed, 3 cancelled;
    /// bytesPerSecond 0 or less while unmeasured.
    public static func subtitle(state: Int32, received: Int64, total: Int64, bytesPerSecond: Double) -> String {
        let row: DownloadRow.State = switch state {
        case 1: .paused
        case 2: .failed
        case 3: .cancelled
        default: .downloading(received: received, total: total, bytesPerSecond: bytesPerSecond > 0 ? bytesPerSecond : nil)
        }
        return DownloadRow.subtitle(row, now: Date())
    }
}

@_cdecl("argo_core_downloads_add")
public func argo_core_downloads_add(_ json: UnsafePointer<CChar>?, _ path: UnsafePointer<CChar>?,
                                    _ profile: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let folder = string(profile)
    return returned(Downloads.adding(path: string(path), profile: folder.isEmpty ? "Default" : folder,
                                     to: json.map { String(cString: $0) }))
}

/// Tidy Downloads (ABI 72): downloads.json with the entry at `from` moved to `to` (Downloads.moving).
@_cdecl("argo_core_downloads_move")
public func argo_core_downloads_move(_ json: UnsafePointer<CChar>?, _ from: UnsafePointer<CChar>?,
                                     _ to: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(Downloads.moving(from: string(from), to: string(to), in: json.map { String(cString: $0) }))
}

@_cdecl("argo_core_downloads_hide")
public func argo_core_downloads_hide(_ json: UnsafePointer<CChar>?, _ id: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    let text = json.map { String(cString: $0) }
    guard let uuid = UUID(uuidString: string(id)) else { return returned(Downloads.text(Downloads.entries(text))) }
    return returned(Downloads.hiding(uuid, in: text))
}

@_cdecl("argo_core_downloads_tray")
public func argo_core_downloads_tray(_ json: UnsafePointer<CChar>?, _ limit: Int32) -> UnsafeMutablePointer<CChar> {
    returned(Downloads.tray(json.map { String(cString: $0) }, limit: Int(limit)))
}

@_cdecl("argo_core_download_subtitle")
public func argo_core_download_subtitle(_ state: Int32, _ received: Int64, _ total: Int64,
                                        _ bytesPerSecond: Double) -> UnsafeMutablePointer<CChar> {
    returned(Downloads.subtitle(state: state, received: received, total: total, bytesPerSecond: bytesPerSecond))
}
