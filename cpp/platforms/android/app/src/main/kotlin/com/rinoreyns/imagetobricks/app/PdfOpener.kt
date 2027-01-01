package com.rinoreyns.imagetobricks.app

import android.content.ActivityNotFoundException
import android.content.Context
import android.content.Intent
import androidx.core.content.FileProvider
import java.io.File

/** Hands a PDF of the app's files folder to an external viewer. */
object PdfOpener {
    private const val PDF_MIME_TYPE = "application/pdf"

    /** @return false when no installed app shows PDF files. */
    fun open(context: Context, pdf: File): Boolean {
        val uri = FileProvider.getUriForFile(context, "${context.packageName}.files", pdf)
        val intent = Intent(Intent.ACTION_VIEW)
            .setDataAndType(uri, PDF_MIME_TYPE)
            .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_ACTIVITY_NEW_TASK)
        return try {
            context.startActivity(intent)
            true
        } catch (_: ActivityNotFoundException) {
            false
        }
    }
}
