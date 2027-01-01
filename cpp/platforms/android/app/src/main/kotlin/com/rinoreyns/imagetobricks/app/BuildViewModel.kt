package com.rinoreyns.imagetobricks.app

import android.app.Application
import android.net.Uri
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import com.rinoreyns.imagetobricks.ImageToBricks
import com.rinoreyns.imagetobricks.ImageToBricksException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.update
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

/** The state of the screen and the actions on it; a build survives a turn of the phone. */
class BuildViewModel(application: Application) : AndroidViewModel(application) {
    private val files = ModelFiles(application)
    private val mutableState = MutableStateFlow(UiState())
    val state: StateFlow<UiState> = mutableState.asStateFlow()

    fun selectSample(sample: SampleModel) {
        viewModelScope.launch {
            val file = withContext(Dispatchers.IO) { files.sampleFile(sample) }
            val model = SelectedModel(sample.label, file, SampleModel.ROTATE_X_DEGREES, sample)
            mutableState.update { it.copy(model = model, phase = BuildPhase.Idle) }
        }
    }

    fun loadModel(uri: Uri) {
        viewModelScope.launch {
            val model = withContext(Dispatchers.IO) { files.pickedFile(uri) }
            val phase = if (model == null) BuildPhase.Failed(MODEL_UNREADABLE) else BuildPhase.Idle
            mutableState.update { it.copy(model = model ?: it.model, phase = phase) }
        }
    }

    fun changeTargetStuds(step: Int) = updateSettings { it.withTargetStudsChangedBy(step) }

    fun setHollow(hollow: Boolean) = updateSettings { it.copy(hollow = hollow) }

    fun setStand(stand: Boolean) = updateSettings { it.copy(stand = stand) }

    fun setMakePdf(makePdf: Boolean) = updateSettings { it.copy(makePdf = makePdf) }

    fun backToModelChoice() = mutableState.update { it.copy(phase = BuildPhase.Idle) }

    fun build() {
        val current = mutableState.value
        val model = current.model?.takeIf { current.canBuild } ?: return
        mutableState.update { it.copy(phase = BuildPhase.Running) }
        viewModelScope.launch {
            val phase = withContext(Dispatchers.IO) { buildPhaseOf(model, current.settings) }
            mutableState.update { it.copy(phase = phase) }
        }
    }

    private fun buildPhaseOf(model: SelectedModel, settings: BuildSettings): BuildPhase {
        val started = System.nanoTime()
        return try {
            val result = ImageToBricks.build(
                getApplication(),
                model.file,
                files.freshOutputFolder(),
                settings.toOptions(model.rotateXDegrees),
            )
            BuildPhase.Done(result, (System.nanoTime() - started) / NANOSECONDS_PER_SECOND)
        } catch (failure: ImageToBricksException) {
            BuildPhase.Failed(failure.message.orEmpty())
        }
    }

    private fun updateSettings(change: (BuildSettings) -> BuildSettings) =
        mutableState.update { it.copy(settings = change(it.settings)) }

    private companion object {
        const val NANOSECONDS_PER_SECOND = 1_000_000_000.0
        const val MODEL_UNREADABLE = "The model file could not be read"
    }
}
