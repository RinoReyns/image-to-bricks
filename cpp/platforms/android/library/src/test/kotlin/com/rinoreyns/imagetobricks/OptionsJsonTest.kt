package com.rinoreyns.imagetobricks

import org.json.JSONObject
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class OptionsJsonTest {
    @Test
    fun numbersStringsAndFlagsKeepTheirJsonType() {
        val json = JSONObject(optionsToJson(mapOf("target-studs" to 12, "base-shape" to "rounded", "hollow" to true)))
        assertEquals(12, json.getInt("target-studs"))
        assertEquals("rounded", json.getString("base-shape"))
        assertTrue(json.getBoolean("hollow"))
    }

    @Test
    fun aNullValueStaysInTheObjectAsJsonNull() {
        val json = JSONObject(optionsToJson(mapOf("pdf" to null)))
        assertTrue(json.isNull("pdf"))
    }

    @Test
    fun aListBecomesAnArray() {
        val json = JSONObject(optionsToJson(mapOf("carve-gap" to listOf(1, 2))))
        assertEquals(2, json.getJSONArray("carve-gap").length())
        assertEquals(2, json.getJSONArray("carve-gap").getInt(1))
    }

    @Test
    fun noOptionsGiveAnEmptyObject() {
        assertEquals("{}", optionsToJson(emptyMap()))
    }

    @Test(expected = IllegalArgumentException::class)
    fun aValueOfAnotherTypeIsRefusedWithTheOptionName() {
        optionsToJson(mapOf("stock" to java.io.File("stock.csv")))
    }

    @Test(expected = IllegalArgumentException::class)
    fun anEmptyOptionNameIsRefused() {
        optionsToJson(mapOf(" " to 1))
    }
}
