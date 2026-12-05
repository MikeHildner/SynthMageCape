// Top-level build file. Plugins are declared here with `apply false`: that pins one
// version for the whole project without applying the plugin to the root itself.
// Each module then opts in to the plugins it needs.
plugins {
    alias(libs.plugins.androidApplication) apply false
    alias(libs.plugins.androidMultiplatformLibrary) apply false
    alias(libs.plugins.kotlinMultiplatform) apply false
    alias(libs.plugins.composeMultiplatform) apply false
    alias(libs.plugins.composeCompiler) apply false
}
