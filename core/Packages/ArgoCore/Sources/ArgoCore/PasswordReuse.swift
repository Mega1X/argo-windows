import Foundation

/// Notices a password saved for one site being typed on another. Argo keeps, per saved sign-in, only a
/// salted PBKDF2-HMAC-SHA256 hash with a salt of its own, never the password; nothing leaves this Mac.
///
/// The app calls `check` once per typed password, when the field loses focus or the form is submitted,
/// never per keystroke, and off the main thread: each record costs one PBKDF2 run (about 3.6 ms in a
/// release build on an M2 at `iterations`), so a hundred saved sign-ins take about a third of a second.
public enum PasswordReuse {
    /// PBKDF2 rounds for new records. Stored in each record, so raising it later keeps old records readable.
    public static let iterations = 6_000

    public struct Record: Codable, Equatable, Sendable {
        /// The registrable domain the password is saved for.
        public var site: String
        public var salt: Data
        public var hash: Data
        public var iterations: Int
        public init(site: String, salt: Data, hash: Data, iterations: Int) {
            self.site = site; self.salt = salt; self.hash = hash; self.iterations = iterations
        }
    }

    /// 16 random bytes for a new record. Tests pass a seeded generator.
    public static func newSalt<G: RandomNumberGenerator>(using generator: inout G) -> Data {
        Data((0..<16).map { _ in UInt8.random(in: .min ... .max, using: &generator) })
    }

    public static func newSalt() -> Data {
        var g = SystemRandomNumberGenerator()
        return newSalt(using: &g)
    }

    /// The record for `password` saved on `site` (a host or registrable domain), hashed with `salt`.
    public static func makeRecord(password: String, site: String, salt: Data, iterations: Int = iterations) -> Record {
        Record(site: siteOf(site), salt: salt, hash: Data(PasswordSHA256.pbkdf2(password: bytes(password), salt: [UInt8](salt), iterations: iterations)),
               iterations: iterations)
    }

    /// The other site whose saved password is `typed`, when typed on `onSite`; nil on the same site or no match.
    public static func check(typed: String, onSite: String, records: [Record]) -> String? {
        guard !typed.isEmpty else { return nil }
        let here = siteOf(onSite), password = bytes(typed)
        for r in records where r.site != here && r.iterations > 0 {
            let h = PasswordSHA256.pbkdf2(password: password, salt: [UInt8](r.salt), iterations: r.iterations)
            if h.count == r.hash.count, zip(h, r.hash).reduce(0, { $0 | ($1.0 ^ $1.1) }) == 0 { return r.site }
        }
        return nil
    }

    private static func siteOf(_ host: String) -> String { SiteKey.site(ofHost: host.lowercased()) }
    private static func bytes(_ s: String) -> [UInt8] { Array(s.precomposedStringWithCanonicalMapping.utf8) }
}

/// SHA-256 (FIPS 180-4) and PBKDF2-HMAC-SHA256 (RFC 8018), written here because ArgoCore imports only Foundation.
enum PasswordSHA256 {
    private static let k: [UInt32] = [
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01,
        0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc,
        0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
        0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08,
        0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
        0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
    ]
    private static let initial: [UInt32] = [0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19]

    static func hash(_ message: [UInt8]) -> [UInt8] { digest(state: initial, message, prefixLength: 0) }

    /// Runs the blocks of `message` (and its padding) from `state`, as though `prefixLength` bytes came before it.
    private static func digest(state: [UInt32], _ message: [UInt8], prefixLength: Int) -> [UInt8] {
        var data = message
        let bits = UInt64(prefixLength + message.count) * 8
        data.append(0x80)
        while data.count % 64 != 56 { data.append(0) }
        for i in (0..<8).reversed() { data.append(UInt8(truncatingIfNeeded: bits >> (UInt64(i) * 8))) }
        var h = state
        for start in stride(from: 0, to: data.count, by: 64) { compress(&h, data[start..<start + 64]) }
        return h.flatMap { v in (0..<4).map { UInt8(truncatingIfNeeded: v >> (24 - $0 * 8)) } }
    }

    private static func compress(_ h: inout [UInt32], _ block: ArraySlice<UInt8>) {
        let b = Array(block)
        let words = (0..<16).map { word(b, $0) }
        var w = [UInt32](repeating: 0, count: 64)
        compress(&h, words, &w)
    }

    /// One block of 16 big-endian words; `w` is 64 words of scratch, passed in so PBKDF2's loop allocates nothing.
    private static func compress(_ h: inout [UInt32], _ block: [UInt32], _ w: inout [UInt32]) {
        var (a, b, c, d, e, f, g, hh) = (h[0], h[1], h[2], h[3], h[4], h[5], h[6], h[7])
        w.withUnsafeMutableBufferPointer { w in
            k.withUnsafeBufferPointer { k in
                for i in 0..<16 { w[i] = block[i] }
                for i in 16..<64 {
                    let s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3)
                    let s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10)
                    w[i] = w[i - 16] &+ s0 &+ w[i - 7] &+ s1
                }
                for i in 0..<64 {
                    let t1 = hh &+ (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) &+ ((e & f) ^ (~e & g)) &+ k[i] &+ w[i]
                    let t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) &+ ((a & b) ^ (a & c) ^ (b & c))
                    (hh, g, f, e, d, c, b, a) = (g, f, e, d &+ t1, c, b, a, t1 &+ t2)
                }
            }
        }
        h[0] = h[0] &+ a; h[1] = h[1] &+ b; h[2] = h[2] &+ c; h[3] = h[3] &+ d
        h[4] = h[4] &+ e; h[5] = h[5] &+ f; h[6] = h[6] &+ g; h[7] = h[7] &+ hh
    }

    /// The `i`th big-endian word of `b`.
    private static func word(_ b: [UInt8], _ i: Int) -> UInt32 {
        let hi = UInt32(b[i * 4]) << 24 | UInt32(b[i * 4 + 1]) << 16
        return hi | UInt32(b[i * 4 + 2]) << 8 | UInt32(b[i * 4 + 3])
    }

    private static func rotr(_ x: UInt32, _ n: UInt32) -> UInt32 { x >> n | x << (32 - n) }

    /// HMAC's inner and outer states after the padded key, so each PBKDF2 round costs two blocks, not four.
    private static func keyed(_ key: [UInt8]) -> (inner: [UInt32], outer: [UInt32]) {
        var key = key.count > 64 ? hash(key) : key
        key += [UInt8](repeating: 0, count: 64 - key.count)
        var inner = initial, outer = initial
        compress(&inner, ArraySlice(key.map { $0 ^ 0x36 }))
        compress(&outer, ArraySlice(key.map { $0 ^ 0x5c }))
        return (inner, outer)
    }

    static func hmac(key: [UInt8], _ message: [UInt8]) -> [UInt8] { hmac(keyed(key), message) }

    private static func hmac(_ k: (inner: [UInt32], outer: [UInt32]), _ message: [UInt8]) -> [UInt8] {
        digest(state: k.outer, digest(state: k.inner, message, prefixLength: 64), prefixLength: 64)
    }

    /// PBKDF2-HMAC-SHA256 with a 32-byte result. After the first round each HMAC is two blocks on
    /// arrays made once: the 32-byte U padded as a message that follows a 64-byte key block.
    static func pbkdf2(password: [UInt8], salt: [UInt8], iterations: Int) -> [UInt8] {
        let key = keyed(password)
        let first = hmac(key, salt + [0, 0, 0, 1])
        var block = (0..<8).map { word(first, $0) }
        block += [0x8000_0000, 0, 0, 0, 0, 0, 0, UInt32((64 + 32) * 8)]
        var t = Array(block[0..<8]), state = initial, w = [UInt32](repeating: 0, count: 64)
        for _ in 1..<max(iterations, 1) {
            for i in 0..<8 { state[i] = key.inner[i] }
            compress(&state, block, &w)
            for i in 0..<8 { block[i] = state[i]; state[i] = key.outer[i] }
            compress(&state, block, &w)
            for i in 0..<8 { block[i] = state[i]; t[i] ^= state[i] }
        }
        return t.flatMap { v in (0..<4).map { UInt8(truncatingIfNeeded: v >> (24 - $0 * 8)) } }
    }
}
