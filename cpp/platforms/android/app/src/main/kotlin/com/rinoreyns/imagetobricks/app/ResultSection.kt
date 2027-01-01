package com.rinoreyns.imagetobricks.app

import android.graphics.BitmapFactory
import android.widget.Toast
import androidx.compose.foundation.Image
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.FilterQuality
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import java.io.File

private val RowSpacing = 12.dp
private val BigNumberSize = 32.sp

/** Screen 3: piece and layer count, the first layer map, Open PDF. */
@Composable
fun ResultSection(done: BuildPhase.Done, actions: ScreenActions) {
    val result = done.result
    Column(verticalArrangement = Arrangement.spacedBy(RowSpacing)) {
        CountsCard(result.pieces, result.layers)
        Text(stringResource(R.string.first_layer_map))
        result.firstLayerMap?.let { LayerMapImage(it) }
        Text(stringResource(R.string.build_summary, result.warnings.size, result.files.size, done.seconds))
        OpenPdfButton(result.instructionsPdf)
        OutlinedButton(onClick = actions.backToModelChoice, modifier = Modifier.fillMaxWidth()) {
            Text(stringResource(R.string.back_to_model_choice))
        }
    }
}

@Composable
private fun CountsCard(pieces: Int, layers: Int) {
    Card(modifier = Modifier.fillMaxWidth()) {
        Row(
            modifier = Modifier.padding(RowSpacing),
            horizontalArrangement = Arrangement.SpaceBetween,
        ) {
            Count(stringResource(R.string.pieces), pieces)
            Count(stringResource(R.string.layers), layers)
        }
    }
}

@Composable
private fun Count(label: String, value: Int) {
    Column {
        Text(label)
        Text(value.toString(), fontSize = BigNumberSize)
    }
}

/** The layer map is a small picture of big pixels: drawn without smoothing so that the studs stay sharp. */
@Composable
private fun LayerMapImage(file: File) {
    val bitmap = remember(file) { BitmapFactory.decodeFile(file.path)?.asImageBitmap() } ?: return
    Image(
        bitmap = bitmap,
        contentDescription = stringResource(R.string.first_layer_map),
        filterQuality = FilterQuality.None,
        modifier = Modifier
            .fillMaxWidth()
            .aspectRatio(bitmap.width.toFloat() / bitmap.height),
    )
}

@Composable
private fun OpenPdfButton(pdf: File?) {
    val context = LocalContext.current
    val message = if (pdf == null) R.string.no_pdf_written else R.string.no_pdf_viewer
    Button(
        onClick = {
            val opened = pdf != null && PdfOpener.open(context, pdf)
            if (!opened) Toast.makeText(context, message, Toast.LENGTH_SHORT).show()
        },
        enabled = pdf != null,
        modifier = Modifier.fillMaxWidth(),
    ) { Text(stringResource(R.string.open_pdf)) }
}
