// swift-tools-version:5.9
// The Swift wrapper of the C interface (cpp/include/itb/capi/itb_capi.h). ItbCapi.xcframework is made by
// cpp/tools/build_ios_packages.py from the presets ios-device and ios-simulator; it is not in git.
import PackageDescription

let package = Package(
    name: "ImageToBricks",
    platforms: [.iOS("16.3")],
    products: [
        .library(name: "ImageToBricks", targets: ["ImageToBricks"]),
    ],
    targets: [
        .binaryTarget(name: "ItbCapi", path: "ItbCapi.xcframework"),
        .target(
            name: "ImageToBricks",
            dependencies: ["ItbCapi"],
            linkerSettings: [.linkedLibrary("c++")]
        ),
        .testTarget(name: "ImageToBricksTests", dependencies: ["ImageToBricks"]),
    ]
)
