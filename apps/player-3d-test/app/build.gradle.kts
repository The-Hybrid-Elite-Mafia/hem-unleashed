plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
}

// The sound parts come from engine/playback/deps/build.sh. Filament and the finished scene files come from tools/get.sh.
val deps: String = System.getenv("HEM_DEPS_DIR") ?: rootDir.resolve("../../engine/playback/.deps").canonicalPath
val filament: String = System.getenv("HEM_FILAMENT") ?: "$deps/filament"
val sceneFiles: String = System.getenv("HEM_SCENE") ?: "$deps/scene"
val abis = mapOf("arm64-v8a" to "android-arm64", "x86_64" to "android-x86_64").filterKeys { a -> System.getenv("HEM_ABIS")?.split(",")?.contains(a) ?: true }
val flat = System.getenv("HEM_NO_3D") != null // the same app without Filament and the scene, only to measure how much they add

val sharedParts = tasks.register<Sync>("sharedParts") {
    abis.forEach { (abi, folder) -> from("$deps/$folder/lib") { include("libav*.so", "libswresample.so"); into(abi) } }
    into(layout.buildDirectory.dir("sharedParts"))
}
val scene = tasks.register<Sync>("scene") {
    if (!flat) from(sceneFiles) { into("scene") }
    into(layout.buildDirectory.dir("scene"))
}
tasks.named("preBuild") { dependsOn(sharedParts, scene) }

android {
    namespace = "com.hybridelitemafia.unleashed.truck3d"
    compileSdk = 36
    buildToolsVersion = "36.0.0"
    defaultConfig {
        applicationId = "com.hybridelitemafia.unleashed.truck3d"
        minSdk = 26
        targetSdk = 36
        versionCode = 1
        versionName = "test 1"
        externalNativeBuild { cmake { arguments("-DHEM_DEPS_ALL=$deps", "-DHEM_FILAMENT=$filament", "-DANDROID_STL=c++_static", "-DCMAKE_BUILD_TYPE=Release", "-DHEM_NO_3D=${if (flat) "ON" else "OFF"}"); targets("hemtruck") } }
        ndk { abiFilters += abis.keys }
    }
    // A test for the owner's phone, signed with a throwaway key. Never for release.
    buildTypes { getByName("release") { isMinifyEnabled = true; isShrinkResources = true; proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt")); signingConfig = signingConfigs.getByName("debug") } }
    ndkVersion = "30.0.16248370" // the one Filament 1.82.0 was made with
    System.getenv("ANDROID_NDK_HOME")?.let { ndkPath = it }
    externalNativeBuild { cmake { path = file("src/main/cpp/CMakeLists.txt"); version = "3.22.1+" } }
    compileOptions { sourceCompatibility = JavaVersion.VERSION_17; targetCompatibility = JavaVersion.VERSION_17 }
    sourceSets["main"].assets.srcDir(layout.buildDirectory.dir("scene"))
    sourceSets["main"].jniLibs.srcDir(layout.buildDirectory.dir("sharedParts"))
    lint { abortOnError = true }
}
kotlin { compilerOptions { jvmTarget = org.jetbrains.kotlin.gradle.dsl.JvmTarget.JVM_17 } }
