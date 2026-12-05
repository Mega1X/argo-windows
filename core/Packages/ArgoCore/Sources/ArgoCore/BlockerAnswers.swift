import Foundation

/// The engine's running answers (`ArgoEngineRuntime.filterAnswers`, "allow=… block=… standin=… hold=… pageFilter=…
/// released=… lastHeld=…") as the counts Argo's log may keep: numbers only. The released embeds and the last held
/// script are addresses and never reach the log.
public struct BlockerAnswers: Equatable, Sendable {
    public var blocked = 0
    public var standIns = 0
    public var held = 0
    public var pagesFiltered = 0

    public init(blocked: Int = 0, standIns: Int = 0, held: Int = 0, pagesFiltered: Int = 0) {
        self.blocked = blocked
        self.standIns = standIns
        self.held = held
        self.pagesFiltered = pagesFiltered
    }

    public init(engine text: String) {
        for part in text.split(separator: " ") {
            guard let eq = part.firstIndex(of: "="), let n = Int(part[part.index(after: eq)...]) else { continue }
            switch part[..<eq] {
            case "block": blocked = n
            case "standin": standIns = n
            case "hold": held = n
            case "pageFilter": pagesFiltered = n
            default: continue
            }
        }
    }

    /// "since launch: 41 blocked, 3 stand-ins, 2 held, 12 pages filtered before drawing"
    public var line: String {
        "since launch: \(blocked) blocked, \(standIns) stand-ins, \(held) held, \(pagesFiltered) pages filtered before drawing"
    }
}
