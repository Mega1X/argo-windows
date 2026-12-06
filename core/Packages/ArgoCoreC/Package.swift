// swift-tools-version:5.10
import PackageDescription

// ArgoCore for programs that aren't Swift: a library (ArgoCoreC.dll on Windows, libArgoCoreC.so on Linux) whose
// functions use plain C types, declared in include/argo_core.h. The Windows shell loads it at run time.
let package = Package(
    name: "ArgoCoreC",
    platforms: [.macOS(.v14)],
    products: [
        .library(name: "ArgoCoreC", type: .dynamic, targets: ["ArgoCoreC"]),
    ],
    dependencies: [
        .package(path: "../ArgoCore"),
    ],
    targets: [
        .target(name: "ArgoCoreC", dependencies: ["ArgoCore"]),
        .testTarget(name: "ArgoCoreCTests", dependencies: ["ArgoCoreC", "ArgoCore"]),
    ],
    swiftLanguageVersions: [.v5]
)
