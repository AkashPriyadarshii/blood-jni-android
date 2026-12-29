plugins {
    id("com.android.library")
    id("org.jetbrains.kotlin.android")
    id("maven-publish")
}

android {
    namespace = "dev.akashpriyadarshi.bloodjni"
    compileSdk = 35

    defaultConfig {
        // Blood v0.0.26 supports android-arm64 (aarch64-unknown-linux-android28) only.
        // armeabi-v7a, x86_64, and x86 are not supported yet.
        minSdk = 28

        ndk {
            abiFilters += listOf("arm64-v8a")
        }

        externalNativeBuild {
            cmake {
                arguments += listOf("-DANDROID_STL=none")
            }
        }
    }

    externalNativeBuild {
        cmake {
            path = file("../jni/CMakeLists.txt")
            version = "3.22.1"
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    kotlinOptions {
        jvmTarget = "17"
    }

    packaging {
        jniLibs {
            useLegacyPackaging = false
        }
    }

    publishing {
        singleVariant("release") {
            withSourcesJar()
        }
    }
}

publishing {
    publications {
        register<MavenPublication>("release") {
            groupId = "dev.akashpriyadarshi"
            artifactId = "blood-jni-android"
            version = "0.1.0"

            afterEvaluate {
                from(components["release"])
            }

            pom {
                name.set("blood-jni-android")
                description.set(
                    "Reference Kotlin/Android JNI bridge (arm64-v8a only, API 28+) wrapping a Blood cdylib."
                )
                url.set("https://github.com/AkashPriyadarshii/blood-jni-android")

                licenses {
                    license {
                        name.set("MIT License")
                        url.set("https://opensource.org/licenses/MIT")
                    }
                }

                developers {
                    developer {
                        id.set("AkashPriyadarshii")
                        name.set("Akash Priyadarshi")
                    }
                }

                scm {
                    url.set("https://github.com/AkashPriyadarshii/blood-jni-android")
                    connection.set("scm:git:git://github.com/AkashPriyadarshii/blood-jni-android.git")
                    developerConnection.set(
                        "scm:git:ssh://git@github.com/AkashPriyadarshii/blood-jni-android.git"
                    )
                }
            }
        }
    }
}

// Note: Maven Central signing (GPG plugin) and javadocJar generation are
// intentionally deferred until the first verified release publish.
