package com.rinoreyns.imagetobricks

import java.io.File
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

/** A [NativeBuilder] that answers with a fixed report, or fails, and remembers what it was asked. */
private class FakeNativeBuilder(private val report: String?, private val error: String = "") : NativeBuilder {
    var glbPath: String? = null
    var optionsJson: String? = null
    var outDir: String? = null

    override fun build(glbPath: String, optionsJson: String?, outDir: String): String? {
        this.glbPath = glbPath
        this.optionsJson = optionsJson
        this.outDir = outDir
        return report
    }

    override fun lastError(): String = error
}

class ImageToBricksTest {
    private val outDir = File("out")
    private val report = """
        {"pieces": 214, "layers": 18,
         "files": ["robot_instructions.pdf", "robot_model.json", "layers/layer_001.png", "run_log.txt"],
         "warnings": ["WARNING: thin wall"]}
    """.trimIndent()

    @Test
    fun theReportBecomesABuildResultWithTheNamedFiles() {
        val result = ImageToBricks.runBuild(FakeNativeBuilder(report), File("robot.glb"), outDir, emptyMap())
        assertEquals(214, result.pieces)
        assertEquals(18, result.layers)
        assertEquals(listOf("WARNING: thin wall"), result.warnings)
        assertEquals(File(outDir, "robot_instructions.pdf"), result.instructionsPdf)
        assertEquals(File(outDir, "layers/layer_001.png"), result.firstLayerMap)
        assertEquals(File(outDir, "robot_model.json"), result.modelJson)
    }

    @Test
    fun aBuildWithoutPdfHasNoInstructionsFile() {
        val plain = """{"pieces": 1, "layers": 1, "files": ["run_log.txt"], "warnings": []}"""
        val result = ImageToBricks.runBuild(FakeNativeBuilder(plain), File("robot.glb"), outDir, emptyMap())
        assertNull(result.instructionsPdf)
        assertNull(result.firstLayerMap)
    }

    @Test
    fun theNativeCallGetsThePathsAndTheOptionsAsJson() {
        val native = FakeNativeBuilder(report)
        ImageToBricks.runBuild(native, File("robot.glb"), outDir, mapOf("target-studs" to 12))
        assertEquals("robot.glb", native.glbPath)
        assertEquals("out", native.outDir)
        assertEquals("""{"target-studs":12}""", native.optionsJson)
    }

    @Test
    fun aFailedBuildThrowsTheMessageOfTheNativeLibrary() {
        val native = FakeNativeBuilder(report = null, error = "--base-shape: invalid choice: 'square'")
        val failure = runCatching { ImageToBricks.runBuild(native, File("robot.glb"), outDir, emptyMap()) }
            .exceptionOrNull()
        assertTrue(failure is ImageToBricksException)
        assertEquals("--base-shape: invalid choice: 'square'", failure?.message)
    }
}
