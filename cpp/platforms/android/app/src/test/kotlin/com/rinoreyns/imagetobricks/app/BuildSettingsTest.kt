package com.rinoreyns.imagetobricks.app

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class BuildSettingsTest {
    @Test
    fun theDefaultsBuildAHollowFigureOnAStandWithAPdf() {
        val options = BuildSettings().toOptions(rotateXDegrees = 90)
        assertEquals(BuildSettings.DEFAULT_TARGET_STUDS, options["target-studs"])
        assertEquals(90, options["rotate-x"])
        assertEquals(true, options["hollow"])
        assertEquals(BuildSettings.HOLLOW_SHELL_STUDS, options["shell"])
        assertEquals(BuildSettings.STAND_PLATES, options["base"])
        assertEquals(true, options["pdf"])
    }

    @Test
    fun withoutAStandThereIsNoBaseOption() {
        assertFalse(BuildSettings(stand = false).toOptions(rotateXDegrees = 0).containsKey("base"))
    }

    @Test
    fun theBuildWritesTheFlatViewsBecauseNoViewsIsNeverSet() {
        assertFalse(BuildSettings().toOptions(rotateXDegrees = 0).containsKey("no-views"))
    }

    @Test
    fun aSolidFigureHasNoShellOption() {
        val options = BuildSettings(hollow = false).toOptions(rotateXDegrees = 0)
        assertEquals(false, options["hollow"])
        assertFalse(options.containsKey("shell"))
    }

    @Test
    fun withoutAPdfTheOptionIsFalse() {
        assertEquals(false, BuildSettings(makePdf = false).toOptions(rotateXDegrees = 0)["pdf"])
    }

    @Test
    fun theWidthStaysBetweenTheLimits() {
        val narrowest = BuildSettings(targetStuds = BuildSettings.MIN_TARGET_STUDS).withTargetStudsChangedBy(-1)
        val widest = BuildSettings(targetStuds = BuildSettings.MAX_TARGET_STUDS).withTargetStudsChangedBy(1)
        assertEquals(BuildSettings.MIN_TARGET_STUDS, narrowest.targetStuds)
        assertEquals(BuildSettings.MAX_TARGET_STUDS, widest.targetStuds)
    }

    @Test
    fun aStepMovesTheWidthByThatMany() {
        assertEquals(13, BuildSettings(targetStuds = 12).withTargetStudsChangedBy(1).targetStuds)
    }
}
