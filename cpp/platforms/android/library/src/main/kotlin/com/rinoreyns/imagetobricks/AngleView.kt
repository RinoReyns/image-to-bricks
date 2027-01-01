package com.rinoreyns.imagetobricks

import java.io.File

/** Pixels to cut off the sides of a picture that the C++ build wrote (its axis numbers and title row). */
data class PictureInsets(val left: Int, val top: Int, val right: Int, val bottom: Int)

/** Whether a picture of the model is a drawn solid or a flat grid of the bricks of one side. */
enum class AngleViewKind(val insets: PictureInsets) {
    /** `<name>_isometric_<side>.png` in `layers/`: a title row above the picture. */
    ISOMETRIC(PictureInsets(left = 0, top = ISOMETRIC_TITLE_ROW_PIXELS, right = 0, bottom = 0)),

    /** `<name>_view_<side>.png`: axis numbers on the left and a title above (`elevation.cpp`). */
    FLAT(PictureInsets(left = FLAT_LEFT_MARGIN_PIXELS, top = FLAT_TOP_MARGIN_PIXELS, right = 0, bottom = 0)),
}

/**
 * One picture of the finished model seen from one side.
 *
 * @property label what the side is called, such as "Front left" or "Back".
 * @property file the picture.
 * @property kind which of the two picture styles it is, which tells how much of its border to cut off.
 */
data class AngleView(val label: String, val file: File, val kind: AngleViewKind) {
    internal companion object {
        private val ISOMETRIC_PATH = Regex("""layers/[^/]+_isometric_(.+)\.png""")
        private val FLAT_PATH = Regex("""[^/]+_view_(front|back|left|right)\.png""")
        private const val OVERVIEW_SIDE = "overview"
        private val FLAT_SIDE_ORDER = listOf("front", "back", "left", "right")

        /** The drawn views in the order of [files] (front left first); the 2 x 2 overview is left out. */
        fun isometricViewsOf(files: List<String>, outDir: File): List<AngleView> =
            files.mapNotNull { path -> ISOMETRIC_PATH.matchEntire(path)?.groupValues?.get(1)?.let { path to it } }
                .filter { (_, side) -> side != OVERVIEW_SIDE }
                .map { (path, side) -> AngleView(labelOf(side), File(outDir, path), AngleViewKind.ISOMETRIC) }

        /** The flat views, front, back, left, right. */
        fun flatViewsOf(files: List<String>, outDir: File): List<AngleView> =
            files.mapNotNull { path -> FLAT_PATH.matchEntire(path)?.groupValues?.get(1)?.let { path to it } }
                .sortedBy { (_, side) -> FLAT_SIDE_ORDER.indexOf(side) }
                .map { (path, side) -> AngleView(labelOf(side), File(outDir, path), AngleViewKind.FLAT) }

        /** "front_left" becomes "Front left", "rear_right" becomes "Back right". */
        fun labelOf(side: String): String =
            side.replace("rear", "back").replace('_', ' ').replaceFirstChar { it.uppercase() }
    }
}

// The margins of the pictures, copied from cpp/src/instructions (elevation.cpp, iso_render.cpp).
private const val ISOMETRIC_TITLE_ROW_PIXELS = 34
private const val FLAT_LEFT_MARGIN_PIXELS = 34
private const val FLAT_TOP_MARGIN_PIXELS = 30
