plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
    id("org.jetbrains.kotlin.plugin.compose")
}

// The owner's visuals: looks, pictures and drawing code, at one fixed commit of their own branch.
val visuals: File = rootDir.resolve(".deps/visuals")
val takeVisuals = tasks.register<Exec>("takeVisuals") { inputs.file(rootDir.resolve("tools/visuals.sh")); commandLine("bash", rootDir.resolve("tools/visuals.sh").path, visuals.path) }
tasks.configureEach { if (name == "preBuild" || name.startsWith("configureCMake") || name.startsWith("buildCMake")) dependsOn(takeVisuals) }

android {
    namespace = "com.hybridelitemafia.unleashed.equalizer"
    compileSdk = 36
    buildToolsVersion = "36.0.0"
    ndkVersion = "27.2.12479018"
    defaultConfig {
        applicationId = "com.hybridelitemafia.unleashed.equalizer"
        minSdk = 29
        targetSdk = 36
        versionCode = 3
        versionName = "0.3"
        testInstrumentationRunner = "androidx.test.runner.AndroidJUnitRunner"
        ndk { abiFilters += System.getenv("HEM_ABIS")?.split(",") ?: listOf("arm64-v8a", "armeabi-v7a", "x86_64") }
        externalNativeBuild { cmake { arguments += listOf("-DANDROID_STL=c++_static", "-DCMAKE_BUILD_TYPE=Release", "-DHEM_VISUALS=${visuals.path}") } }
    }
    buildTypes {
        release {
            isMinifyEnabled = true
            isShrinkResources = true
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"), "keep.pro")
        }
        // The release exactly as it will be, but with the test key, to try it on a phone before the real key exists.
        create("trial") { initWith(getByName("release")); signingConfig = signingConfigs.getByName("debug"); matchingFallbacks += "release" }
    }
    externalNativeBuild { cmake { path = file("src/main/cpp/CMakeLists.txt"); version = "3.22.1" } }
    buildFeatures { compose = true }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
    sourceSets.getByName("main").assets.srcDir(visuals.resolve("assets"))
    testOptions { unitTests { isIncludeAndroidResources = true } }
    lint { abortOnError = true }
    packaging { dex { useLegacyPackaging = false } } // our code lies in the app file unpacked, so the phone can read it in place
}

kotlin { compilerOptions { jvmTarget = org.jetbrains.kotlin.gradle.dsl.JvmTarget.JVM_17 } }

dependencies {
    implementation(platform("androidx.compose:compose-bom:2025.12.01"))
    implementation("androidx.compose.foundation:foundation")
    implementation("androidx.compose.ui:ui")
    implementation("androidx.activity:activity-compose:1.12.2")
    // MIT license. Only for asking the free helper app for the one-time permission.
    implementation("dev.rikka.shizuku:api:13.1.5")
    implementation("dev.rikka.shizuku:provider:13.1.5")
    testImplementation("junit:junit:4.13.2")
    testImplementation("org.robolectric:robolectric:4.16")
    testImplementation("androidx.compose.ui:ui-test-junit4")
    androidTestImplementation(platform("androidx.compose:compose-bom:2025.12.01"))
    androidTestImplementation("androidx.test:runner:1.7.0")
    androidTestImplementation("androidx.test.ext:junit:1.3.0")
    androidTestImplementation("androidx.test:rules:1.7.0")
    androidTestImplementation("androidx.compose.ui:ui-test-junit4")
    debugImplementation("androidx.compose.ui:ui-test-manifest")
}

// The same curve code, built for this computer, so tests and pictures use the real thing.
val hostCurves = tasks.register<Exec>("hostCurves") {
    val out = layout.buildDirectory.file("host/libequalizer.so").get().asFile
    val dsp = rootDir.resolve("../../engine/dsp")
    val java = File(System.getProperty("java.home"), "include")
    inputs.dir(dsp.resolve("src")); inputs.dir(dsp.resolve("include")); inputs.file("src/main/cpp/bridge.cpp"); outputs.file(out)
    doFirst { out.parentFile.mkdirs() }
    commandLine(listOf(System.getenv("CXX") ?: "g++", "-std=c++23", "-O2", "-fPIC", "-shared", "-I$java", "-I$java/linux", "-I$dsp/include", "-I$dsp/src", "src/main/cpp/bridge.cpp") +
        dsp.resolve("src").listFiles()!!.filter { it.extension == "cpp" }.map { it.path } + listOf("-o", out.path))
}

tasks.withType<Test>().configureEach {
    dependsOn(hostCurves)
    systemProperty("java.library.path", layout.buildDirectory.dir("host").get().asFile.path)
    // Where to write the pictures, and an optional folder with app names to show in them.
    listOf("HEM_PICTURES", "HEM_DEMO").forEach { k -> System.getenv(k)?.let { environment(k, it) } }
    System.getenv("HEM_ROBOLECTRIC")?.let { systemProperty("robolectric.offline", "true"); systemProperty("robolectric.dependency.dir", it) }
    maxHeapSize = "2g"
}
