import ArgoCore
import Testing

/// Visits from the app's buttons showed up as "Direct / None" on the site's analytics.
struct SiteLinksTests {
    @Test func tagsSiteLinksWithTheButton() {
        #expect(SiteLinks.tagged("https://argobrowser.com/release-notes", from: .whatsNew)
            == "https://argobrowser.com/release-notes?utm_source=argo-app&utm_campaign=whats-new")
        #expect(SiteLinks.tagged("https://www.argobrowser.com/help", from: .helpMenu)
            == "https://www.argobrowser.com/help?utm_source=argo-app&utm_campaign=help-menu")
    }

    @Test func keepsOtherParametersAndTheFragment() {
        #expect(SiteLinks.tagged("https://argobrowser.com/help/protected-media?x=1#spotify", from: .protectedMedia)
            == "https://argobrowser.com/help/protected-media?x=1&utm_source=argo-app&utm_campaign=protected-media#spotify")
    }

    @Test func replacesATagAlreadyThere() {
        #expect(SiteLinks.tagged("https://argobrowser.com/?utm_campaign=old&utm_source=x", from: .helpMenu)
            == "https://argobrowser.com/?utm_source=argo-app&utm_campaign=help-menu")
    }

    @Test(arguments: ["https://github.com/example/argo/issues", "http://argobrowser.com/help",
                      "https://argobrowser.com.evil.example/", "https://evilargobrowser.com/", "not a url"])
    func leavesEverythingElseAlone(url: String) {
        #expect(SiteLinks.tagged(url, from: .helpMenu) == url)
    }
}
