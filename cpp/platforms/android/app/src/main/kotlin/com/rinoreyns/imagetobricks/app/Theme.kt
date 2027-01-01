package com.rinoreyns.imagetobricks.app

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp

val BrickYellow = Color(0xFFFFC93C)
val BrickTeal = Color(0xFF35AABB)
val ScreenTop = Color(0xFF18223A)
val ScreenBottom = Color(0xFF0C111D)
val WarningBackground = Color(0xFF3A2A12)
val WarningBorder = Color(0xFF8A6420)

private val OnYellow = Color(0xFF1C1500)
private val OnTeal = Color(0xFF04181C)
private val BrickColours = listOf(
    Color(0xFFE2483D),
    BrickYellow,
    BrickTeal,
    Color(0xFFFF8A1F),
    Color(0xFF7BC36A),
)

private val DarkBrickColours = darkColorScheme(
    primary = BrickYellow,
    onPrimary = OnYellow,
    secondary = BrickTeal,
    onSecondary = OnTeal,
    secondaryContainer = BrickTeal,
    onSecondaryContainer = OnTeal,
    background = ScreenBottom,
    onBackground = Color(0xFFEEF2FB),
    surface = ScreenBottom,
    onSurface = Color(0xFFEEF2FB),
    onSurfaceVariant = Color(0xFF9FADCB),
    surfaceContainerHighest = Color(0xFF1B2540),
    outline = Color(0xFF47567D),
    outlineVariant = Color(0xFF2B3858),
)

/** The dark look of the app: a night-blue screen, yellow buttons and teal choices (LEGO-like colours). */
@Composable
fun BrickTheme(content: @Composable () -> Unit) {
    MaterialTheme(colorScheme = DarkBrickColours, content = content)
}

private const val STUDS_PER_COLOUR = 2
private val StudWidth = 24.dp
private val StudHeight = 7.dp
private val StudGap = 9.dp
private val StripHeight = 12.dp
private val StripCorner = 3.dp

/** The app's name above a strip of coloured bricks with their studs. */
@Composable
fun BrickTitle(title: String) {
    Column(modifier = Modifier.fillMaxWidth()) {
        Text(title, fontSize = 25.sp, fontWeight = FontWeight.SemiBold)
        Spacer(Modifier.height(10.dp))
        BrickStrip()
    }
}

@Composable
private fun BrickStrip() {
    Canvas(modifier = Modifier.fillMaxWidth().height(StudHeight + StripHeight)) {
        val stripTop = StudHeight.toPx()
        val segmentWidth = size.width / BrickColours.size
        BrickColours.forEachIndexed { index, colour ->
            drawRoundRect(
                colour,
                Offset(segmentWidth * index, stripTop),
                Size(segmentWidth, StripHeight.toPx()),
                CornerRadius(StripCorner.toPx()),
            )
            repeat(STUDS_PER_COLOUR) { stud ->
                val studLeft = segmentWidth * index + StudGap.toPx() + stud * (StudWidth + StudGap).toPx()
                drawRoundRect(
                    colour,
                    Offset(studLeft, 0f),
                    Size(StudWidth.toPx(), StudHeight.toPx() + StripCorner.toPx()),
                    CornerRadius(StripCorner.toPx()),
                )
            }
        }
    }
}
