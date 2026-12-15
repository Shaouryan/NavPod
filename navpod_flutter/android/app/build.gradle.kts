plugins { id("com.android.application"); id("org.jetbrains.kotlin.android"); id("dev.flutter.flutter-gradle-plugin") }
android {
  namespace = "com.navpod.app"
  compileSdk = 36
  ndkVersion = "27.1.12297006"
  defaultConfig { applicationId = "com.navpod.app"; minSdk = 23; targetSdk = 36; versionCode = 1; versionName = "1.0.0" }
  buildTypes { release { isDebuggable = false; isMinifyEnabled = true; isShrinkResources = true; proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"), "proguard-rules.pro") } }
  compileOptions { sourceCompatibility = JavaVersion.VERSION_17; targetCompatibility = JavaVersion.VERSION_17 }
}
kotlin { compilerOptions { jvmTarget = org.jetbrains.kotlin.gradle.dsl.JvmTarget.JVM_17 } }
flutter { source = "../.." }
