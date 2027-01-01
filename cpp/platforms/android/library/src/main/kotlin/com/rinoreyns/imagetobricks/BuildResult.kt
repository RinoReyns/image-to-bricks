package com.rinoreyns.imagetobricks

import java.io.File
import org.json.JSONArray
import org.json.JSONObject

/**
 * What a build made.
 *
 * @property pieces the piece count of the model, the base included.
 * @property layers the plate layers of the model.
 * @property files the files of the output folder, as paths relative to it with "/".
 * @property warnings the lines of the run that contain "WARNING".
 * @property outDir the output folder.
 */
data class BuildResult(
    val pieces: Int,
    val layers: Int,
    val files: List<String>,
    val warnings: List<String>,
    val outDir: File,
) {
    /** The four drawn views of the model (front left, front right, back left, back right); empty before a build. */
    val isometricViews: List<AngleView> get() = AngleView.isometricViewsOf(files, outDir)

    /** The flat views of the four sides (front, back, left, right); empty when the build was made with `no-views`. */
    val flatViews: List<AngleView> get() = AngleView.flatViewsOf(files, outDir)

    /** The picture of the lowest layer, or null when the build wrote no layer maps. */
    val firstLayerMap: File? get() = fileNamed { it == FIRST_LAYER_MAP_PATH }

    /** The instruction PDF, or null when the build was made without the `pdf` option. */
    val instructionsPdf: File? get() = fileNamed { it.endsWith(INSTRUCTIONS_PDF_SUFFIX) }

    /** The model file (`<name>_model.json`), or null when the build was made without `save-model-json`. */
    val modelJson: File? get() = fileNamed { it.endsWith(MODEL_JSON_SUFFIX) }

    private fun fileNamed(matches: (String) -> Boolean): File? =
        files.firstOrNull(matches)?.let { File(outDir, it) }

    internal companion object {
        const val FIRST_LAYER_MAP_PATH = "layers/layer_001.png"
        const val INSTRUCTIONS_PDF_SUFFIX = "_instructions.pdf"
        const val MODEL_JSON_SUFFIX = "_model.json"

        /** Reads the report JSON of the C interface. */
        fun fromReportJson(reportJson: String, outDir: File): BuildResult {
            val report = JSONObject(reportJson)
            return BuildResult(
                pieces = report.getInt("pieces"),
                layers = report.getInt("layers"),
                files = report.getJSONArray("files").toStrings(),
                warnings = report.getJSONArray("warnings").toStrings(),
                outDir = outDir,
            )
        }

        private fun JSONArray.toStrings(): List<String> = List(length()) { index -> getString(index) }
    }
}
