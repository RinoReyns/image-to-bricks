plugins {
    alias(libs.plugins.android.library)
}

// The fonts of the repository, bundled as they are: the library copies DejaVuSans.ttf to the app's files folder
// (`FontInstaller`), because the C++ code reads the font of the pictures from a normal file.
val repositoryFontFolder = rootDir.resolve("../../../assets/fonts")

// `-Pitb.abis=x86_64` builds one ABI only (CI: the emulator runs x86_64, and arm64-v8a is a job of its own).
val nativeAbis = providers.gradleProperty("itb.abis").orNull?.split(",") ?: listOf("arm64-v8a", "x86_64")

android {
    namespace = "com.rinoreyns.imagetobricks"
    // 37.2: the Compose libraries need at least 37.1 (the minor API level is part of the SDK folder name).
    compileSdk {
        version = release(37) { minorApiLevel = 2 }
    }
    ndkVersion = libs.versions.ndk.get()

    defaultConfig {
        minSdk = 28
        testInstrumentationRunner = "androidx.test.runner.AndroidJUnitRunner"
        ndk {
            abiFilters += nativeAbis
        }
        externalNativeBuild {
            cmake {
                // Release in every variant: the C++ tests of CI run Release, and a Debug build of the whole model
                // pipeline is many times slower on the emulator. -g0 after the toolchain's -g: no debug information,
                // which would make the library 100 MB and the compile slower.
                arguments += listOf(
                    "-DANDROID_STL=c++_shared",
                    "-DCMAKE_BUILD_TYPE=Release",
                    "-DCMAKE_C_FLAGS=-g0",
                    "-DCMAKE_CXX_FLAGS=-g0",
                )
            }
        }
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = libs.versions.cmake.get()
        }
    }

    sourceSets["main"].assets.srcDir(repositoryFontFolder)
}

dependencies {
    testImplementation(libs.junit)
    testImplementation(libs.org.json)
    androidTestImplementation(libs.androidx.test.runner)
    androidTestImplementation(libs.androidx.test.ext.junit)
}
