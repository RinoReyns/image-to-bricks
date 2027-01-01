package com.rinoreyns.imagetobricks

import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import java.io.File
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith

/** The library on a device: the native library loads and a failing build comes back as an exception. */
@RunWith(AndroidJUnit4::class)
class ImageToBricksErrorTest {
    private val context get() = InstrumentationRegistry.getInstrumentation().targetContext

    @Test
    fun aMissingModelFileThrowsWithTheNameOfTheFile() {
        val outDir = File(context.cacheDir, "missing_model")
        val failure = runCatching {
            ImageToBricks.build(context, File("/no/such/model.glb"), outDir)
        }.exceptionOrNull()
        assertTrue(failure is ImageToBricksException)
        assertTrue(failure?.message.orEmpty().contains("model.glb"))
    }

    @Test
    fun aWrongOptionValueThrowsWithTheMessageOfTheCommandLine() {
        val outDir = File(context.cacheDir, "wrong_option")
        val failure = runCatching {
            ImageToBricks.build(context, File("/no/such/model.glb"), outDir, mapOf("base-shape" to "square"))
        }.exceptionOrNull()
        assertTrue(failure is ImageToBricksException)
        assertTrue(failure?.message.orEmpty().contains("invalid choice: 'square'"))
    }

    @Test
    fun theFontIsInstalledAsAFile() {
        val folder = FontInstaller.install(context)
        assertTrue(File(folder, "DejaVuSans.ttf").length() > 0)
    }
}
