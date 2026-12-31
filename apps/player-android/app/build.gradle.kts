plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
    id("org.jetbrains.kotlin.plugin.compose")
}

// The outside parts, made by engine/playback/deps/{build,sqlite,equalizer}.sh, one folder per kind of phone.
val deps: String = System.getenv("HEM_DEPS_DIR") ?: rootDir.resolve("../../engine/playback/.deps").canonicalPath
val abis = mapOf("arm64-v8a" to "android-arm64", "armeabi-v7a" to "android-arm", "x86_64" to "android-x86_64")
    .filterKeys { a -> System.getenv("HEM_ABIS")?.split(",")?.contains(a) ?: true }

val sharedParts = tasks.register<Sync>("sharedParts") {
    abis.forEach { (abi, folder) -> from("$deps/$folder/lib") { include("*.so"); into(abi) } }
    into(layout.buildDirectory.dir("sharedParts"))
}
// The owner's visuals, packed inside the app.
val show = tasks.register<Sync>("show") {
    from(rootDir.resolve("../../engine/visualizer/show")) { include("looks/*.frag", "thumbs/*.jpg", "*.json"); into("visuals") }
    into(layout.buildDirectory.dir("show"))
}
tasks.named("preBuild") { dependsOn(sharedParts, show) }

val draws = System.getenv("HEM_ROBOLECTRIC") != null
android {
    namespace = "com.hybridelitemafia.unleashed.player"
    compileSdk = 36
    buildToolsVersion = "36.0.0"
    defaultConfig {
        applicationId = "com.hybridelitemafia.unleashed.player"
        minSdk = 26
        targetSdk = 36
        versionCode = 1
        versionName = "0.1"
        testInstrumentationRunner = "androidx.test.runner.AndroidJUnitRunner"
        externalNativeBuild { cmake { arguments("-DHEM_DEPS_ALL=$deps", "-DANDROID_STL=c++_static", "-DCMAKE_BUILD_TYPE=Release"); targets("hemplayer") } }
        ndk { abiFilters += abis.keys }
    }
    // For timing only: built like a finished app, but signed with the throwaway test key. Never for people.
    // A finished app leaves out the code and pictures nothing uses, and starts faster for it. What the engine calls by name is marked @Keep.
    buildTypes { getByName("release") { isMinifyEnabled = true; isShrinkResources = true; proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt")) } }
    buildTypes { create("measure") { initWith(getByName("release")); signingConfig = signingConfigs.getByName("debug"); matchingFallbacks += "release" } }
    // For the owner to try on a real phone. Has its own name and place, so the finished app can go beside it later. Signed with a throwaway key, never for release.
    buildTypes { create("tryout") { initWith(getByName("measure")); applicationIdSuffix = ".tryout"; versionNameSuffix = " test, copy 13"; matchingFallbacks += "release" } }
    ndkVersion = "29.0.14206865"
    System.getenv("ANDROID_NDK_HOME")?.let { ndkPath = it }
    externalNativeBuild { cmake { path = file("src/main/cpp/CMakeLists.txt"); version = "3.22.1+" } }
    buildFeatures { compose = true; buildConfig = true }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
    testOptions { unitTests { isIncludeAndroidResources = true } }
    sourceSets["main"].assets.srcDir(layout.buildDirectory.dir("show"))
    sourceSets["main"].jniLibs.srcDir(layout.buildDirectory.dir("sharedParts"))
    lint { abortOnError = true }
    packaging { dex { useLegacyPackaging = false } } // our code lies in the app file unpacked, so the phone can read it in place
}

kotlin { compilerOptions { jvmTarget = org.jetbrains.kotlin.gradle.dsl.JvmTarget.JVM_17 } }

dependencies {
    implementation(platform("androidx.compose:compose-bom:2025.12.01"))
    implementation("androidx.compose.foundation:foundation")
    implementation("androidx.compose.ui:ui")
    implementation("androidx.activity:activity-compose:1.12.2")
    testImplementation("junit:junit:4.13.2")
    // Only for drawing the screens on a computer. Big, so machines that do not draw leave it out.
    if (draws) {
        testImplementation("org.robolectric:robolectric:4.16")
        testImplementation("androidx.compose.ui:ui-test-junit4")
    }
    androidTestImplementation(platform("androidx.compose:compose-bom:2025.12.01"))
    androidTestImplementation("androidx.test:runner:1.7.0")
    androidTestImplementation("androidx.test.ext:junit:1.3.0")
    androidTestImplementation("androidx.test:rules:1.7.0")
    androidTestImplementation("androidx.test.espresso:espresso-core:3.7.0") // the older one that comes along does not know Android 17
    androidTestImplementation("androidx.compose.ui:ui-test-junit4")
    androidTestImplementation("org.jetbrains.kotlinx:kotlinx-coroutines-test:1.9.0")
    debugImplementation("androidx.compose.ui:ui-test-manifest")
}

tasks.withType<Test>().configureEach {
    // Where to write the pictures, and an optional folder with songs and covers to show in them.
    listOf("HEM_PICTURES", "HEM_DEMO").forEach { k -> System.getenv(k)?.let { environment(k, it) } }
    // A folder with the Android test files already in it, for computers that can not download them.
    System.getenv("HEM_ROBOLECTRIC")?.let { systemProperty("robolectric.offline", "true"); systemProperty("robolectric.dependency.dir", it) }
    maxHeapSize = "2g"
}

// Without the drawing parts, the file that draws is left out too.
if (!draws) tasks.withType<org.jetbrains.kotlin.gradle.tasks.KotlinCompile>().matching { it.name.endsWith("UnitTestKotlin") }.configureEach { exclude("**/Pictures.kt", "**/EqSizesTest.kt") }
