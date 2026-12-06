import Foundation
#if canImport(Darwin)
import CoreFoundation
#endif

/// Whether a number JSONSerialization read was written `true` or `false`, not a number. Both arrive as
/// NSNumber; Windows and Linux have no CoreFoundation type ids to tell them apart, but keep booleans as
/// `c` (char) numbers, which JSON never produces otherwise.
enum JSONBoolean {
    static func isBoolean(_ value: Any) -> Bool {
        guard let number = value as? NSNumber else { return false }
        #if canImport(Darwin)
        return CFGetTypeID(number) == CFBooleanGetTypeID()
        #else
        return String(cString: number.objCType) == "c"
        #endif
    }
}
