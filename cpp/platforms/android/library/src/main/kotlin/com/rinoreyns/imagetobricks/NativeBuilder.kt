package com.rinoreyns.imagetobricks

/** What the C interface of the C++ build offers, as a seam so that the Kotlin code is tested without the library. */
internal interface NativeBuilder {
    /**
     * Builds a model from a GLB file.
     *
     * @param glbPath the model file.
     * @param optionsJson one JSON object of command-line options, or null for none.
     * @param outDir the output folder.
     * @return the report JSON, or null when the build failed ([lastError] says why).
     */
    fun build(glbPath: String, optionsJson: String?, outDir: String): String?

    /** @return the message of the last failed [build] of the calling thread. */
    fun lastError(): String
}
