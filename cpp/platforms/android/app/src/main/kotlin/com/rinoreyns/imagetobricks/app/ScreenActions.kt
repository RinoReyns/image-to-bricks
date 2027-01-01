package com.rinoreyns.imagetobricks.app

/** What the buttons of the screen do; the screen itself only draws the state. */
data class ScreenActions(
    val pickModel: () -> Unit,
    val selectSample: (SampleModel) -> Unit,
    val changeTargetStuds: (Int) -> Unit,
    val setHollow: (Boolean) -> Unit,
    val setStand: (Boolean) -> Unit,
    val setMakePdf: (Boolean) -> Unit,
    val build: () -> Unit,
    val backToModelChoice: () -> Unit,
)
