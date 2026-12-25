/* build.gradle.kts — Makes the Android app out of the interface (../web), the engine
 * (../engine) and the networks of the desktop (../../data/models, and ../models.py).
 *
 * rules:   The version comes from the workflow: -PappVersion=0.1.0 -PappCode=1
 *          Without the four values of a real key, the test key beside this file signs.
 *          Android only updates an app that was signed with the same key.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android app | created
 */
plugins { id("com.android.application") }

val made = layout.buildDirectory.dir("made")
val gather = tasks.register<Exec>("gather") {
    inputs.dir("../web"); inputs.files("../NOTES.md", "../NOTES-ro.md"); inputs.dir("../engine").withPropertyName("engine"); inputs.files("../../app/operations/gimpphotolook.h", "../../app/operations/gimpportrait.h", "../../app/core/gimpfaceeffects.c", "../../app/core/gimpfaceeffects.h", "../../app/core/gimpimage-faces.c", "../../app/core/gimpinpaint.c", "../../app/core/gimpinpaint.h", "../../app/core/gimpfilldetail.h")
    outputs.dir(made)
    commandLine("sh", "../gather.sh", made.get().dir("app").asFile.path)
}
val models = tasks.register<Copy>("models") {
    from("../../data/models") { include("object-*.onnx", "face-*.onnx", "LICENSE.*") }
    /* made by models.py, and the engine does its work if it is not there */
    from("../models") { include("fill.onnx") }
    into(layout.buildDirectory.dir("models/models"))
}

android {
    namespace = "io.github.laur23212.gimpcraft"
    compileSdk = 36
    defaultConfig {
        applicationId = "io.github.laur23212.gimpcraft"
        minSdk = 26
        targetSdk = 36
        versionCode = (findProperty("appCode") as String? ?: "1").toInt()
        versionName = findProperty("appVersion") as String? ?: "0.1.0"
        testInstrumentationRunner = "androidx.test.runner.AndroidJUnitRunner"
        ndk { abiFilters += (findProperty("abis") as String? ?: "arm64-v8a").split(",") }
    }
    signingConfigs {
        create("own") {
            val file = System.getenv("ANDROID_KEY_FILE")
            storeFile = file(file ?: "test.keystore")
            storePassword = System.getenv("ANDROID_KEY_STORE_PASSWORD") ?: "gimpcraft"
            keyAlias = System.getenv("ANDROID_KEY_ALIAS") ?: "test"
            keyPassword = System.getenv("ANDROID_KEY_PASSWORD") ?: "gimpcraft"
        }
    }
    buildTypes {
        debug { signingConfig = signingConfigs.getByName("own") }
        release { signingConfig = signingConfigs.getByName("own"); isMinifyEnabled = false }
    }
    compileOptions { sourceCompatibility = JavaVersion.VERSION_17; targetCompatibility = JavaVersion.VERSION_17 }
    sourceSets["main"].assets.srcDirs(made, layout.buildDirectory.dir("models"))
    sourceSets["androidTest"].assets.srcDir("../../app/tests/files")
    /* read in place, without unpacking 90 MB first */
    androidResources { noCompress += "onnx" }
    packaging { jniLibs { useLegacyPackaging = true } }
    lint { abortOnError = true; disable += listOf("SetJavaScriptEnabled", "OldTargetApi", "GradleDependency", "AndroidGradlePluginVersion") }
}
tasks.named("preBuild") { dependsOn(gather, models) }

dependencies {
    implementation("androidx.webkit:webkit:1.14.0")
    implementation("androidx.core:core:1.16.0")
    implementation("com.microsoft.onnxruntime:onnxruntime-android:1.22.0")
    androidTestImplementation("androidx.test:runner:1.6.2")
    androidTestImplementation("androidx.test:rules:1.6.1")
    androidTestImplementation("androidx.test.ext:junit:1.2.1")
}
