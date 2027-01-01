import Foundation

@testable import ImageToBricks

/// The options of the golden case "robot" (tests/fixtures/public/golden_cases.json), as the Swift API takes them.
enum RobotGoldenOptions {
    /// - Parameter stock: the stock file of the case (`stock.csv` of the repository).
    static func forStock(_ stock: URL) -> [String: OptionValue] {
        [
            "rotate-x": 90, "target-studs": 12, "voxel-supersample": 3, "voxel-thin-threshold": 0.05,
            "hollow": true, "shell": 2, "strict-hidden": true, "base": 2, "base-shape": "rounded",
            "base-color": "Green", "front": "down", "tie-recolor": 10, "cleanup-small": true,
            "cleanup-seams": 6, "cleanup-stacks": 2, "stock": .text(stock.path), "use-l-pieces": true,
            "open-gaps": true, "fill-pinholes": 3, "despeckle": 2, "join-corners": 3,
            "dark-enclaves": 5, "ground-overhangs": 2, "anchor-floating": 2, "merge-plates": true,
            "prefer-bricks": true, "no-views": true, "save-model-json": true,
        ]
    }
}
