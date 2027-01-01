package com.rinoreyns.imagetobricks.app

import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.activity.viewModels
import androidx.compose.material3.MaterialTheme
import androidx.compose.runtime.getValue
import androidx.lifecycle.compose.collectAsStateWithLifecycle

/** The one screen of the test app. */
class MainActivity : ComponentActivity() {
    private val viewModel: BuildViewModel by viewModels()

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent {
            MaterialTheme {
                val state by viewModel.state.collectAsStateWithLifecycle()
                val pickModel = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
                    uri?.let(viewModel::loadModel)
                }
                MainScreen(state, screenActions(onPickModel = { pickModel.launch(arrayOf(ANY_MIME_TYPE)) }))
            }
        }
    }

    private fun screenActions(onPickModel: () -> Unit) =
        ScreenActions(
            pickModel = onPickModel,
            selectSample = viewModel::selectSample,
            changeTargetStuds = viewModel::changeTargetStuds,
            setHollow = viewModel::setHollow,
            setMakePdf = viewModel::setMakePdf,
            build = viewModel::build,
            backToModelChoice = viewModel::backToModelChoice,
        )

    private companion object {
        // GLB has no registered MIME type that every file picker knows.
        const val ANY_MIME_TYPE = "*/*"
    }
}
