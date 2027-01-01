package com.rinoreyns.imagetobricks.app

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.material3.Button
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp

private val RowSpacing = 12.dp

/** Screen 2: the build runs (the C interface reports no progress, so the bar has no end). */
@Composable
fun RunningSection() {
    Column(verticalArrangement = Arrangement.spacedBy(RowSpacing)) {
        Text(stringResource(R.string.building))
        LinearProgressIndicator(modifier = Modifier.fillMaxWidth())
        Button(onClick = {}, enabled = false, modifier = Modifier.fillMaxWidth()) {
            Text(stringResource(R.string.building))
        }
    }
}
