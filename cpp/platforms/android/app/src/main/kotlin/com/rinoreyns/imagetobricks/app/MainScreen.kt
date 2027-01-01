package com.rinoreyns.imagetobricks.app

import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Scaffold
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp

private val ScreenPadding = 16.dp
private val SectionSpacing = 12.dp

/** The screen: the title, the model card, then the start view (options, Build), the running view or the result. */
@Composable
fun MainScreen(state: UiState, actions: ScreenActions) {
    Scaffold(
        modifier = Modifier.background(Brush.verticalGradient(listOf(ScreenTop, ScreenBottom))),
        containerColor = Color.Transparent,
        // Without a Surface the default text colour is black; the screen is dark, so say which colour the text has.
        contentColor = MaterialTheme.colorScheme.onBackground,
    ) { padding ->
        Column(
            modifier = Modifier
                .fillMaxSize()
                .padding(padding)
                .padding(ScreenPadding)
                .verticalScroll(rememberScrollState()),
            verticalArrangement = Arrangement.spacedBy(SectionSpacing),
        ) {
            BrickTitle(stringResource(R.string.app_name))
            ModelSection(state, actions)
            when (val phase = state.phase) {
                is BuildPhase.Done -> ResultSection(phase, state.model?.name.orEmpty(), actions)
                BuildPhase.Running -> RunningSection()
                else -> StartSection(state, phase, actions)
            }
        }
    }
}
