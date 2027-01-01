package com.rinoreyns.imagetobricks

/**
 * The JNI functions of `libitb_android.so` (`itb_jni.cpp`). The functions are public members of an internal object so
 * that Kotlin does not mangle their names: the C++ side looks them up by the name written there.
 */
internal object NativeBridge : NativeBuilder {
    private const val LIBRARY_NAME = "itb_android"

    init {
        System.loadLibrary(LIBRARY_NAME)
    }

    external override fun build(glbPath: String, optionsJson: String?, outDir: String): String?

    external override fun lastError(): String
}
