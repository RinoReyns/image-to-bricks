package com.rinoreyns.imagetobricks.app

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Switch
import androidx.compose.material3.SwitchDefaults
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp

private val RowSpacing = 8.dp
private val CardPadding = 15.dp
private val OptionSpacing = 12.dp

/** Screen 1: the options, each with a line that says what it does, and the Build button. */
@Composable
fun StartSection(state: UiState, phase: BuildPhase, actions: ScreenActions) {
    Column(verticalArrangement = Arrangement.spacedBy(OptionSpacing)) {
        if (phase is BuildPhase.Failed) {
            Text(stringResource(R.string.build_failed) + ": " + phase.message, color = MaterialTheme.colorScheme.error)
        }
        Card(modifier = Modifier.fillMaxWidth()) {
            Column(
                modifier = Modifier.padding(CardPadding),
                verticalArrangement = Arrangement.spacedBy(OptionSpacing),
            ) {
                OptionRow(stringResource(R.string.target_studs), stringResource(R.string.target_studs_help)) {
                    TargetStudsControl(state.settings.targetStuds, actions.changeTargetStuds)
                }
                HorizontalDivider()
                SwitchOption(R.string.hollow, R.string.hollow_help, state.settings.hollow, actions.setHollow)
                HorizontalDivider()
                SwitchOption(R.string.stand, R.string.stand_help, state.settings.stand, actions.setStand)
                HorizontalDivider()
                val pdfHelp = R.string.instruction_pdf_help
                SwitchOption(R.string.instruction_pdf, pdfHelp, state.settings.makePdf, actions.setMakePdf)
            }
        }
        Button(onClick = actions.build, enabled = state.canBuild, modifier = Modifier.fillMaxWidth()) {
            Text(stringResource(R.string.build), fontWeight = FontWeight.Bold)
        }
    }
}

/** A setting: its name and what it does on the left, its control on the right. */
@Composable
private fun OptionRow(title: String, help: String, control: @Composable () -> Unit) {
    Row(
        modifier = Modifier.fillMaxWidth(),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(OptionSpacing),
    ) {
        Column(modifier = Modifier.weight(1f)) {
            Text(title, fontSize = 16.sp)
            Text(help, fontSize = 13.sp, color = MaterialTheme.colorScheme.onSurfaceVariant)
        }
        control()
    }
}

@Composable
private fun SwitchOption(titleId: Int, helpId: Int, checked: Boolean, onChange: (Boolean) -> Unit) {
    OptionRow(stringResource(titleId), stringResource(helpId)) {
        Switch(
            checked = checked,
            onCheckedChange = onChange,
            colors = SwitchDefaults.colors(
                checkedTrackColor = MaterialTheme.colorScheme.secondary,
                checkedThumbColor = MaterialTheme.colorScheme.onBackground,
            ),
        )
    }
}

@Composable
private fun TargetStudsControl(targetStuds: Int, onChange: (Int) -> Unit) {
    Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(RowSpacing)) {
        OutlinedButton(onClick = { onChange(-BuildSettings.STEP_STUDS) }) { Text("−") }
        Text(targetStuds.toString(), fontWeight = FontWeight.Bold)
        OutlinedButton(onClick = { onChange(BuildSettings.STEP_STUDS) }) { Text("+") }
    }
}
