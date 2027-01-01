package com.rinoreyns.imagetobricks

import java.io.File
import org.junit.Assert.assertEquals
import org.junit.Test

class AngleViewTest {
    private val outDir = File("out")
    private val files = listOf(
        "layers/layer_001.png",
        "layers/robot_isometric_front_left.png",
        "layers/robot_isometric_front_right.png",
        "layers/robot_isometric_overview.png",
        "layers/robot_isometric_rear_left.png",
        "layers/robot_isometric_rear_right.png",
        "robot_view_back.png",
        "robot_view_front.png",
        "robot_view_left.png",
        "robot_view_right.png",
        "layers/cumulative/step_001.png",
    )

    @Test
    fun theDrawnViewsKeepTheBuildOrderAndSkipTheOverview() {
        val labels = AngleView.isometricViewsOf(files, outDir).map { it.label }
        assertEquals(listOf("Front left", "Front right", "Back left", "Back right"), labels)
    }

    @Test
    fun theFlatViewsComeInTheOrderFrontBackLeftRight() {
        val views = AngleView.flatViewsOf(files, outDir)
        assertEquals(listOf("Front", "Back", "Left", "Right"), views.map { it.label })
        assertEquals(File(outDir, "robot_view_front.png"), views.first().file)
    }

    @Test
    fun aBuildWithoutViewsHasNoAngleViews() {
        assertEquals(emptyList<AngleView>(), AngleView.flatViewsOf(listOf("layers/layer_001.png"), outDir))
    }

    @Test
    fun theResultOffersBothKindsOfView() {
        val result = BuildResult(pieces = 1, layers = 1, files = files, warnings = emptyList(), outDir = outDir)
        assertEquals(4, result.isometricViews.size)
        assertEquals(4, result.flatViews.size)
    }
}
