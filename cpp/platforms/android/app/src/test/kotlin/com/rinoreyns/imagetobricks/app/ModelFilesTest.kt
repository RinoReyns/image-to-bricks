package com.rinoreyns.imagetobricks.app

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class ModelFilesTest {
    @Test
    fun aSafeNameKeepsLettersDigitsAndDashes() {
        assertEquals("my_figure-2.glb", ModelFiles.safeFileName("my_figure-2.glb"))
    }

    @Test
    fun otherCharactersBecomeUnderscores() {
        assertEquals("My_figure__v2_.glb", ModelFiles.safeFileName("My figure (v2).glb"))
    }

    @Test
    fun anEmptyNameGetsADefault() {
        assertEquals("model.glb", ModelFiles.safeFileName(".glb"))
    }
}

class SampleModelTest {
    @Test
    fun everySampleIsAGlbFileInTheModelsFolder() {
        for (sample in SampleModel.entries) {
            assertTrue(sample.assetPath.startsWith("models/"))
            assertTrue(sample.assetPath.endsWith(".glb"))
        }
    }

    @Test
    fun theThreeSamplesAreRobotFrogAndBear() {
        assertEquals(listOf("Robot", "Frog", "Bear"), SampleModel.entries.map { it.label })
    }
}
