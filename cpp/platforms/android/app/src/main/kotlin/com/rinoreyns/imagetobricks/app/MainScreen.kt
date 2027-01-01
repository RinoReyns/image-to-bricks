package com.rinoreyns.imagetobricks.app

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Text
import androidx.compose.material3.TopAppBar
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp

private val ScreenPadding = 16.dp
private val SectionSpacing = 12.dp

/** The screen: the model card always, then the start view (options, Build), the running view or the result. */
@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun MainScreen(state: UiState, actions: ScreenActions) {
    Scaffold(topBar = { TopAppBar(title = { Text(stringResource(R.string.app_name)) }) }) { padding ->
        Column(
            modifier = Modifier
                .fillMaxSize()
                .padding(padding)
                .padding(ScreenPadding)
                .verticalScroll(rememberScrollState()),
            verticalArrangement = Arrangement.spacedBy(SectionSpacing),
        ) {
            ModelSection(state, actions)
            when (val phase = state.phase) {
                is BuildPhase.Done -> ResultSection(phase, actions)
                BuildPhase.Running -> RunningSection()
                else -> StartSection(state, phase, actions)
            }
        }
    }
}
