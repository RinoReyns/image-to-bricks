// The Android project of image-to-bricks: the library (the C++ build behind a Kotlin API) and a test app.
pluginManagement {
    repositories {
        google()
        mavenCentral()
        gradlePluginPortal()
    }
}

dependencyResolutionManagement {
    repositoriesMode.set(RepositoriesMode.FAIL_ON_PROJECT_REPOS)
    repositories {
        google()
        mavenCentral()
    }
}

rootProject.name = "image-to-bricks-android"
include(":library", ":app")
