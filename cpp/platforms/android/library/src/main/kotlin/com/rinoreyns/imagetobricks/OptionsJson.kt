package com.rinoreyns.imagetobricks

import org.json.JSONArray
import org.json.JSONObject

/**
 * Writes build options as the JSON object of the C interface. The keys are the option names of the command line `itb`,
 * with or without the leading dashes. A value is a number or a string (the option with that value), `true` (an option
 * without a value), `false` or `null` (left out), or a list (a list option once per element, or the two values of a
 * pair option).
 *
 * @param options the options by name.
 * @return the JSON text.
 */
internal fun optionsToJson(options: Map<String, Any?>): String {
    val json = JSONObject()
    for ((name, value) in options) {
        require(name.isNotBlank()) { "an option name is empty" }
        json.put(name, jsonValueOf(name, value))
    }
    return json.toString()
}

private fun jsonValueOf(name: String, value: Any?): Any =
    when (value) {
        null -> JSONObject.NULL
        is Boolean, is Number, is String -> value
        is Iterable<*> -> JSONArray().also { array -> value.forEach { array.put(jsonValueOf(name, it)) } }
        else -> throw IllegalArgumentException("option '$name' has a value of the type ${value::class.simpleName}")
    }
