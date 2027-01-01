package com.rinoreyns.imagetobricks.app

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.Column
import androidx.compose.material3.Button
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp

private val RowSpacing = 8.dp

/** Screen 1: the options and the Build button; a failed build shows its message above them. */
@Composable
fun StartSection(state: UiState, phase: BuildPhase, actions: ScreenActions) {
    Column(verticalArrangement = Arrangement.spacedBy(RowSpacing)) {
        if (phase is BuildPhase.Failed) {
            Text(stringResource(R.string.build_failed) + ": " + phase.message)
        }
        Text(stringResource(R.string.options))
        TargetStudsRow(state.settings.targetStuds, actions.changeTargetStuds)
        SwitchRow(stringResource(R.string.hollow), state.settings.hollow, actions.setHollow)
        SwitchRow(stringResource(R.string.instruction_pdf), state.settings.makePdf, actions.setMakePdf)
        Button(onClick = actions.build, enabled = state.canBuild, modifier = Modifier.fillMaxWidth()) {
            Text(stringResource(R.string.build))
        }
    }
}

@Composable
private fun TargetStudsRow(targetStuds: Int, onChange: (Int) -> Unit) {
    Row(
        modifier = Modifier.fillMaxWidth(),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.SpaceBetween,
    ) {
        Text(stringResource(R.string.target_studs))
        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(RowSpacing)) {
            OutlinedButton(onClick = { onChange(-BuildSettings.STEP_STUDS) }) { Text("−") }
            Text(targetStuds.toString())
            OutlinedButton(onClick = { onChange(BuildSettings.STEP_STUDS) }) { Text("+") }
        }
    }
}

@Composable
private fun SwitchRow(label: String, checked: Boolean, onChange: (Boolean) -> Unit) {
    Row(
        modifier = Modifier.fillMaxWidth(),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.SpaceBetween,
    ) {
        Text(label)
        Switch(checked = checked, onCheckedChange = onChange)
    }
}
