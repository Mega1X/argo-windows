// swift-tools-version:5.10
import PackageDescription

// Argo's decisions that need no window and no Chromium: models, Arc import mapping, layout
// arithmetic. A package of its own so `swift test --package-path Packages/ArgoCore` builds
// and runs without vendor/cef (a target in the root package would build CEF first).
let package = Package(
    name: "ArgoCore",
    platforms: [.macOS(.v14), .iOS(.v17)],
    products: [
        .library(name: "ArgoCore", targets: ["ArgoCore"]),
    ],
    targets: [
        .target(name: "ArgoCore"),
        .testTarget(name: "ArgoCoreTests", dependencies: ["ArgoCore"], resources: [.copy("Fixtures")]),
    ],
    swiftLanguageVersions: [.v5]
)
