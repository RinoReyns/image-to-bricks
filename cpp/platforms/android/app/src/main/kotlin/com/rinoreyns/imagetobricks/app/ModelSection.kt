package com.rinoreyns.imagetobricks.app

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.Card
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp

private val CardPadding = 12.dp

/** "Load model", the selected file and the three bundled samples; the result screen shows the model name itself. */
@Composable
fun ModelSection(state: UiState, actions: ScreenActions) {
    val loadingAllowed = state.phase !is BuildPhase.Running
    Column(verticalArrangement = Arrangement.spacedBy(CardPadding)) {
        if (state.phase !is BuildPhase.Done) {
            OutlinedButton(
                onClick = actions.pickModel,
                enabled = loadingAllowed,
                modifier = Modifier.fillMaxWidth(),
            ) { Text(stringResource(R.string.load_model)) }
        }
        if (state.phase !is BuildPhase.Done) {
            SelectedModelCard(state.model)
            SampleRow(state.model?.sample, loadingAllowed, actions.selectSample)
        }
    }
}

@Composable
private fun SelectedModelCard(model: SelectedModel?) {
    Card(modifier = Modifier.fillMaxWidth()) {
        Column(modifier = Modifier.padding(CardPadding)) {
            Text(stringResource(R.string.selected), color = MaterialTheme.colorScheme.onSurfaceVariant)
            Text(model?.name ?: stringResource(R.string.no_model_selected))
        }
    }
}

@Composable
private fun SampleRow(selected: SampleModel?, enabled: Boolean, onSelect: (SampleModel) -> Unit) {
    Column(verticalArrangement = Arrangement.spacedBy(CardPadding)) {
        Text(stringResource(R.string.samples), color = MaterialTheme.colorScheme.onSurfaceVariant)
        ChoiceRow(
            labels = SampleModel.entries.map { it.label },
            selectedIndex = SampleModel.entries.indexOf(selected),
            enabled = enabled,
        ) { index -> onSelect(SampleModel.entries[index]) }
    }
}
