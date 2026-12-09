import org.jetbrains.kotlin.gradle.dsl.JvmTarget

plugins {
    // Builds an installable Android app (an APK). Also compiles the Kotlin sources.
    alias(libs.plugins.androidApplication)
    // Kotlin compiler plugin that turns @Composable functions into Compose UI code.
    alias(libs.plugins.composeCompiler)
}

android {
    // The Kotlin/Java package for generated code such as the R class.
    namespace = "com.example.caperemote.android"

    compileSdk = libs.versions.androidCompileSdk.get().toInt()

    defaultConfig {
        // The app's unique identity on a phone and in a store; the same as the
        // iOS app's. The Kotlin packages keep the name they were written under
        // (com.example.caperemote), which nothing outside the code sees.
        applicationId = "org.hildner.caperemote"
        minSdk = libs.versions.androidMinSdk.get().toInt()
        targetSdk = libs.versions.androidTargetSdk.get().toInt()
        versionCode = 1
        versionName = "0.1.0"
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}

kotlin {
    compilerOptions {
        jvmTarget = JvmTarget.JVM_17
    }
}

dependencies {
    // The shared module: the connection to the cape and the screen.
    implementation(projects.shared)

    // ComponentActivity and setContent { }, the bridge from an Activity into Compose.
    implementation(libs.androidx.activity.compose)
    // LifecycleResumeEffect, for checking the permission again when the app returns.
    implementation(libs.androidx.lifecycle.runtime.compose)

    // For the permission screen, which is drawn here and not in :shared because
    // asking for a permission is an Android matter.
    implementation(libs.compose.runtime)
    implementation(libs.compose.foundation)
    implementation(libs.compose.ui)
    implementation(libs.compose.material3)
}
