import org.jetbrains.kotlin.gradle.dsl.JvmTarget

plugins {
    // One module, several targets: the same Kotlin is compiled for Android and for iOS.
    alias(libs.plugins.kotlinMultiplatform)
    // The Android target of a multiplatform module.
    alias(libs.plugins.androidMultiplatformLibrary)
    // Compose Multiplatform, and the compiler plugin that @Composable needs.
    alias(libs.plugins.composeMultiplatform)
    alias(libs.plugins.composeCompiler)
}

kotlin {
    // ---- Android
    android {
        // The package for generated code. It must differ from the app's own.
        namespace = "com.example.caperemote.shared"
        compileSdk = libs.versions.androidCompileSdk.get().toInt()
        minSdk = libs.versions.androidMinSdk.get().toInt()

        compilerOptions {
            jvmTarget = JvmTarget.JVM_17
        }

        // Tests are off by default in this plugin. "Host" tests run on the PC, with
        // no phone: `gradlew :shared:testAndroidHostTest` runs what is in commonTest.
        withHostTest {}
    }

    // ---- iOS: a real iPhone or iPad, and the simulator on an Apple-silicon Mac.
    // Each produces a framework called Shared, which the Xcode project uses.
    // On Windows these two are skipped; they are compiled on the Mac.
    listOf(
        iosArm64(),
        iosSimulatorArm64(),
    ).forEach { iosTarget ->
        iosTarget.binaries.framework {
            baseName = "Shared"
            isStatic = true
        }
    }

    compilerOptions {
        // Kable names Bluetooth identifiers with kotlin.uuid.Uuid, which Kotlin
        // still marks as experimental. This accepts that for the whole module.
        optIn.add("kotlin.uuid.ExperimentalUuidApi")
    }

    sourceSets {
        // commonMain is the code every target shares. Nothing in it may use an
        // Android-only or iOS-only API.
        commonMain.dependencies {
            implementation(libs.compose.runtime)
            implementation(libs.compose.foundation)
            implementation(libs.compose.ui)
            implementation(libs.compose.material3)
            implementation(libs.lifecycle.runtime.compose.multiplatform)
            implementation(libs.kable.core)
            implementation(libs.kotlinx.coroutines.core)
        }
        commonTest.dependencies {
            implementation(kotlin("test"))
        }
    }
}
