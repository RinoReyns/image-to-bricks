package com.rinoreyns.imagetobricks.app

/** The few options the test app offers, with the limits of the stepper. */
data class BuildSettings(
    val targetStuds: Int = DEFAULT_TARGET_STUDS,
    val hollow: Boolean = true,
    val stand: Boolean = true,
    val makePdf: Boolean = true,
) {
    /** A copy with the width changed by [step] studs, kept between [MIN_TARGET_STUDS] and [MAX_TARGET_STUDS]. */
    fun withTargetStudsChangedBy(step: Int): BuildSettings =
        copy(targetStuds = (targetStuds + step).coerceIn(MIN_TARGET_STUDS, MAX_TARGET_STUDS))

    /**
     * The options of `ImageToBricks.build`.
     *
     * @param rotateXDegrees the turn round the x axis that stands the model up (90 for the bundled samples).
     */
    fun toOptions(rotateXDegrees: Int): Map<String, Any?> =
        buildMap {
            put("target-studs", targetStuds)
            put("rotate-x", rotateXDegrees)
            put("hollow", hollow)
            if (hollow) put("shell", HOLLOW_SHELL_STUDS)
            if (stand) put("base", STAND_PLATES)
            put("pdf", makePdf)
        }

    companion object {
        const val DEFAULT_TARGET_STUDS = 12
        const val MIN_TARGET_STUDS = 4
        const val MAX_TARGET_STUDS = 48
        const val STEP_STUDS = 1
        const val HOLLOW_SHELL_STUDS = 2

        /** The height of the stand in plates: the command line's default for `--base`. */
        const val STAND_PLATES = 2
    }
}
