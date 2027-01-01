package com.rinoreyns.imagetobricks.app

import org.junit.Assert.assertEquals
import org.junit.Test

class WarningTextTest {
    @Test
    fun theMissingBaseWarningNamesTheStandSwitchNotTheCommandLineOption() {
        val line = "  WARNING: unstable without a base. Add --base with a margin of at least 1 studs."
        assertEquals(WarningText.UNSTABLE_WITHOUT_BASE_SENTENCE, WarningText.plain(line))
    }

    @Test
    fun otherWarningsLoseTheMarkAndStartWithACapital() {
        val line = "  WARNING: 2 base piece(s) are not connected to the rest"
        assertEquals("2 base piece(s) are not connected to the rest", WarningText.plain(line))
        assertEquals("Drop box 1: nothing removed", WarningText.plain("  WARNING drop box 1: nothing removed"))
    }

    @Test
    fun aWarningInTheMiddleOfALineKeepsOnlyItsText() {
        val line = "paint 1 - WARNING: no cell in the box, nothing painted"
        assertEquals("No cell in the box, nothing painted", WarningText.plain(line))
    }
}
