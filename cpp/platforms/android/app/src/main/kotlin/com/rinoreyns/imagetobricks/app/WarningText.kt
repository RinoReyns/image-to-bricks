package com.rinoreyns.imagetobricks.app

/** Turns a "WARNING" line of the build log into a sentence the app can show on its own. */
object WarningText {
    private const val WARNING_MARK = "WARNING"
    private const val UNSTABLE_WITHOUT_BASE = "unstable without a base"

    // The log line names the command-line option --base; in the app the same thing is the Stand switch.
    const val UNSTABLE_WITHOUT_BASE_SENTENCE = "Unstable without a base. Turn on Stand and build again."

    /** The sentence of a warning line: the text after "WARNING", with a capital first letter. */
    fun plain(logLine: String): String {
        if (logLine.contains(UNSTABLE_WITHOUT_BASE)) return UNSTABLE_WITHOUT_BASE_SENTENCE
        val sentence = logLine.substringAfter(WARNING_MARK).trimStart(':', ' ', '-').trim()
        return sentence.replaceFirstChar { it.uppercase() }
    }
}
