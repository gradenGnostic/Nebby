plugins { id("com.android.application") }
android {
    namespace = "org.nebby.android"
    compileSdk = 34
    defaultConfig {
        applicationId = "org.nebby.android"
        minSdk = 29
        targetSdk = 34
        versionCode = 1
        versionName = "0.1-dev"
        ndk { abiFilters += "arm64-v8a" }
    }
    compileOptions { sourceCompatibility = JavaVersion.VERSION_17; targetCompatibility = JavaVersion.VERSION_17 }
    sourceSets.getByName("main") {
        jniLibs.srcDir("../build/stage")
        java.srcDir(providers.gradleProperty("nebbySdlSource").map { "$it/android-project/app/src/main/java" }.getOrElse("../build/renderer/_deps/sdl2-src/android-project/app/src/main/java"))
    }
    packaging { jniLibs.useLegacyPackaging = true }
}
val verifyNativeStage = tasks.register("verifyNativeStage") {
    doLast {
        for (name in listOf("SDL2", "c++_shared", "moon_triaevum_frontend_native", "ctr_native_filesystem", "nebby_android_runtime")) {
            val library = file("../build/stage/arm64-v8a/lib$name.so")
            check(library.isFile) { "Missing $library; run bash scripts/build-android.sh" }
            val header = ByteArray(20)
            library.inputStream().use { check(it.read(header) == header.size) }
            check(header[0] == 0x7f.toByte() && header[1] == 'E'.code.toByte() && header[4] == 2.toByte() && header[18] == 0xb7.toByte() && header[19] == 0.toByte()) {
                "Not an ARM64 ELF library: $library"
            }
        }
    }
}
tasks.matching { it.name.startsWith("merge") && it.name.endsWith("NativeLibs") }.configureEach { dependsOn(verifyNativeStage) }
