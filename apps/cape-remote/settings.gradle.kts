// settings.gradle.kts is the first file Gradle reads. It answers two questions:
// where do build plugins and libraries come from, and which modules make up the project.

rootProject.name = "CapeRemote"

// Lets a build file name another module as projects.shared instead of project(":shared").
enableFeaturePreview("TYPESAFE_PROJECT_ACCESSORS")

pluginManagement {
    // Where Gradle looks for build plugins.
    repositories {
        google {
            mavenContent {
                // Only ask Google's repository for the groups it actually hosts.
                includeGroupAndSubgroups("androidx")
                includeGroupAndSubgroups("com.android")
                includeGroupAndSubgroups("com.google")
            }
        }
        mavenCentral()
        gradlePluginPortal()
    }
}

dependencyResolutionManagement {
    // Where Gradle looks for the libraries the app itself uses.
    repositories {
        google {
            mavenContent {
                includeGroupAndSubgroups("androidx")
                includeGroupAndSubgroups("com.android")
                includeGroupAndSubgroups("com.google")
            }
        }
        mavenCentral()
    }
}

// Two modules, on purpose:
//  :shared      - everything the Android and iOS apps have in common: what the cape's
//                 Bluetooth values mean, the connection, and the screen itself.
//  :androidApp  - the Android application: the manifest, the permission prompt and
//                 an Activity that shows the shared screen.
// The iOS application is not a Gradle module. It is an Xcode project (iosApp, made
// on the Mac) that uses :shared as a framework.
include(":shared")
include(":androidApp")
