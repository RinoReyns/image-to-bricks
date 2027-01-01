package com.rinoreyns.imagetobricks

import android.content.Context
import java.io.File

/** Puts the font of the pictures (bundled in the library's assets) where the C++ code can read it as a file. */
internal object FontInstaller {
    private const val FONT_FILE_NAME = "DejaVuSans.ttf"
    private const val FONT_FOLDER_NAME = "itb_fonts"

    /**
     * Copies the font to the app's files folder.
     *
     * @param context any context of the app.
     * @return the folder that holds the font file (the value of the `font-dir` option).
     */
    fun install(context: Context): File {
        val folder = File(context.filesDir, FONT_FOLDER_NAME).apply { mkdirs() }
        context.assets.open(FONT_FILE_NAME).use { asset ->
            File(folder, FONT_FILE_NAME).outputStream().use { target -> asset.copyTo(target) }
        }
        return folder
    }
}
