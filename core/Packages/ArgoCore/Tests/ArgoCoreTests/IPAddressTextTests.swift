import ArgoCore
import Foundation
import Testing

/// Windows reads addresses with IPAddressText instead of inet_pton and inet_aton; here, where the C library has
/// both, the two must agree.
struct IPAddressTextTests {
    static let inputs = [
        "127.0.0.1", "0.0.0.0", "255.255.255.255", "256.0.0.1", "1.2.3", "1.2.3.4.5", "01.2.3.4", "1..2.3", "",
        "127.1", "127.0.1", "2130706433", "0x7f.1", "0x7f000001", "017700000001", "010.0.0.1", "08.0.0.1", "0x", "0",
        "4294967295", "4294967296", "1.16777215", "1.16777216", "1.2.65535", "1.2.65536", "a.b.c.d", "1.2.3.4 ",
        "::", "::1", "1::", "fe80::1", "fc00::abcd", "::ffff:127.0.0.1", "::ffff:7f00:1", "1:2:3:4:5:6:7:8",
        "1:2:3:4:5:6:7:8:9", "1::2::3", ":::", "12345::", "1:2:3:4:5:6:1.2.3.4", "::1.2.3.4", "1:2:3:4:5:6:7:1.2.3.4",
        "g::1", "2001:db8::", "2001:DB8:0:0:8:800:200C:417A", ":1::", "1::2:", "::01.2.3.4", "1:2:3:4:5:6:7::",
    ]

    #if !os(Windows)
    @Test(arguments: inputs)
    func readsAsTheCLibraryDoes(text: String) {
        var p4 = in_addr(), p6 = in6_addr(), a4 = in_addr()
        let c4 = inet_pton(AF_INET, text, &p4) == 1 ? withUnsafeBytes(of: p4) { Array($0) } : nil
        let c6 = inet_pton(AF_INET6, text, &p6) == 1 ? withUnsafeBytes(of: p6) { Array($0) } : nil
        let cLoose = inet_aton(text, &a4) != 0 ? UInt32(bigEndian: a4.s_addr) : nil
        #expect(IPAddressText.strictV4(text) == c4)
        #expect(IPAddressText.v6(text) == c6)
        if !text.hasSuffix(" ") { #expect(IPAddressText.looseV4(text) == cLoose) }  // glibc stops at a space
    }
    #endif

    @Test func localAddressesStayLocal() {
        #expect(IPAddressText.looseV4("127.1") == 0x7f00_0001)
        #expect(IPAddressText.v6("::1") == Array(repeating: 0, count: 15) + [1])
        #expect(IPAddressText.strictV4("01.2.3.4") == nil)
    }
}
