import ArgoCore
import Foundation
import Testing

/// The shield for unfamiliar sites: who is shielded, when it lifts, and what the visit log keeps.
struct SiteShieldTests {
    private let t0 = Date(timeIntervalSince1970: 1_800_000_000)
    private let minute: TimeInterval = 60

    private func decide(
        _ url: String, visits: SiteShield.Visits = .init(), pinned: Set<String> = [], off: Set<String> = [],
        globalOn: Bool = true, stronghold: Bool = false
    ) -> SiteShield.Decision {
        SiteShield.decide(url: url, visits: visits, pinnedSites: pinned, siteOff: off, globalOn: globalOn, stronghold: stronghold)
    }

    /// Visits to `url` at these minutes after t0.
    private func visits(_ url: String, atMinutes minutes: [Double]) -> SiteShield.Visits {
        minutes.reduce(SiteShield.Visits()) { $0.recording(visitTo: url, at: t0.addingTimeInterval($1 * minute)) }
    }

    @Test func thresholds() {
        #expect(SiteShield.familiarVisits == 3)
        #expect(SiteShield.visitGap == 30 * 60)
    }

    @Test(arguments: ["https://example.com/", "http://example.com/a?b=1", "https://news.example.co.uk/x", "https://8.8.8.8/"])
    func newSiteIsShieldedWithEverything(url: String) {
        #expect(decide(url) == .shielded(.all))
        #expect(decide(url).isShielded)
        #expect(decide(url).restrictions == .all)
    }

    @Test func restrictionsListEveryPiece() {
        let all = SiteShield.Restrictions.all
        for piece: SiteShield.Restrictions in [.jitOptimizer, .webAssembly, .webGPU, .webUSB, .webHID, .webSerial, .ownProcess] {
            #expect(all.contains(piece))
        }
        #expect(SiteShield.Decision.open(.familiar).restrictions.isEmpty)
        #expect(!SiteShield.Decision.open(.pinned).isShielded)
    }

    /// (minutes of each visit, counted visits, still shielded)
    @Test(arguments: [
        ([0.0], 1, true),
        ([0, 30], 2, true),
        ([0, 10, 20, 29.9], 1, true),
        ([0, 29, 31], 2, true),  // 31 is only 31 minutes after the first counted visit
        ([0, 30, 60], 3, false),
        ([0, 5, 40, 45, 90], 3, false),
        ([0, 60 * 24, 60 * 48], 3, false),
        ([0, 30, 59], 2, true),
    ] as [([Double], Int, Bool)])
    func visitsCountOnlyWhenSpaced(minutes: [Double], counted: Int, shielded: Bool) {
        let url = "https://example.com/page"
        let log = visits(url, atMinutes: minutes)
        #expect(log.count(for: url) == counted)
        #expect(decide(url, visits: log).isShielded == shielded)
        if !shielded { #expect(decide(url, visits: log) == .open(.familiar)) }
    }

    @Test func aClockSetBackCountsNothing() {
        let url = "https://example.com/"
        let log = visits(url, atMinutes: [100, 20, 50])
        #expect(log.count(for: url) == 1)
        #expect(log.sites["example.com"]?.last == t0.addingTimeInterval(100 * minute))
    }

    @Test func subdomainsShareTheirSitesCount() {
        var log = SiteShield.Visits()
        log = log.recording(visitTo: "https://www.example.com/", at: t0)
        log = log.recording(visitTo: "https://mail.example.com/inbox", at: t0.addingTimeInterval(10 * minute))  // same sitting
        log = log.recording(visitTo: "http://docs.example.com/", at: t0.addingTimeInterval(40 * minute))
        log = log.recording(visitTo: "https://example.com:8443/", at: t0.addingTimeInterval(80 * minute))
        #expect(log.sites.keys.sorted() == ["example.com"])
        #expect(log.count(for: "https://anything.example.com/") == 3)
        #expect(decide("https://new.example.com/", visits: log) == .open(.familiar))
        // A different registrable site under a country code suffix is its own.
        #expect(decide("https://example.co.uk/", visits: log).isShielded)
        #expect(decide("https://example.org/", visits: log).isShielded)
    }

    @Test func countryCodeSuffixesKeepSitesApart() {
        var log = SiteShield.Visits()
        for (i, url) in ["https://a.co.uk/", "https://b.co.uk/", "https://www.a.co.uk/x"].enumerated() {
            log = log.recording(visitTo: url, at: t0.addingTimeInterval(Double(i) * 40 * minute))
        }
        #expect(log.count(for: "https://a.co.uk/") == 2)
        #expect(log.count(for: "https://b.co.uk/") == 1)
    }

    @Test(arguments: ["cra://settings", "chrome://version", "about:blank", "file:///tmp/a.html", "chrome-extension://abc/p.html"])
    func nonPagesAreNotRecorded(url: String) {
        #expect(SiteShield.Visits().recording(visitTo: url, at: t0) == SiteShield.Visits())
    }

    @Test func pinOpensImmediately() {
        #expect(decide("https://bank.example.com/login", pinned: ["https://www.example.com/"]) == .open(.pinned))
        #expect(decide("https://example.com/", pinned: ["example.com"]) == .open(.pinned))
        #expect(decide("https://example.org/", pinned: ["https://example.com/"]).isShielded)
    }

    @Test func siteOffOpensThatSiteOnly() {
        #expect(decide("https://shop.example.com/", off: ["example.com"]) == .open(.siteOff))
        #expect(decide("https://example.com/", off: ["https://www.example.com/x"]) == .open(.siteOff))
        #expect(decide("https://other.com/", off: ["example.com"]).isShielded)
    }

    @Test func globalOffOpensEverySite() {
        #expect(decide("https://example.com/", globalOn: false) == .open(.globalOff))
        #expect(decide("https://unknown.example/", globalOn: false, stronghold: false) == .open(.globalOff))
    }

    @Test(arguments: [
        "cra://settings", "cra://debug?x=1", "chrome://version", "chrome-extension://abcdef/popup.html", "about:blank",
        "about:srcdoc", "file:///Users/me/a.html", "data:text/html,<p>hi", "blob:https://example.com/1234", "javascript:void(0)",
        "", "not a url", "https:///nohost",
    ])
    func internalPagesAreNeverShielded(url: String) {
        #expect(decide(url) == .open(.internal))
        #expect(decide(url, stronghold: true) == .open(.internal))
    }

    @Test(arguments: [
        "http://localhost:3000/", "http://app.localhost/", "http://127.0.0.1:8080/", "http://127.5.4.3/", "http://[::1]:5173/",
        "http://10.0.0.5/", "http://192.168.1.1/", "http://172.16.0.1/", "http://172.31.255.254/", "http://printer.local/",
        "http://169.254.10.20/", "http://[fd12:3456::1]/", "http://[fe80::1]/", "http://LocalHost/",
    ])
    func localNetworkIsNeverShielded(url: String) {
        #expect(decide(url) == .open(.local))
        #expect(decide(url, stronghold: true) == .open(.local))
    }

    @Test(arguments: [
        "http://172.32.0.1/", "http://172.15.0.1/", "http://192.169.1.1/", "http://11.0.0.1/", "http://[2001:db8::1]/",
        "http://local.example.com/", "http://localhost.example.com/",
    ])
    func publicAddressesAreNotLocal(url: String) {
        #expect(decide(url).isShielded)
    }

    @Test func isLocalHosts() {
        #expect(SiteShield.isLocal(host: "localhost."))
        #expect(SiteShield.isLocal(host: "[::1]"))
        #expect(!SiteShield.isLocal(host: "256.1.1.1"))
        #expect(!SiteShield.isLocal(host: "example.com"))
        #expect(!SiteShield.isLocal(host: "fe00::1"))
    }

    /// Stronghold: every site that isn't pinned or allowed in its menu is shielded, history or not, and
    /// the Settings switch doesn't weaken it.
    @Test func strongholdShieldsUnlessPinnedOrAllowed() {
        let url = "https://example.com/"
        let familiar = visits(url, atMinutes: [0, 60, 120, 180])
        #expect(decide(url, visits: familiar) == .open(.familiar))
        #expect(decide(url, visits: familiar, stronghold: true) == .shielded(.all))
        #expect(decide(url, stronghold: true) == .shielded(.all))
        #expect(decide(url, visits: familiar, globalOn: false, stronghold: true) == .shielded(.all))
        #expect(decide(url, pinned: ["example.com"], stronghold: true) == .open(.pinned))
        #expect(decide(url, off: ["example.com"], stronghold: true) == .open(.siteOff))
        #expect(decide(url, off: ["example.com"], globalOn: false, stronghold: true) == .open(.siteOff))
    }

    @Test func clearingHistoryClearsVisits() {
        let log = visits("https://example.com/", atMinutes: [0, 60, 120])
            .recording(visitTo: "https://example.org/", at: t0)
        #expect(log.clearedAll == SiteShield.Visits())
        #expect(SiteShield.Visits.clearedAll.sites.isEmpty)
        #expect(log.forgetting(.allTime).sites.isEmpty)
        #expect(decide("https://example.com/", visits: log.clearedAll).isShielded)

        let forgot = log.forgetting(sites: ["https://www.example.com/page"])
        #expect(forgot.sites.keys.sorted() == ["example.org"])
        #expect(decide("https://example.com/", visits: forgot).isShielded)
        #expect(log.forgetting(sites: ["example.org", "not-visited.net"]).sites.keys.sorted() == ["example.com"])
    }

    @Test func clearingARangeForgetsEverySiteItTouched() {
        // example.com: counted at 0, 60, 120 minutes. example.org: counted once at 0.
        let log = visits("https://example.com/", atMinutes: [0, 60, 120]).recording(visitTo: "https://example.org/", at: t0)
        // The last hour: example.com's last visit falls in it.
        #expect(log.forgetting(.since(t0.addingTimeInterval(90 * minute))).sites.keys.sorted() == ["example.org"])
        #expect(log.forgetting(.since(t0.addingTimeInterval(121 * minute))) == log)
        // Older than: both have a visit before 30 minutes.
        #expect(log.forgetting(.before(t0.addingTimeInterval(30 * minute))).sites.isEmpty)
        #expect(log.forgetting(.before(t0)) == log)
    }

    @Test func visitsRoundTripThroughJSON() throws {
        let log = visits("https://example.com/", atMinutes: [0, 45]).recording(visitTo: "https://example.org/", at: t0)
        let data = try JSONEncoder().encode(log)
        let back = try JSONDecoder().decode(SiteShield.Visits.self, from: data)
        #expect(back == log)
        #expect(back.count(for: "https://example.com/") == 2)
        let empty = try JSONDecoder().decode(SiteShield.Visits.self, from: Data(#"{"sites":{}}"#.utf8))
        #expect(empty == SiteShield.Visits())
    }

    @Test(arguments: [
        ("example.com", "[*.]example.com"), ("Example.CO.UK", "[*.]example.co.uk"), ("8.8.8.8", "8.8.8.8"),
        ("2001:db8::1", "[2001:db8::1]"), ("[2001:db8::1]", "[2001:db8::1]"),
    ])
    func contentSettingPatterns(site: String, pattern: String) {
        #expect(SiteShield.contentSettingPattern(forSite: site) == pattern)
    }

    @Test func contentSettingsBlockTheContentSettingPieces() {
        let settings = SiteShield.contentSettings(for: .all, site: "example.com")
        #expect(settings.map(\.type) == ["javascript-jit", "usb-guard", "hid-guard", "serial-guard"])
        #expect(settings.allSatisfy { $0.pattern == "[*.]example.com" && $0.value == "block" })
        #expect(SiteShield.contentSettings(for: [], site: "example.com").isEmpty)
        #expect(SiteShield.contentSettings(for: [.webAssembly, .webGPU, .ownProcess], site: "example.com").isEmpty)
        #expect(SiteShield.contentSettings(for: .webHID, site: "example.com").map(\.type) == ["hid-guard"])
        #expect(SiteShield.Restrictions.contentSettingPieces == [.jitOptimizer, .webUSB, .webHID, .webSerial])
    }

    @Test func siteOfAcceptsAddressesAndBareSites() {
        #expect(SiteShield.site(of: "https://a.b.example.com/x") == "example.com")
        #expect(SiteShield.site(of: "www.example.com") == "example.com")
        #expect(SiteShield.site(of: "") == nil)
        #expect(SiteShield.site(of: "cra://settings") == nil)
    }

    @Test func menuWords() {
        let shielded = SiteShield.menu(for: .shielded(.all), stronghold: false)
        #expect(shielded.status == "Extra protection on for this new site")
        #expect(shielded.action == "Turn off extra protection")
        #expect(shielded.actionTurnsOff)
        #expect(SiteShield.menu(for: .shielded(.all), stronghold: true).status == "Extra protection on in Stronghold")
        let off = SiteShield.menu(for: .open(.siteOff), stronghold: false)
        #expect(off.status == nil && off.action == "Turn on extra protection" && !off.actionTurnsOff)
        for reason: SiteShield.OpenReason in [.familiar, .pinned, .local, .internal, .globalOff] {
            let items = SiteShield.menu(for: .open(reason), stronghold: false)
            #expect(items.status == nil && items.action == nil)
        }
    }

    /// Calm copy: sentence case, no exclamation marks, no emoji, few words.
    @Test func copyIsCalm() {
        let lines = [
            SiteShield.Copy.shielded, SiteShield.Copy.shieldedInStronghold, SiteShield.Copy.turnOff, SiteShield.Copy.turnOn,
            SiteShield.Copy.settingsTitle, SiteShield.Copy.settingsDetail,
        ]
        for line in lines {
            #expect(!line.contains("!"))
            #expect(line.unicodeScalars.allSatisfy { !$0.properties.isEmojiPresentation })
            #expect(line.first?.isUppercase == true)
            let rest = line.split(separator: " ").dropFirst().filter { $0 != "Stronghold" }
            #expect(rest.allSatisfy { $0.first?.isLowercase == true }, "\(line)")
        }
        #expect(SiteShield.Copy.shielded.split(separator: " ").count <= 7)
        #expect(SiteShield.Copy.turnOff.split(separator: " ").count <= 4)
    }
}

struct SiteShieldEngineTests {
    private let day = Date(timeIntervalSince1970: 1_800_000_000)

    @Test func theEngineGetsFamiliarPinnedOffAndLocalSites() {
        var visits = SiteShield.Visits()
        for i in 0..<3 { visits = visits.recording(visitTo: "https://news.example/a", at: day.addingTimeInterval(Double(i) * 3_600)) }
        visits = visits.recording(visitTo: "https://once.example/", at: day)
        let sites = SiteShield.familiarSites(visits: visits, pinned: ["https://mail.example.com/inbox"], siteOff: ["https://shop.example/"])
        #expect(sites.contains("news.example") && sites.contains("example.com") && sites.contains("shop.example"))
        #expect(sites.contains("localhost") && sites.contains("127.0.0.1"))
        #expect(!sites.contains("once.example"))
        #expect(sites == sites.sorted())
    }

    @Test func theFirstLaunchKnowsTheSitesHistoryAlreadyHas() {
        let visits = SiteShield.seeded(from: [
            ("https://www.news.example/a", 2, day), ("https://news.example/b", 1, day.addingTimeInterval(60)),
            ("https://rare.example/", 1, day), ("cra://newtab", 40, day),
        ])
        #expect(visits.isFamiliar(site: "news.example"))
        #expect(!visits.isFamiliar(site: "rare.example"))
        #expect(visits.sites.count == 1)
        // Seeded sites decide as familiar.
        let d = SiteShield.decide(url: "https://news.example/x", visits: visits, pinnedSites: [], siteOff: [], globalOn: true, stronghold: false)
        #expect(!d.isShielded)
    }

    @Test func theListHasALimit() {
        var entries: [String: SiteShield.Visits.Entry] = [:]
        for i in 0..<(SiteShield.engineLimit + 50) {
            entries["s\(i).example"] = .init(count: 3, first: day, last: day.addingTimeInterval(Double(i)))
        }
        let sites = SiteShield.familiarSites(visits: SiteShield.Visits(sites: entries), pinned: [], siteOff: [])
        #expect(sites.count == SiteShield.engineLimit)
        #expect(sites.contains("s\(SiteShield.engineLimit + 49).example")) // the most recent stay
    }
}
