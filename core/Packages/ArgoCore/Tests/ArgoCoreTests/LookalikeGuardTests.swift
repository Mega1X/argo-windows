@testable import ArgoCore
import Foundation
import Testing

/// The lookalike login guard: a sign-in page whose address only looks like one of the person's sites.
struct LookalikeGuardTests {
    static let known: Set<String> = [
        "apple.com", "paypal.com", "google.com", "microsoft.com", "amazon.com", "github.com", "bbc.com",
        "facebook.com", "bbc.co.uk", "ebay.com", "1password.com", "wikipedia.org",
    ]

    @Test(arguments: [
        ("\u{0430}pple.com", "apple.com", LookalikeGuard.Reason.homoglyph),  // Cyrillic а
        ("xn--pple-43d.com", "apple.com", .homoglyph),
        ("login.xn--pple-43d.com", "apple.com", .homoglyph),
        ("paypa1.com", "paypal.com", .homoglyph),
        ("rnicrosoft.com", "microsoft.com", .homoglyph),
        ("g00gle.com", "google.com", .homoglyph),
        ("p\u{0430}yp\u{0430}l.com", "paypal.com", .homoglyph),
        ("\u{03BF}\u{03BF}gle.com", "google.com", .typo(distance: 1)),  // Greek ο ο, one letter short
        ("app\u{0301}le.com", "apple.com", .homoglyph),  // a combining accent
        ("1password.com.evil.io", "1password.com", .borrowedName),
        ("lpassword.com", "1password.com", .homoglyph),
        ("faceb00k.com", "facebook.com", .homoglyph),
        ("gooogle.com", "google.com", .typo(distance: 1)),
        ("amazom.com", "amazon.com", .typo(distance: 1)),
        ("amzaon.com", "amazon.com", .typo(distance: 1)),
        ("micorsoft.com", "microsoft.com", .typo(distance: 1)),
        ("micrsft.com", "microsoft.com", .typo(distance: 2)),
        ("facebok.co", "facebook.com", .typo(distance: 1)),
        ("ebey.com", "ebay.com", .typo(distance: 1)),
        ("paypal.co", "paypal.com", .otherEnding),
        ("google.co.uk", "google.com", .otherEnding),
        ("paypal.com.secure-login.xyz", "paypal.com", .borrowedName),
        ("bbc.co.uk.news-today.io", "bbc.co.uk", .borrowedName),
        ("paypal-login.com", "paypal.com", .borrowedName),
        ("google-accounts.net", "google.com", .borrowedName),
        ("accounts-google.verify.io", "google.com", .borrowedName),
        ("amazon.verify-orders.net", "amazon.com", .borrowedName),
        ("paypa1-secure.com", "paypal.com", .borrowedName),
    ])
    func lookalikes(host: String, of site: String, reason: LookalikeGuard.Reason) {
        let verdict = LookalikeGuard.verdict(host: host, knownSites: Self.known)
        #expect(verdict == .lookalike(of: site, reason: reason), "\(host)")
        #expect(verdict.realSite == site)
        #expect(verdict.realAddress == "https://" + site)
        #expect(!LookalikeGuard.shouldFill(host: host, knownSites: Self.known))
    }

    @Test(arguments: [
        "apple.com", "www.apple.com", "idmsa.apple.com", "APPLE.COM", "apple.com.", "accounts.google.com",
        "news.bbc.co.uk", "\u{FF50}\u{FF41}\u{FF59}\u{FF50}\u{FF41}\u{FF4C}.com",  // full-width letters are paypal.com
        "paypal\u{3002}com", "github.com",
    ])
    func familiarSitesAreFamiliar(host: String) {
        #expect(LookalikeGuard.verdict(host: host, knownSites: Self.known) == .familiar, "\(host)")
        #expect(LookalikeGuard.shouldFill(host: host, knownSites: Self.known))
    }

    @Test(arguments: [
        "cbc.ca", "bbc.org", "abc.com", "gitlab.com", "example.com", "news.ycombinator.com", "bbc.net",  // short name, other ending
        "ebay.co.uk", "ebay.de",  // four letters, other ending
        "bing.com", "applesauce.com", "pineapple.com", "mail.example.com", "googleusercontent.com",
        "192.168.1.1", "[::1]", "::1", "localhost", "app.localhost", "intranet", "", ".", "a..b.com",
        "xn--zz.com",  // invalid punycode stays as typed
    ])
    func unrelatedAndNonWebHostsAreUnfamiliar(host: String) {
        #expect(LookalikeGuard.verdict(host: host, knownSites: Self.known) == .unfamiliar, "\(host)")
        #expect(LookalikeGuard.shouldFill(host: host, knownSites: Self.known))
    }

    @Test func aKnownSiteIsNeverALookalikeOfAnother() {
        // gitlab.com is two letters from github.com, and both known: each is the person's own.
        let both: Set<String> = ["github.com", "gitlab.com", "bbc.com", "cbc.ca"]
        for host in ["github.com", "gitlab.com", "about.gitlab.com", "bbc.com", "cbc.ca"] {
            #expect(LookalikeGuard.verdict(host: host, knownSites: both) == .familiar)
        }
        // Not knowing gitlab.com is no reason to call it github.com either.
        #expect(LookalikeGuard.verdict(host: "gitlab.com", knownSites: ["github.com"]) == .unfamiliar)
        #expect(LookalikeGuard.verdict(host: "bbc.com", knownSites: ["cbc.ca"]) == .unfamiliar)
    }

    @Test func knownSitesMayBeHostsOrPunycode() {
        #expect(LookalikeGuard.verdict(host: "www.paypal.com", knownSites: ["login.paypal.com"]) == .familiar)
        #expect(LookalikeGuard.verdict(host: "\u{0430}pple.com", knownSites: ["xn--pple-43d.com"]) == .familiar)
        #expect(LookalikeGuard.verdict(host: "xn--bcher-kva.de", knownSites: ["bücher.de"]) == .familiar)
        #expect(LookalikeGuard.verdict(host: "bucher.de", knownSites: ["bücher.de"]) == .lookalike(of: "bücher.de", reason: .homoglyph))
    }

    @Test func sameOwnerSitesAreFamiliar() {
        let owners = ["google.com": Set(["google-analytics.com", "youtube.com"])]
        #expect(LookalikeGuard.verdict(host: "google-analytics.com", knownSites: Self.known) != .familiar)
        #expect(LookalikeGuard.verdict(host: "www.google-analytics.com", knownSites: Self.known, sameOwner: owners) == .familiar)
        // Only for an owner the person knows.
        #expect(LookalikeGuard.verdict(host: "x.com", knownSites: ["apple.com"], sameOwner: ["twitter.com": ["x.com"]]) == .unfamiliar)
        #expect(LookalikeGuard.shouldFill(host: "google-analytics.com", knownSites: Self.known, sameOwner: owners))
    }

    @Test func theStrongestResemblanceWins() {
        // A homoglyph of one site beats a typo of another.
        let sites: Set<String> = ["paypal.com", "paypat.com"]
        #expect(LookalikeGuard.verdict(host: "paypa1.com", knownSites: sites) == .lookalike(of: "paypal.com", reason: .homoglyph))
        #expect(LookalikeGuard.verdict(host: "anything.com", knownSites: []) == .unfamiliar)
        #expect(LookalikeGuard.Verdict.familiar.realSite == nil && LookalikeGuard.Verdict.unfamiliar.realAddress == nil)
    }

    @Test func skeletonsFoldLookalikeLetters() {
        #expect(LookalikeGuard.skeleton("rnicrosoft") == "microsoft")
        #expect(LookalikeGuard.skeleton("vvikipedia") == "wikipedia")
        #expect(LookalikeGuard.skeleton("\u{0440}\u{0430}\u{0443}\u{0440}\u{0430}l") == "paypal")
        #expect(LookalikeGuard.skeleton("g\u{03BF}\u{03BF}gle") == "google")
        #expect(LookalikeGuard.skeleton("pаypаl") == LookalikeGuard.skeleton("paypa1"))
        #expect(LookalikeGuard.skeleton("crème") == "creme")
    }

    @Test func damerauLevenshteinCountsASwapOnce() {
        #expect(LookalikeGuard.distance("amazon", "amzaon", limit: 2) == 1)
        #expect(LookalikeGuard.distance("google", "gooogle", limit: 2) == 1)
        #expect(LookalikeGuard.distance("github", "gitlab", limit: 2) == 2)
        #expect(LookalikeGuard.distance("github", "gitlab", limit: 1) == nil)
        #expect(LookalikeGuard.distance("abc", "abcdef", limit: 2) == nil)
        #expect(LookalikeGuard.distance("", "ab", limit: 2) == 2)
        #expect(LookalikeGuard.distance("same", "same", limit: 1) == 0)
    }

    // MARK: Punycode (RFC 3492 section 7.1 samples)

    @Test(arguments: [
        ("egbpdaj6bu4bxfgehfvwxn", "\u{0644}\u{064A}\u{0647}\u{0645}\u{0627}\u{0628}\u{062A}\u{0643}\u{0644}\u{0645}\u{0648}\u{0634}\u{0639}\u{0631}\u{0628}\u{064A}\u{061F}"),
        ("ihqwcrb4cv8a8dqg056pqjye", "\u{4ED6}\u{4EEC}\u{4E3A}\u{4EC0}\u{4E48}\u{4E0D}\u{8BF4}\u{4E2D}\u{6587}"),
        ("3B-ww4c5e180e575a65lsy2b", "3\u{5E74}B\u{7D44}\u{91D1}\u{516B}\u{5148}\u{751F}"),
        ("Hello-Another-Way--fc4qua05auwb3674vfr0b", "Hello-Another-Way-\u{305D}\u{308C}\u{305E}\u{308C}\u{306E}\u{5834}\u{6240}"),
        ("MajiKoi5-783gue6qz075azm5e", "Maji\u{3067}Koi\u{3059}\u{308B}5\u{79D2}\u{524D}"),
        ("-> $1.00 <--", "-> $1.00 <-"),
        ("pple-43d", "\u{0430}pple"),
        ("bcher-kva", "bücher"),
    ])
    func punycodeDecodesTheRFCSamples(encoded: String, decoded: String) {
        #expect(Punycode.decode(encoded) == decoded)
    }

    @Test func punycodeRejectsWhatIsNotPunycode() {
        #expect(Punycode.decode("zz") == nil)  // ends mid-number
        #expect(Punycode.decode("abc-!") == nil)  // not a digit
        #expect(Punycode.decode("ü-abc") == nil)  // non-ASCII before the delimiter
        #expect(Punycode.decode("99999999999") == nil)  // overflows
        #expect(Punycode.decode(String(repeating: "a", count: 300)) == nil)
        #expect(Punycode.decode("") == "")
    }
}

/// A password saved for one site typed on another, decided from salted hashes on this Mac.
struct PasswordReuseTests {
    struct Seeded: RandomNumberGenerator {
        var state: UInt64
        mutating func next() -> UInt64 { state = state &* 6364136223846793005 &+ 1442695040888963407; return state }
    }

    @Test func sha256AndPBKDF2MatchTheirStandards() {
        func hex(_ b: [UInt8]) -> String { b.map { String(format: "%02x", $0) }.joined() }
        #expect(hex(PasswordSHA256.hash([])) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")
        #expect(hex(PasswordSHA256.hash(Array("abc".utf8))) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")
        #expect(hex(PasswordSHA256.hash([UInt8](repeating: 0x61, count: 1000))) == "41edece42d63e8d9bf515a9ba6932e1c20cbc9f5a5d134645adb5db1b9737ea3")
        // RFC 4231 test case 2.
        #expect(hex(PasswordSHA256.hmac(key: Array("Jefe".utf8), Array("what do ya want for nothing?".utf8)))
            == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843")
        // RFC 7914 section 11, and the common 4096-round vector.
        #expect(hex(PasswordSHA256.pbkdf2(password: Array("passwd".utf8), salt: Array("salt".utf8), iterations: 1))
            == "55ac046e56e3089fec1691c22544b605f94185216dde0465e68b9d57c20dacbc")
        #expect(hex(PasswordSHA256.pbkdf2(password: Array("password".utf8), salt: Array("salt".utf8), iterations: 4096))
            == "c5e478d59288c841aa530db6845c4c8d962893a001ce4e11a4963873aa98134a")
        // A key longer than a block is hashed first.
        #expect(PasswordSHA256.hmac(key: [UInt8](repeating: 7, count: 100), []).count == 32)
    }

    @Test func recordsHoldNoPasswordAndEachHasItsOwnSalt() throws {
        var g = Seeded(state: 42)
        let password = "harbour-lights-1923"
        let a = PasswordReuse.makeRecord(password: password, site: "www.paypal.com", salt: PasswordReuse.newSalt(using: &g))
        let b = PasswordReuse.makeRecord(password: password, site: "bank.example", salt: PasswordReuse.newSalt(using: &g))
        #expect(a.site == "paypal.com")
        #expect(a.salt.count == 16 && a.salt != b.salt)
        #expect(a.hash != b.hash)  // the same password hashes differently under each salt
        #expect(a.iterations == PasswordReuse.iterations)
        let json = String(decoding: try JSONEncoder().encode([a, b]), as: UTF8.self)
        #expect(!json.contains(password) && !json.contains(Data(password.utf8).base64EncodedString()))
        #expect(try JSONDecoder().decode([PasswordReuse.Record].self, from: JSONEncoder().encode([a, b])) == [a, b])
        #expect(PasswordReuse.newSalt() != PasswordReuse.newSalt())
    }

    @Test func reuseOnAnotherSiteIsFound() {
        var g = Seeded(state: 7)
        let records = [
            PasswordReuse.makeRecord(password: "tide-table", site: "paypal.com", salt: PasswordReuse.newSalt(using: &g), iterations: 50),
            PasswordReuse.makeRecord(password: "anchor", site: "bbc.co.uk", salt: PasswordReuse.newSalt(using: &g), iterations: 50),
        ]
        #expect(PasswordReuse.check(typed: "tide-table", onSite: "paypa1.com", records: records) == "paypal.com")
        #expect(PasswordReuse.check(typed: "anchor", onSite: "shop.example.com", records: records) == "bbc.co.uk")
        // Typed where it is saved, on any of the site's hosts: nothing to say.
        #expect(PasswordReuse.check(typed: "tide-table", onSite: "www.paypal.com", records: records) == nil)
        #expect(PasswordReuse.check(typed: "anchor", onSite: "news.bbc.co.uk", records: records) == nil)
        // A different password, a near miss, or nothing typed.
        #expect(PasswordReuse.check(typed: "tide-tables", onSite: "example.com", records: records) == nil)
        #expect(PasswordReuse.check(typed: "", onSite: "example.com", records: records) == nil)
        #expect(PasswordReuse.check(typed: "tide-table", onSite: "example.com", records: []) == nil)
    }

    @Test func unicodePasswordsCompareByCanonicalForm() {
        var g = Seeded(state: 3)
        let saved = PasswordReuse.makeRecord(password: "caf\u{00E9}", site: "a.com", salt: PasswordReuse.newSalt(using: &g), iterations: 10)
        #expect(PasswordReuse.check(typed: "cafe\u{0301}", onSite: "b.com", records: [saved]) == "a.com")
    }

    @Test func aRecordChecksQuickly() {
        // One PBKDF2 run at the default rounds. About 3.6 ms in a release build on an M2; this debug build is
        // slower, so the bound is loose and only catches a runaway.
        var g = Seeded(state: 1)
        let record = PasswordReuse.makeRecord(password: "x", site: "a.com", salt: PasswordReuse.newSalt(using: &g))
        let start = DispatchTime.now().uptimeNanoseconds
        #expect(PasswordReuse.check(typed: "x", onSite: "b.com", records: [record]) == "a.com")
        #expect(DispatchTime.now().uptimeNanoseconds - start < 2_000_000_000)
    }
}

struct PasswordWatchTests {
    @Test func theWatchAnswersFocusOnlyWhenAsked() {
        #expect(LookalikeGuard.passwordWatchExpression(watchFocus: true).contains("if (true && isPassword"))
        #expect(LookalikeGuard.passwordWatchExpression(watchFocus: false).contains("if (false && isPassword"))
    }

    @Test func answersParse() {
        #expect(LookalikeGuard.PasswordSignal("focus") == .focused)
        #expect(LookalikeGuard.PasswordSignal("typed:correct horse") == .typed("correct horse"))
        #expect(LookalikeGuard.PasswordSignal("typed:") == nil)
        #expect(LookalikeGuard.PasswordSignal("") == nil)
    }

    @Test func theWordsAreCalm() {
        let m = LookalikeGuard.lookalikeMessage(host: "paypa1.com", realSite: "paypal.com")
        let r = LookalikeGuard.reuseMessage(host: "shop.example", otherSite: "bank.example")
        for text in [m.title, m.detail, m.go, m.stay, r.title, r.detail] {
            #expect(!text.contains("!"))
        }
        #expect(m.title == "This may not be paypal.com")
    }
}
