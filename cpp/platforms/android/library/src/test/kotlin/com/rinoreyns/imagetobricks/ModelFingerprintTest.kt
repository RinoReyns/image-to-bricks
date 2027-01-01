package com.rinoreyns.imagetobricks

import org.junit.Assert.assertEquals
import org.junit.Test

class ModelFingerprintTest {
    private fun modelWith(vararg bricks: String) = """{"bricks": [${bricks.joinToString(",")}], "accents": []}"""

    private val firstBrick = """{"x":1,"y":2,"z":3,"w":1,"d":2,"h_plates":3,"color":6,"notch":-1}"""
    private val secondBrick = """{"x":0,"y":0,"z":0,"w":2,"d":4,"h_plates":1,"color":3,"notch":-1}"""

    @Test
    fun theFingerprintIsTheSha256OfTheSortedPieceLines() {
        // Python: sha256("0 0 0 2 4 1 3 -1\n1 2 3 1 2 3 6 -1\n")
        assertEquals(
            "ef442d3222a466a7787d144392fb6d107cd08f13d7336f03bd3743ce6a76d88f",
            ModelFingerprint.ofModelJson(modelWith(firstBrick, secondBrick)),
        )
    }

    @Test
    fun theOrderOfThePiecesDoesNotMatter() {
        assertEquals(
            ModelFingerprint.ofModelJson(modelWith(firstBrick, secondBrick)),
            ModelFingerprint.ofModelJson(modelWith(secondBrick, firstBrick)),
        )
    }

    @Test
    fun aDifferentPieceChangesTheFingerprint() {
        val moved = firstBrick.replace("\"x\":1", "\"x\":5")
        val original = ModelFingerprint.ofModelJson(modelWith(firstBrick, secondBrick))
        assert(original != ModelFingerprint.ofModelJson(modelWith(moved, secondBrick)))
    }
}
