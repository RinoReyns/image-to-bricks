package com.rinoreyns.imagetobricks.app

/** A model bundled in the app's assets (copied from tests/fixtures/public of the repository at build time). */
enum class SampleModel(val label: String, val assetFileName: String) {
    ROBOT("Robot", "robot.glb"),
    FROG("Frog", "frog.glb"),
    BEAR("Bear", "bear.glb"),
    ;

    val assetPath: String get() = "$ASSET_FOLDER/$assetFileName"

    companion object {
        const val ASSET_FOLDER = "models"

        /** The bundled samples are modelled lying down: turned 90 degrees round x they stand (the golden builds). */
        const val ROTATE_X_DEGREES = 90
    }
}
