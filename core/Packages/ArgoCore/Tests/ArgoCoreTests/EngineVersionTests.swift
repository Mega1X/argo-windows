import ArgoCore
import Testing

struct EngineVersionTests {
    @Test func theChromiumEngineNamesNoCEF() {
        #expect(EngineVersion.label(chromium: "158.0.8127.37", cef: "") == "Chromium 158.0.8127.37")
    }

    @Test func aCEFBuildNamesBoth() {
        #expect(EngineVersion.label(chromium: "156.0.7801.2", cef: "156.0.27") == "Chromium 156.0.7801.2 · CEF 156.0.27")
        #expect(EngineVersion.label(chromium: "156", cef: "156.0.27", separator: ", ") == "Chromium 156, CEF 156.0.27")
    }
}

struct ArgoVersionTests {
    @Test(.bug(id: 461))
    func theCopiedVersionNamesBuildAndEngine() {
        #expect(ArgoVersion.line(short: "0.1.45", build: "202611161908", engine: "Chromium 158.0.8127.37")
            == "Argo 0.1.45 (202611161908) · Chromium 158.0.8127.37")
    }

    @Test func argoNamesTheActualRunningProductAndBuild() {
        #expect(ArgoVersion.line(short: "0.2.4", build: "12", engine: "", product: "Argo") == "Argo 0.2.4 (12)")
        #expect(ArgoVersion.line(short: "0.2.4", build: "12", engine: "Chromium 159", product: "Argo")
            == "Argo 0.2.4 (12) · Chromium 159")
    }

    @Test func aMissingBuildOrEngineLeavesItOut() {
        #expect(ArgoVersion.line(short: "0.1.45", build: "", engine: "Chromium 158.0.8127.37") == "Argo 0.1.45 · Chromium 158.0.8127.37")
        #expect(ArgoVersion.line(short: "dev", build: "1", engine: "") == "Argo dev (1)")
    }
}
