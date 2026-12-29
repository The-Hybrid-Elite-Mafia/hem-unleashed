pluginManagement { repositories { google(); mavenCentral(); gradlePluginPortal() } }
dependencyResolutionManagement { repositories { google(); mavenCentral() } }
rootProject.name = "hem-sound-test"
include(":app")
include(":tone")  // a stand-in music app, only for testing on an emulator
