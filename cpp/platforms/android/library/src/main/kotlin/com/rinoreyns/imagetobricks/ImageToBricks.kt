package com.rinoreyns.imagetobricks

import android.content.Context
import java.io.File
import java.util.concurrent.Callable
import java.util.concurrent.ExecutionException
import java.util.concurrent.Executors

/**
 * The C++ build of image-to-bricks: a GLB model in; a brick model, CSV files, layer pictures and a PDF out.
 */
object ImageToBricks {
    private const val FONT_DIR_OPTION = "font-dir"
    private const val BUILD_THREAD_NAME = "itb-build"

    // The C++ build recurses over the model, and a Java thread has a small native stack (about 1 MB): the build runs on
    // a thread of its own with room, which is also the one thread that builds, so two builds never overlap.
    private const val BUILD_THREAD_STACK_BYTES = 64L * 1024 * 1024

    private val buildExecutor = Executors.newSingleThreadExecutor { task ->
        Thread(null, task, BUILD_THREAD_NAME, BUILD_THREAD_STACK_BYTES).apply { isDaemon = true }
    }

    /**
     * Builds a model and writes its files. Takes seconds to minutes and waits for the result: call it from a
     * background thread, never from the main thread. One build runs at a time in a process, the others wait.
     *
     * @param context any context of the app (the font of the pictures is installed in its files folder).
     * @param glbFile the model file.
     * @param outDir the output folder; made when missing.
     * @param options the options of the command line `itb` by name: `"target-studs" to 12`, `"hollow" to true`,
     *   `"pdf" to true`; `true` is a flag, `false` or `null` leaves the option out, a list is a list or pair option.
     *   `outdir` is not an option here.
     * @return what the build made.
     * @throws ImageToBricksException when the build fails, with the command line's own message.
     */
    fun build(
        context: Context,
        glbFile: File,
        outDir: File,
        options: Map<String, Any?> = emptyMap(),
    ): BuildResult {
        val fontFolder = FontInstaller.install(context)
        val allOptions = mapOf(FONT_DIR_OPTION to fontFolder.path) + options
        val build = buildExecutor.submit(Callable { runBuild(NativeBridge, glbFile, outDir, allOptions) })
        try {
            return build.get()
        } catch (failure: ExecutionException) {
            throw failure.cause ?: failure
        }
    }

    /** The build itself, on any [NativeBuilder]; both native calls run on the calling thread. */
    internal fun runBuild(
        native: NativeBuilder,
        glbFile: File,
        outDir: File,
        options: Map<String, Any?>,
    ): BuildResult {
        val report = native.build(glbFile.path, optionsToJson(options), outDir.path)
            ?: throw ImageToBricksException(native.lastError())
        return BuildResult.fromReportJson(report, outDir)
    }
}
