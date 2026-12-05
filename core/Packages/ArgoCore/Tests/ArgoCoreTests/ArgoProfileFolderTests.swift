import Testing
@testable import ArgoCore

@Test func argoTestCommandChannelRequiresAnIsolatedFixtureName() {
    #expect(ArgoProfileFolder.isFixtureName("smoke-a42_p1"))
    #expect(ArgoProfileFolder.isFixtureName(String(repeating: "x", count: 64)))
    for invalid in ["", ".", "..", "a/b", "../profile", "A B", "x\n", "é", String(repeating: "x", count: 65)] {
        #expect(!ArgoProfileFolder.isFixtureName(invalid))
    }
}

@Test func argoCleanupAcceptsOnlyProfileDirectories() {
    #expect(ArgoProfileFolder.isRemovable("Profile 1"))
    #expect(ArgoProfileFolder.isRemovable("Profile 4D7D3C88-2980-44CA-94E3-1512BD1654E6"))
    for other in ["Default", "System Profile", "Profile ", "Profile 1/Cache", "Profile １２", "Profile 1.json", "Profile 1\n"] {
        #expect(!ArgoProfileFolder.isRemovable(other))
    }
}

@Test func productionLaunchSeparatesDocumentsFromPrivilegedArguments() {
    func accepts(_ arguments: [String], fixture: Bool = false) -> Bool {
        ArgoProfileFolder.acceptsLocalLaunch(arguments, fixture: fixture, filterOrigin: "chrome-extension://test/",
                                            mcpSocket: "/fixture/mcp.sock")
    }
    #expect(accepts([]))
    #expect(accepts(["https://example.test", "/tmp/example.html"]))
    #expect(accepts(["--mcp", "/fixture/mcp.sock"]))
    #expect(!accepts(["--mcp", "/other/mcp.sock"]))
    #expect(!accepts(["cra://debug?quit=1"]))
    #expect(accepts(["-ApplePersistenceIgnoreState", "YES", "--disable-sync"], fixture: true))
    #expect(!accepts(["--disable-sync"]))
    for forbidden in ["--remote-debugging-port=9222", "--remote-debugging-pipe", "--user-data-dir=/other",
                      "--use-mock-keychain", "--load-extension=/other", "-scriptingURLs"] {
        #expect(!accepts([forbidden]))
        #expect(!accepts([forbidden], fixture: true))
    }
}

/// The sealed profile: a launch Argo didn't start itself can't open a debugging port, run headless, point
/// Chromium at another data folder, load an extension or loosen the web's rules. Argo's own DevTools pipe is
/// opened by the engine, never taken from the command line.
@Test func sealedProfileRefusesEverySwitchThatOpensItUp() {
    let switches = [
        "--remote-debugging-port=9222", "--remote-debugging-port", "--remote-debugging-address=0.0.0.0",
        "--remote-debugging-pipe", "--remote-allow-origins=*", "--headless", "--headless=new", "--headless=old",
        "--user-data-dir=/tmp/x", "--profile-directory=Default", "--load-extension=/tmp/e",
        "--disable-extensions-except=/tmp/e", "--enable-automation", "--disable-web-security",
        "--proxy-server=socks5://127.0.0.1:1", "--host-resolver-rules=MAP * 127.0.0.1", "--no-sandbox",
        "--disable-features=KeychainKeyProviderUserDataDirProtection", "--enable-features=X", "--js-flags=--expose-gc",
        "--use-mock-keychain", "--password-store=basic", "--auto-open-devtools-for-tabs", "--single-process",
        "--renderer-cmd-prefix=/bin/sh",
    ]
    for value in switches {
        // As the only argument, after a page and in Chromium's other spellings.
        for arguments in [[value], ["https://example.test", value], [value.replacingOccurrences(of: "--", with: "-")]] {
            #expect(!ArgoProfileFolder.acceptsLocalLaunch(arguments, fixture: false, filterOrigin: "chrome-extension://test/",
                                                          mcpSocket: "/fixture/mcp.sock"), "\(arguments)")
            #expect(!ArgoProfileFolder.acceptsLocalLaunch(arguments, fixture: true, filterOrigin: "chrome-extension://test/",
                                                          mcpSocket: "/fixture/mcp.sock"), "\(arguments)")
        }
    }
}
