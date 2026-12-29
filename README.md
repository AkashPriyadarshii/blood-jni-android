# blood-jni-android

Reference Kotlin/Android JNI bridge packaging a [Blood](https://github.com/anomalyco/blood) `cdylib` (`libblood_jni.so`) as a Gradle Android library module (`.aar` structure).

> **Platform constraint:** **`arm64-v8a` only (`aarch64-unknown-linux-android28`), `minSdk = 28`.**
> Blood `v0.0.26` does **not** support `armeabi-v7a`, `x86_64`, `x86`, or `--emit staticlib` on Android.

## Architecture

```text
Kotlin / Jetpack Compose app
  └── BloodBridge.kt  (System.loadLibrary("blood_jni"), System.loadLibrary("blood_jni_bridge"))
        └── libblood_jni_bridge.so  (thin C JNI shim, checks blood_last_trap_code(), 16 KB aligned)
              └── libblood_jni.so   (Blood v0.0.26 --target android-arm64 --emit cdylib)
```

### Why this layer exists (vs `tdlib-android` & `blood-native`)

| Approach | Layer | Best for |
|---|---|---|
| **`blood-jni-android` (this repo)** | Drop-in `.aar` library bridge (`arm64-v8a`, API 28+) | Adding Blood-compiled core logic to an existing Kotlin/Compose app, following the prebuilt-`.aar` pattern popularized by `tdlib-android` (with `arm64-v8a` only until upstream adds more ABIs) |
| **`pkg/jni` (Blood stdlib)** | Zero-C JNI bindings inside Blood `v0.0.26` | Pure-Blood Android libraries that want to avoid a C shim altogether |
| **`blood-native`** | Full mobile UI app framework (Expo Fabric / Plasma) | Building entire mobile apps in Blood rather than embedding a library inside a Kotlin app |

## Repository layout

| Path | Purpose |
|---|---|
| `blood/package.blood` | Blood package manifest (`blood_jni 0.1.0`) |
| `blood/src/lib.blood` | Pure `@export` C-ABI functions (`abi_version`, `saturating_add_i64`, `fnv1a_64`, `ascii_upper_count`) |
| `android/jni/blood_jni_bridge.c` | Minimal C JNI shim checking `blood_last_trap_code()` and null/bounds guards |
| `android/jni/CMakeLists.txt` | CMake build enforcing `arm64-v8a` and `-Wl,-z,max-page-size=16384` (Android 15/16) |
| `android/settings.gradle.kts` | Gradle settings including `:lib` |
| `android/lib/build.gradle.kts` | Android library module (`minSdk = 28`, `abiFilters += "arm64-v8a"`, Maven Central POM metadata) |
| `android/lib/src/main/kotlin/dev/akashpriyadarshi/bloodjni/BloodBridge.kt` | Kotlin wrapper object |
| `scripts/build-arm64.sh` | Cross-compile helper invoking `blood build` and checking `readelf` 16 KB alignment |
| `.github/workflows/ci.yml` | CI using `AkashPriyadarshii/setup-blood@v0.1.1` + runner Android NDK |

## Building locally

Prerequisites: Blood `v0.0.26` in `PATH`, Android NDK (`ANDROID_NDK_HOME` set), and Android SDK/Gradle for the `.aar` step.

```bash
# 1. Cross-compile Blood cdylib + generated C header for android-arm64
./scripts/build-arm64.sh

# Equivalent raw command:
# blood build blood_jni --release --target android-arm64 --emit cdylib --emit-header blood_jni.h -o libblood_jni.so

# 2. Assemble the arm64-v8a .aar (requires Android SDK + Gradle)
cd android && ./gradlew :lib:assembleRelease
```

### 16 KB ELF page alignment (Android 15/16)

- `android/jni/CMakeLists.txt` links `libblood_jni_bridge.so` with `-Wl,-z,max-page-size=16384`.
- `scripts/build-arm64.sh` inspects `libblood_jni.so` with `readelf -lW` and warns if any `LOAD` segment is not `0x4000` (16 KB) or `0x10000` aligned.
- `android/lib/build.gradle.kts` sets `packaging.jniLibs.useLegacyPackaging = false` so uncompressed page-aligned `.so` libraries load cleanly directly from the APK.

## Verification status

| Check | Status |
|---|---|
| Shell syntax (`bash -n scripts/build-arm64.sh`) | Verified in CI and local scaffold |
| Workflow lint (`actionlint .github/workflows/ci.yml`) | Verified in CI and local scaffold |
| Blood `android-arm64` cross-compile (`libblood_jni.so`) | Run in GitHub Actions CI (`setup-blood@v0.1.1`) |
| Gradle `.aar` build (`:lib:assembleRelease`) | Pending Android SDK/Gradle CI step |
| Real-device smoke test (`realme GT 7`, arm64-v8a, API 35+) | Planned (see roadmap) |

## `realme GT 7` verification roadmap

1. Build `libblood_jni.so` via CI artifact and verify `readelf -lW` reports `0x4000` LOAD alignment on both `.so` files.
2. Package `blood-jni-android-0.1.0.aar` in a minimal Compose sample app targeting `arm64-v8a`, `minSdk 28`.
3. Install on **realme GT 7** via `adb`, call all four `BloodBridge` entry points, and assert deterministic results (including empty byte arrays and `Long.MAX_VALUE` saturation).
4. Record `logcat` cold-start load trace confirming zero linker warnings on Android 15/16 16 KB page-size runtime.
5. Publish release `.aar` to Maven Central once upstream `blood` CLI and device test pass green.

## License

[MIT](LICENSE)
