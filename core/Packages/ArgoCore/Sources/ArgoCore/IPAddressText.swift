import Foundation

/// IP addresses read from text the way the C library's inet_pton and inet_aton read them, in Swift, because
/// Windows' C library has no inet_aton and its in_addr differs. Apple platforms and Linux keep calling the
/// C functions; IPAddressTextTests checks these against them there.
public enum IPAddressText {
    /// inet_pton(AF_INET): exactly four decimal parts of 0–255, without leading zeros.
    public static func strictV4(_ s: String) -> [UInt8]? {
        let parts = s.split(separator: ".", omittingEmptySubsequences: false)
        guard parts.count == 4 else { return nil }
        var out: [UInt8] = []
        for p in parts {
            guard !p.isEmpty, p.count <= 3, p.allSatisfy({ $0.isASCII && $0.isNumber }) else { return nil }
            if p.count > 1, p.first == "0" { return nil }
            guard let v = Int(p), v <= 255 else { return nil }
            out.append(UInt8(v))
        }
        return out
    }

    /// inet_aton: one to four parts, each decimal, octal (leading 0) or hex (0x); the last part fills the
    /// bytes the others leave (127.1 is 127.0.0.1, 2130706433 is too). The address as a host-order number.
    public static func looseV4(_ s: String) -> UInt32? {
        let parts = s.split(separator: ".", omittingEmptySubsequences: false)
        guard (1...4).contains(parts.count) else { return nil }
        var values: [UInt64] = []
        for p in parts {
            var digits = Substring(p), radix = 10
            if digits.lowercased().hasPrefix("0x") { digits = digits.dropFirst(2); radix = 16 }
            else if digits.count > 1, digits.first == "0" { digits = digits.dropFirst(); radix = 8 }
            guard !digits.isEmpty || p == "0" else { return nil }
            guard digits.allSatisfy({ $0.isASCII }), let v = UInt64(digits, radix: radix), v <= UInt64(UInt32.max) else { return nil }
            values.append(v)
        }
        let last = values.removeLast()
        guard values.allSatisfy({ $0 <= 255 }) else { return nil }
        let lastBits = 32 - 8 * values.count
        guard lastBits == 32 || last < (UInt64(1) << UInt64(lastBits)) else { return nil }
        var a: UInt64 = 0
        for (i, v) in values.enumerated() { a |= v << UInt64(24 - 8 * i) }
        return UInt32(a | last)
    }

    /// inet_pton(AF_INET6): eight groups of up to four hex digits, one `::` for a run of zero groups, and an
    /// IPv4 address in place of the last two groups. The sixteen bytes.
    public static func v6(_ s: String) -> [UInt8]? {
        guard !s.isEmpty else { return nil }
        var head: [UInt16] = [], tail: [UInt16] = [], sawGap = false
        let halves = s.components(separatedBy: "::")
        guard halves.count <= 2 else { return nil }
        sawGap = halves.count == 2
        func groups(_ text: String, allowV4: Bool) -> [UInt16]? {
            if text.isEmpty { return [] }
            let items = text.split(separator: ":", omittingEmptySubsequences: false)
            var out: [UInt16] = []
            for (i, item) in items.enumerated() {
                if allowV4, i == items.count - 1, item.contains(".") {
                    guard let b = strictV4(String(item)) else { return nil }
                    out.append(UInt16(b[0]) << 8 | UInt16(b[1])); out.append(UInt16(b[2]) << 8 | UInt16(b[3]))
                    continue
                }
                guard (1...4).contains(item.count), item.allSatisfy({ $0.isHexDigit && $0.isASCII }), let v = UInt16(item, radix: 16) else { return nil }
                out.append(v)
            }
            return out
        }
        if sawGap {
            guard let h = groups(halves[0], allowV4: false), let t = groups(halves[1], allowV4: true) else { return nil }
            head = h; tail = t
            guard head.count + tail.count <= 7 else { return nil }
        } else {
            guard let h = groups(halves[0], allowV4: true), h.count == 8 else { return nil }
            head = h
        }
        let all = head + Array(repeating: 0, count: 8 - head.count - tail.count) + tail
        return all.flatMap { [UInt8($0 >> 8), UInt8($0 & 0xff)] }
    }
}

#if os(Windows)
// sysexits.h, which Windows' C library doesn't have.
let EX_USAGE: Int32 = 64
let EX_CONFIG: Int32 = 78
#endif
