package com.rinoreyns.imagetobricks

import java.security.MessageDigest
import org.json.JSONObject

/**
 * The canonical fingerprint of a build: the SHA-256 of the sorted piece lines "x y z w d h_plates colour notch", one
 * per line, each ended by a newline. It is the same on every platform, so it shows that a phone builds what a desktop
 * builds (docs/cpp_port/PLAN.md, 4.1, level 3).
 */
object ModelFingerprint {
    private const val PIECES_KEY = "bricks"
    private val PIECE_FIELDS = listOf("x", "y", "z", "w", "d", "h_plates", "color", "notch")
    private const val HEX_DIGITS = 2

    /**
     * @param modelJson the text of the model file of a build (`BuildResult.modelJson`).
     * @return the fingerprint as 64 lowercase hex digits.
     */
    fun ofModelJson(modelJson: String): String {
        val bricks = JSONObject(modelJson).getJSONArray(PIECES_KEY)
        val lines = List(bricks.length()) { index -> pieceLine(bricks.getJSONObject(index)) }
        val text = lines.sorted().joinToString(separator = "") { "$it\n" }
        val digest = MessageDigest.getInstance("SHA-256").digest(text.toByteArray(Charsets.US_ASCII))
        return digest.joinToString(separator = "") { "%0${HEX_DIGITS}x".format(it) }
    }

    private fun pieceLine(brick: JSONObject): String =
        PIECE_FIELDS.joinToString(separator = " ") { brick.getInt(it).toString() }
}
