package com.rinoreyns.imagetobricks.app

import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.widget.Toast
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.FilterQuality
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.pluralStringResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.rinoreyns.imagetobricks.AngleView
import com.rinoreyns.imagetobricks.AngleViewKind
import java.io.File

private val RowSpacing = 12.dp
private val CardPadding = 15.dp
private val BigNumberSize = 36.sp
private val PictureHeight = 380.dp
private val PictureCorner = RoundedCornerShape(18.dp)

/** What the pictures show: the model drawn as a solid, or the bricks of one side as a flat grid. */
private enum class PictureStyle(val labelId: Int) {
    SOLID(R.string.view_solid),
    FLAT(R.string.view_flat),
}

/** Screen 3: model and counts, pictures from several angles, warnings, Open PDF. */
@Composable
fun ResultSection(done: BuildPhase.Done, modelName: String, actions: ScreenActions) {
    val result = done.result
    Column(verticalArrangement = Arrangement.spacedBy(RowSpacing)) {
        CountsCard(modelName, result.pieces, result.layers)
        AnglePictures(solidViews = result.isometricViews, flatViews = result.flatViews)
        if (result.warnings.isNotEmpty()) WarningCard(result.warnings)
        Text(
            stringResource(R.string.build_summary, done.seconds),
            color = MaterialTheme.colorScheme.onSurfaceVariant,
        )
        OpenPdfButton(result.instructionsPdf)
        OutlinedButton(onClick = actions.backToModelChoice, modifier = Modifier.fillMaxWidth()) {
            Text(stringResource(R.string.back_to_model_choice))
        }
    }
}

@Composable
private fun CountsCard(modelName: String, pieces: Int, layers: Int) {
    Card(modifier = Modifier.fillMaxWidth()) {
        Row(
            modifier = Modifier.fillMaxWidth().padding(CardPadding),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(RowSpacing),
        ) {
            Column(modifier = Modifier.weight(1.4f)) {
                Text(stringResource(R.string.model), color = MaterialTheme.colorScheme.onSurfaceVariant)
                Text(modelName, fontSize = 17.sp)
            }
            Count(stringResource(R.string.pieces), pieces, Modifier.weight(1f))
            Count(stringResource(R.string.layers), layers, Modifier.weight(1f))
        }
    }
}

@Composable
private fun Count(label: String, value: Int, modifier: Modifier) {
    Column(modifier = modifier) {
        Text(label, color = MaterialTheme.colorScheme.onSurfaceVariant)
        Text(
            value.toString(),
            fontSize = BigNumberSize,
            fontWeight = FontWeight.Bold,
            color = MaterialTheme.colorScheme.primary,
        )
    }
}

/** Solid or flat, then the angle; a build without flat views (option `no-views`) only offers the solid ones. */
@Composable
private fun AnglePictures(solidViews: List<AngleView>, flatViews: List<AngleView>) {
    var style by rememberSaveable { mutableStateOf(PictureStyle.SOLID) }
    var angleIndex by rememberSaveable { mutableIntStateOf(0) }
    val views = if (style == PictureStyle.SOLID) solidViews else flatViews
    val shown = views.getOrNull(angleIndex) ?: views.firstOrNull()
    Column(verticalArrangement = Arrangement.spacedBy(RowSpacing)) {
        if (flatViews.isNotEmpty()) {
            ChoiceRow(PictureStyle.entries.map { stringResource(it.labelId) }, style.ordinal) {
                style = PictureStyle.entries[it]
            }
        }
        shown?.let { AnglePicture(it) }
        if (views.size > 1) ChoiceRow(views.map { it.label }, views.indexOf(shown)) { angleIndex = it }
    }
}

/** A picture on white (the pictures are drawn on white), without the axis numbers and the title the build added. */
@Composable
private fun AnglePicture(view: AngleView) {
    val picture = remember(view.file) { decodeCropped(view) }
    Box(
        modifier = Modifier
            .fillMaxWidth()
            .height(PictureHeight)
            .background(Color.White, PictureCorner)
            .padding(8.dp),
        contentAlignment = Alignment.Center,
    ) {
        if (picture != null) {
            Image(
                bitmap = picture,
                contentDescription = view.label,
                contentScale = ContentScale.Fit,
                // Flat views are small pictures of big pixels: drawn without smoothing so that the bricks stay sharp.
                filterQuality = if (view.kind == AngleViewKind.FLAT) FilterQuality.None else FilterQuality.Medium,
                modifier = Modifier.fillMaxWidth().height(PictureHeight),
            )
        }
    }
}

private fun decodeCropped(view: AngleView): ImageBitmap? {
    val bitmap = BitmapFactory.decodeFile(view.file.path) ?: return null
    val insets = view.kind.insets
    val width = (bitmap.width - insets.left - insets.right).coerceAtLeast(1)
    val height = (bitmap.height - insets.top - insets.bottom).coerceAtLeast(1)
    return Bitmap.createBitmap(bitmap, insets.left, insets.top, width, height).asImageBitmap()
}

@Composable
private fun WarningCard(warnings: List<String>) {
    Column(
        modifier = Modifier
            .fillMaxWidth()
            .background(WarningBackground, PictureCorner)
            .border(1.dp, WarningBorder, PictureCorner)
            .padding(CardPadding),
    ) {
        Text(
            pluralStringResource(R.plurals.warnings, warnings.size, warnings.size),
            color = MaterialTheme.colorScheme.primary,
            fontWeight = FontWeight.Bold,
        )
        warnings.forEach { Text(WarningText.plain(it), fontSize = 14.sp) }
    }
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
    ) { Text(stringResource(R.string.open_pdf), fontWeight = FontWeight.Bold) }
}
