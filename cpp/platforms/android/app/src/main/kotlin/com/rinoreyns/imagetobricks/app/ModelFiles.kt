package com.rinoreyns.imagetobricks.app

import android.content.Context
import android.net.Uri
import android.provider.OpenableColumns
import java.io.File

/** Puts the model files where the C++ build can open them as normal files. */
class ModelFiles(private val context: Context) {
    private val modelFolder = File(context.cacheDir, MODEL_FOLDER_NAME)
    private val outputRoot = File(context.filesDir, OUTPUT_FOLDER_NAME)

    /** Copies a bundled sample out of the assets. */
    fun sampleFile(sample: SampleModel): File {
        val target = File(modelFolder.apply { mkdirs() }, sample.assetFileName)
        context.assets.open(sample.assetPath).use { input -> target.outputStream().use { input.copyTo(it) } }
        return target
    }

    /** Copies a model the user picked; returns null when it cannot be read. */
    fun pickedFile(uri: Uri): SelectedModel? {
        val name = displayName(uri)
        val target = File(modelFolder.apply { mkdirs() }, safeFileName(name))
        val copied = runCatching {
            context.contentResolver.openInputStream(uri)?.use { input ->
                target.outputStream().use { input.copyTo(it) }
            }
        }.getOrNull()
        return copied?.let { SelectedModel(name = name, file = target, rotateXDegrees = 0) }
    }

    /** A new empty folder for one build; the output of the build before is deleted. */
    fun freshOutputFolder(): File {
        outputRoot.deleteRecursively()
        return File(outputRoot, BUILD_FOLDER_NAME).apply { mkdirs() }
    }

    private fun displayName(uri: Uri): String {
        val column = OpenableColumns.DISPLAY_NAME
        val name = context.contentResolver.query(uri, arrayOf(column), null, null, null)?.use { cursor ->
            if (cursor.moveToFirst()) cursor.getString(cursor.getColumnIndexOrThrow(column)) else null
        }
        return name ?: DEFAULT_PICKED_NAME
    }

    companion object {
        const val OUTPUT_FOLDER_NAME = "outputs"
        private const val BUILD_FOLDER_NAME = "build"
        private const val MODEL_FOLDER_NAME = "models"
        private const val DEFAULT_PICKED_NAME = "model.glb"

        /** The name with every character the output file names could not hold replaced by "_", ending in ".glb". */
        fun safeFileName(name: String): String {
            val stem = name.substringBeforeLast('.').replace(Regex("[^A-Za-z0-9_-]"), "_").ifEmpty { "model" }
            return "$stem.glb"
        }
    }
}
