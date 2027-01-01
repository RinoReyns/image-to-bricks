package com.rinoreyns.imagetobricks.app

import java.io.File

/** The options of the golden case "robot" (tests/fixtures/public/golden_cases.json), as the Kotlin API takes them. */
object RobotGoldenOptions {
    /** @param stock the stock file of the case (`stock.csv` of the repository). */
    fun forStock(stock: File): Map<String, Any?> =
        mapOf(
            "rotate-x" to 90, "target-studs" to 12, "voxel-supersample" to 3, "voxel-thin-threshold" to 0.05,
            "hollow" to true, "shell" to 2, "strict-hidden" to true, "base" to 2, "base-shape" to "rounded",
            "base-color" to "Green", "front" to "down", "tie-recolor" to 10, "cleanup-small" to true,
            "cleanup-seams" to 6, "cleanup-stacks" to 2, "stock" to stock.path, "use-l-pieces" to true,
            "open-gaps" to true, "fill-pinholes" to 3, "despeckle" to 2, "join-corners" to 3,
            "dark-enclaves" to 5, "ground-overhangs" to 2, "anchor-floating" to 2, "merge-plates" to true,
            "prefer-bricks" to true, "no-views" to true, "save-model-json" to true,
        )
}
