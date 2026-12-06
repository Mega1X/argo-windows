// Foundation pieces that swift-corelibs-foundation (Windows, Linux) leaves out, in the one shape ArgoCore uses
// them. English only, as every ArgoCore caller asks for en_US.
#if !canImport(Darwin)
import Foundation

public final class RelativeDateTimeFormatter {
    public enum UnitsStyle { case full, spellOut, short, abbreviated }
    public var locale: Locale = Locale(identifier: "en_US")
    public var unitsStyle: UnitsStyle = .full
    public init() {}

    public func localizedString(for date: Date, relativeTo now: Date) -> String {
        localizedString(fromTimeInterval: date.timeIntervalSince(now))
    }

    /// "5 minutes ago", "in 2 days": the largest whole unit, as Foundation's numeric style writes it.
    public func localizedString(fromTimeInterval interval: TimeInterval) -> String {
        let units: [(String, Double)] = [("year", 365 * 86400), ("month", 30 * 86400), ("week", 7 * 86400),
                                         ("day", 86400), ("hour", 3600), ("minute", 60), ("second", 1)]
        let magnitude = abs(interval)
        let (name, size) = units.first { magnitude >= $0.1 } ?? ("second", 1)
        let n = Int(magnitude / size)
        let phrase = "\(n) \(name)\(n == 1 ? "" : "s")"
        return interval < 0 ? phrase + " ago" : "in " + phrase
    }
}
#endif
