package com.rinoreyns.imagetobricks.app

import android.content.Context
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import com.rinoreyns.imagetobricks.BuildResult
import com.rinoreyns.imagetobricks.ImageToBricks
import com.rinoreyns.imagetobricks.ModelFingerprint
import java.io.File
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith

/**
 * The C++ build on a device: the robot built with the options of its golden case must have the canonical fingerprint
 * that Python and the desktop builds write (cpp/tests/parity_data/golden/robot.fingerprint.txt).
 */
@RunWith(AndroidJUnit4::class)
class RobotFingerprintTest {
    private val appContext: Context get() = InstrumentationRegistry.getInstrumentation().targetContext
    private val testContext: Context get() = InstrumentationRegistry.getInstrumentation().context

    @Test
    fun theRobotHasTheCanonicalFingerprint() {
        val result = buildRobot()
        val modelFile = assertNotNull(result.modelJson)
        val actual = ModelFingerprint.ofModelJson(modelFile.readText())
        assertEquals(goldenFingerprint("robot"), actual)
    }

    @Test
    fun theRobotBuildWritesTheFirstLayerMapAndThePdf() {
        val result = buildRobot(extraOptions = mapOf("pdf" to true))
        assertTrue(result.pieces > 0)
        assertTrue(result.layers > 0)
        assertTrue(result.firstLayerMap?.length() ?: 0 > 0)
        assertTrue(result.instructionsPdf?.length() ?: 0 > 0)
    }

    @Test
    fun aBuildWithoutTheNoViewsOptionWritesFourDrawnAndFourFlatViews() {
        val result = buildRobot(extraOptions = mapOf("no-views" to false))
        assertEquals(4, result.isometricViews.size)
        assertEquals(4, result.flatViews.size)
        assertTrue(result.flatViews.all { it.file.length() > 0 })
    }

    private fun assertNotNull(file: File?): File {
        assertNotNull("the build wrote no model file", file)
        return file!!
    }

    private fun buildRobot(extraOptions: Map<String, Any?> = emptyMap()): BuildResult {
        val robot = copyAsset(appContext, "models/robot.glb")
        val stock = copyAsset(appContext, "models/stock.csv")
        val outDir = File(appContext.cacheDir, "robot_build").apply { deleteRecursively() }
        return ImageToBricks.build(appContext, robot, outDir, RobotGoldenOptions.forStock(stock) + extraOptions)
    }

    private fun goldenFingerprint(caseName: String): String =
        testContext.assets.open("golden/$caseName.fingerprint.txt").bufferedReader().use { it.readText().trim() }

    private fun copyAsset(context: Context, assetPath: String): File {
        val target = File(context.cacheDir, assetPath.substringAfterLast('/'))
        context.assets.open(assetPath).use { input -> target.outputStream().use { input.copyTo(it) } }
        return target
    }
}
