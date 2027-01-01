import javax.inject.Inject

plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.kotlin.compose)
}

/** The files of the repository that the app and its tests bundle, copied as they are (nothing is committed twice). */
abstract class CopyRepositoryFiles : DefaultTask() {
    @get:InputDirectory
    abstract val sourceFolder: DirectoryProperty

    @get:Input
    abstract val fileNames: ListProperty<String>

    @get:Input
    abstract val assetSubfolder: Property<String>

    @get:OutputDirectory
    abstract val assetRoot: DirectoryProperty

    @get:Inject
    abstract val fileSystem: FileSystemOperations

    @TaskAction
    fun copyFiles() {
        fileSystem.sync {
            from(sourceFolder) { include(fileNames.get()) }
            into(assetRoot.dir(assetSubfolder))
        }
    }
}

val repositoryRoot = rootDir.resolve("../../..")

val copySampleModels = tasks.register<CopyRepositoryFiles>("copySampleModels") {
    sourceFolder.set(repositoryRoot.resolve("tests/fixtures/public"))
    fileNames.set(listOf("robot.glb", "frog.glb", "bear.glb", "stock.csv"))
    assetSubfolder.set("models")
    assetRoot.set(layout.buildDirectory.dir("generated/sampleAssets"))
}

val copyGoldenFingerprints = tasks.register<CopyRepositoryFiles>("copyGoldenFingerprints") {
    sourceFolder.set(repositoryRoot.resolve("cpp/tests/parity_data/golden"))
    fileNames.set(listOf("robot.fingerprint.txt"))
    assetSubfolder.set("golden")
    assetRoot.set(layout.buildDirectory.dir("generated/goldenAssets"))
}

android {
    namespace = "com.rinoreyns.imagetobricks.app"
    // 37.2: the Compose libraries need at least 37.1 (the minor API level is part of the SDK folder name).
    compileSdk {
        version = release(37) { minorApiLevel = 2 }
    }

    defaultConfig {
        applicationId = "com.rinoreyns.imagetobricks.app"
        minSdk = 28
        targetSdk = 36
        versionCode = 1
        versionName = "0.1.0"
        testInstrumentationRunner = "androidx.test.runner.AndroidJUnitRunner"
    }

    buildFeatures {
        compose = true
    }
}

androidComponents {
    onVariants { variant ->
        variant.sources.assets?.addGeneratedSourceDirectory(copySampleModels, CopyRepositoryFiles::assetRoot)
        variant.androidTest?.sources?.assets?.addGeneratedSourceDirectory(
            copyGoldenFingerprints,
            CopyRepositoryFiles::assetRoot,
        )
    }
}

dependencies {
    implementation(project(":library"))
    implementation(platform(libs.androidx.compose.bom))
    implementation(libs.androidx.core.ktx)
    implementation(libs.androidx.activity.compose)
    implementation(libs.androidx.lifecycle.viewmodel.compose)
    implementation(libs.androidx.compose.ui)
    implementation(libs.androidx.compose.material3)
    implementation(libs.kotlinx.coroutines.android)

    testImplementation(libs.junit)

    androidTestImplementation(libs.androidx.test.runner)
    androidTestImplementation(libs.androidx.test.ext.junit)
}
