package com.rinoreyns.imagetobricks.app

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.Card
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.SegmentedButton
import androidx.compose.material3.SegmentedButtonDefaults
import androidx.compose.material3.SingleChoiceSegmentedButtonRow
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp

private val CardPadding = 12.dp

/** "Load model", the selected file and the three bundled samples (screens 1 to 3 of the mock-up). */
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
        SelectedModelCard(state.model)
        if (state.phase !is BuildPhase.Done) {
            SampleRow(state.model?.sample, loadingAllowed, actions.selectSample)
        }
    }
}

@Composable
private fun SelectedModelCard(model: SelectedModel?) {
    Card(modifier = Modifier.fillMaxWidth()) {
        Column(modifier = Modifier.padding(CardPadding)) {
            Text(stringResource(R.string.selected))
            Text(model?.name ?: stringResource(R.string.no_model_selected))
        }
    }
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
private fun SampleRow(selected: SampleModel?, enabled: Boolean, onSelect: (SampleModel) -> Unit) {
    Column(verticalArrangement = Arrangement.spacedBy(CardPadding)) {
        Text(stringResource(R.string.samples))
        SingleChoiceSegmentedButtonRow(modifier = Modifier.fillMaxWidth()) {
            SampleModel.entries.forEachIndexed { index, sample ->
                SegmentedButton(
                    selected = sample == selected,
                    onClick = { onSelect(sample) },
                    enabled = enabled,
                    shape = SegmentedButtonDefaults.itemShape(index, SampleModel.entries.size),
                ) { Text(sample.label) }
            }
        }
    }
}
