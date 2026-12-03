plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.kotlin.android)
    alias(libs.plugins.kotlin.compose)
    alias(libs.plugins.kotlin.serialization)
}

val productionUpdatePublicKeyRaw = providers.environmentVariable("HYDRO_UPDATE_PUBLIC_KEY_PRODUCTION")
    .orElse("")
    .get()
    .trim()
val productionUpdatePublicKey = productionUpdatePublicKeyRaw
    .replace("\\", "\\\\")
    .replace("\"", "\\\"")

val stagingUpdatePublicKey = providers.environmentVariable("HYDRO_UPDATE_PUBLIC_KEY_STAGING")
    .orElse("")
    .get()
    .replace("\\", "\\\\")
    .replace("\"", "\\\"")

val appVersionName = providers.environmentVariable("HYDRO_APP_VERSION_NAME")
    .orElse("0.5.20")
    .get()
val appVersionCode = providers.environmentVariable("HYDRO_APP_VERSION_CODE")
    .orElse("19")
    .get()
    .toInt()

val productionKeystorePath = providers.environmentVariable("HYDRO_ANDROID_KEYSTORE_FILE")
    .orElse("")
    .get()
val productionKeystorePassword = providers.environmentVariable("HYDRO_ANDROID_KEYSTORE_PASSWORD")
    .orElse("")
    .get()
val productionKeyAlias = providers.environmentVariable("HYDRO_ANDROID_KEY_ALIAS")
    .orElse("")
    .get()
val productionKeyPassword = providers.environmentVariable("HYDRO_ANDROID_KEY_PASSWORD")
    .orElse("")
    .get()
val productionSigningConfigured = listOf(
    productionKeystorePath,
    productionKeystorePassword,
    productionKeyAlias,
    productionKeyPassword,
).all(String::isNotBlank)

val releaseAssemblyRequested = gradle.startParameter.taskNames.any {
    it.endsWith("assembleRelease")
}
if (releaseAssemblyRequested &&
    (!productionSigningConfigured ||
        !productionUpdatePublicKeyRaw.matches(Regex("[A-Za-z0-9+/=]{64,256}")))
) {
    error("Production release requires update public key and Android signing inputs.")
}

android {
    namespace = "hydro.monitor"
    compileSdk = 35

    defaultConfig {
        applicationId = "hydro.monitor"
        minSdk = 33
        targetSdk = 35
        versionCode = appVersionCode
        versionName = appVersionName
        // The production public key is supplied by the release environment only.
        buildConfigField("String", "HYDRO_UPDATE_PUBLIC_KEY", "\"$productionUpdatePublicKey\"")
        testInstrumentationRunner = "androidx.test.runner.AndroidJUnitRunner"
    }

    signingConfigs {
        if (productionSigningConfigured) {
            create("production") {
                storeFile = file(productionKeystorePath)
                storePassword = productionKeystorePassword
                keyAlias = productionKeyAlias
                keyPassword = productionKeyPassword
            }
        }
    }

    buildTypes {
        create("staging") {
            initWith(getByName("debug"))
            applicationIdSuffix = ".staging"
            versionNameSuffix = "-staging"
            // The staging verifier is enabled only by an explicit environment value.
            // The private signing key never belongs in this repository or APK build inputs.
            buildConfigField("String", "HYDRO_UPDATE_PUBLIC_KEY", "\"$stagingUpdatePublicKey\"")
        }
        release {
            isMinifyEnabled = false
            if (productionSigningConfigured) {
                signingConfig = signingConfigs.getByName("production")
            }
            proguardFiles(
                getDefaultProguardFile("proguard-android-optimize.txt"),
                "proguard-rules.pro",
            )
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    buildFeatures {
        compose = true
        buildConfig = true
    }
}

kotlin {
    compilerOptions {
        jvmTarget.set(org.jetbrains.kotlin.gradle.dsl.JvmTarget.JVM_17)
    }
}

dependencies {
    implementation(platform(libs.androidx.compose.bom))
    implementation(libs.androidx.core.ktx)
    implementation(libs.androidx.lifecycle.runtime.ktx)
    implementation(libs.androidx.lifecycle.viewmodel.compose)
    implementation(libs.androidx.activity.compose)
    implementation(libs.androidx.compose.ui)
    implementation(libs.androidx.compose.ui.graphics)
    implementation(libs.androidx.compose.ui.tooling.preview)
    implementation(libs.androidx.compose.material3)
    implementation(libs.androidx.navigation.compose)
    implementation(libs.kotlinx.serialization.json)
    implementation(libs.kotlinx.coroutines.android)
    implementation(libs.paho.mqtt.client)
    implementation(libs.androidx.datastore.preferences)

    debugImplementation(libs.androidx.compose.ui.tooling)
    debugImplementation(libs.androidx.compose.ui.test.manifest)

    testImplementation(libs.junit)
    testImplementation(kotlin("test"))
    testImplementation(libs.androidx.datastore.preferences.core)

    androidTestImplementation(platform(libs.androidx.compose.bom))
    androidTestImplementation(libs.androidx.compose.ui.test.junit4)
}
