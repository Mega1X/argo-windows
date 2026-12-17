import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// Secure DNS and spell check on the settings page: Chromium's own prefs, read and written by the shell.
struct EngineSettingsTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    @Test func aFreshInstallIsAutomaticWithSpellCheckOn() {
        let rows = EngineSettings.rows(mode: "", templates: "", managed: false, spellCheck: true)
        #expect(rows.map(\.key) == ["secureDNS", "spellCheck"])
        #expect(rows[0].value == "automatic" && rows[0].kind == .choice && rows[0].label == "Secure DNS")
        #expect(rows[0].detail.hasPrefix("Automatic uses the network’s own resolver"))
        #expect(rows[0].options.map(\.0) == ["automatic", "off", "p0", "p1", "p2", "p3", "p4", "p5"])
        #expect(rows[0].options[2].1 == "Google (Public DNS)")
        #expect(rows[1].value == "1" && rows[1].label == "Check spelling while typing")
    }

    @Test func aProviderShowsByName() {
        let rows = EngineSettings.rows(mode: "secure", templates: "https://dns.quad9.net/dns-query", managed: false,
                                       spellCheck: false)
        #expect(rows[0].value == "p2")
        #expect(rows[0].detail.contains("dns.quad9.net"))
        #expect(rows[1].value == "0")
    }

    @Test func aCustomServerShowsAsItself() {
        let rows = EngineSettings.rows(mode: "secure", templates: "https://dns.nextdns.io/abc123", managed: false,
                                       spellCheck: true)
        #expect(rows[0].value == "custom")
        #expect(rows[0].options.last?.0 == "custom" && rows[0].options.last?.1 == "Custom (dns.nextdns.io)")
    }

    @Test func aPolicySaysSo() {
        let rows = EngineSettings.rows(mode: "off", templates: "", managed: true, spellCheck: true)
        #expect(rows[0].value == "off" && rows[0].detail.hasPrefix("Your organization sets this. Hostnames are looked up in plain text"))
    }

    @Test func changesAsTheEngineTakesThem() {
        #expect(EngineSettings.change("secureDNS", to: "automatic") == "automatic\t")
        #expect(EngineSettings.change("secureDNS", to: "off") == "off\t")
        #expect(EngineSettings.change("secureDNS", to: "p0") == "secure\thttps://dns.google/dns-query{?dns}")
        #expect(EngineSettings.change("secureDNS", to: "p1") == "secure\thttps://chrome.cloudflare-dns.com/dns-query")
        #expect(EngineSettings.change("secureDNS", to: "p9") == nil)
        #expect(EngineSettings.change("secureDNS", to: "custom") == nil)
        #expect(EngineSettings.change("spellCheck", to: "0") == "false")
        #expect(EngineSettings.change("spellCheck", to: "1") == "true")
        #expect(EngineSettings.change("spellCheck", to: "yes") == nil)
        #expect(EngineSettings.change("httpsOnly", to: "1") == nil)
    }

    @Test func throughTheLibrary() {
        let lines = take(argo_core_engine_settings_rows("secure", "https://dns.google/dns-query{?dns}", 0, 1))
            .split(separator: "\n").map { $0.split(separator: "\t", omittingEmptySubsequences: false) }
        #expect(lines.count == 2 && lines[0].count == 7 && lines[0][1] == "secureDNS" && lines[0][3] == "p0")
        #expect(lines[1][1] == "spellCheck" && lines[1][2] == "toggle" && lines[1][3] == "1")
        // Every option reads back as "value=label" with no separator of the page's own in it.
        for option in lines[0][6].split(separator: "|") { #expect(option.split(separator: "=").count == 2) }
        #expect(take(argo_core_engine_setting("secureDNS", "p2")) == "secure\thttps://dns.quad9.net/dns-query")
        #expect(take(argo_core_engine_setting("secureDNS", nil)) == "")
        #expect(take(argo_core_secure_dns_line("", "")) == "unset")
        #expect(take(argo_core_secure_dns_line("secure", "https://dns.google/dns-query{?dns}")) == "secure via dns.google")
    }
}
