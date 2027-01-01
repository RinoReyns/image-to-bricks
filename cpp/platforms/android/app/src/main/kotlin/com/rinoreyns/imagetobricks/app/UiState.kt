package com.rinoreyns.imagetobricks.app

import com.rinoreyns.imagetobricks.BuildResult
import java.io.File

/** The model the next build uses. */
data class SelectedModel(
    val name: String,
    val file: File,
    val rotateXDegrees: Int,
    val sample: SampleModel? = null,
)

/** What the build part of the screen shows. */
sealed interface BuildPhase {
    data object Idle : BuildPhase

    data object Running : BuildPhase

    data class Done(val result: BuildResult, val seconds: Double) : BuildPhase

    data class Failed(val message: String) : BuildPhase
}

/** Everything the screen draws. */
data class UiState(
    val model: SelectedModel? = null,
    val settings: BuildSettings = BuildSettings(),
    val phase: BuildPhase = BuildPhase.Idle,
) {
    val canBuild: Boolean get() = model != null && phase !is BuildPhase.Running
}
