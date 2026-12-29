<div align="center">

# blood-jni-android

**Minimal Kotlin/Android JNI bridge packaging a [Blood](https://github.com/anomalyco/blood) `cdylib` (`libblood_jni.so`) as a Gradle Android library module (`.aar` layout).**

![Blood 0.0.26](https://img.shields.io/badge/Blood-0.0.26-8B0000?style=flat-square)
![Android arm64-v8a](https://img.shields.io/badge/Android-arm64--v8a%20(API%2028%2B)-3DDC84?style=flat-square)
![16 KB ELF](https://img.shields.io/badge/ELF%20LOAD-%E2%89%A5%2016%20KB-0969DA?style=flat-square)
![Benchmarks: TBD](https://img.shields.io/badge/Benchmarks-TBD%20(realme%20GT%207)-6E7781?style=flat-square)
![License: MIT](https://img.shields.io/badge/License-MIT-blue?style=flat-square)

</div>

> **Pre-alpha & platform constraint:** **`arm64-v8a` only (`aarch64-unknown-linux-android28`), `minSdk = 28`.**
> Blood `v0.0.26` does **not** support `armeabi-v7a`, `x86_64`, `x86`, or `--emit staticlib` on Android.
> Emulators running `x86_64` system images are **not** supported by this library.
>
> **Verified locally (Linux `aarch64` host ABI):** `blood check` (`ok`), `blood lint` (`0` findings), `libblood_jni.so` (`0x10000` / 64 KB `LOAD` alignment), CMake `libblood_jni_bridge.so` (`0x4000` / 16 KB `LOAD`, bare `DT_NEEDED: [libblood_jni.so]`), and live C ABI smoke test (`ver=1`, `fnv1a`, `upper`, `trap=9` → reset `0`). Android NDK cross-compile runs in CI; Gradle `.aar` and `realme GT 7` testing pending.

> **Non-affiliation:** Independent community reference project. Not affiliated with or endorsed by the Blood team (`anomalyco/blood`), Google/Android, or Realme.

---

## Architecture

```text
Kotlin / Jetpack Compose app
  └── BloodBridge.kt  (System.loadLibrary("blood_jni"), System.loadLibrary("blood_jni_bridge"))
        └── libblood_jni_bridge.so  (thin C JNI shim, checks blood_last_trap_code(), 16 KB aligned)
              └── libblood_jni.so   (Blood v0.0.26 --target android-arm64 --emit cdylib)
```

### Why this layer exists (vs `pkg/jni` & `blood-native`)

| Approach | Layer | Best for |
|---|---|---|
| **`blood-jni-android` (this repo)** | Drop-in `.aar` library bridge (`arm64-v8a`, API 28+) | Adding Blood-compiled core logic to an existing Kotlin/Compose app, following the prebuilt-`.aar` pattern popularized by `tdlib-android` |
| **`pkg/jni` (Blood stdlib)** | Zero-C JNI bindings inside Blood `v0.0.26` | Pure-Blood Android libraries that want to avoid a C shim altogether |
| **`blood-native`** | Full mobile UI app framework (Expo Fabric / Plasma) | Building entire mobile apps directly in Blood |

## Repository layout

| Path | Purpose |
|---|---|
| `blood/package.blood` | Blood `v0.0.26` package manifest (`Package { name: "blood_jni" ffi: Ffi { symbols: ["blood_jni_*"] } }`) |
| `blood/src/lib.blood` | Iterative `@export("blood_jni_...")` C-ABI functions (`abi_version`, `saturating_add_i64`, `fnv1a_64`, `ascii_upper_count`) |
| `android/jni/blood_jni_bridge.c` | Minimal C JNI shim checking `blood_last_trap_code()` and null/bounds guards |
| `android/jni/CMakeLists.txt` | CMake build enforcing `arm64-v8a`, `IMPORTED_NO_SONAME` fallback, and `-Wl,-z,max-page-size=16384` |
| `android/build.gradle.kts` | Root Gradle build pinning AGP `8.5.2` and Kotlin `2.0.21` (`apply false`) |
| `android/settings.gradle.kts` | Gradle settings (`pluginManagement` + `:lib` module) |
| `android/lib/build.gradle.kts` | Android library module (`minSdk = 28`, `abiFilters += "arm64-v8a"`, Maven Central POM metadata) |
| `android/lib/src/main/kotlin/dev/akashpriyadarshi/bloodjni/BloodBridge.kt` | Kotlin wrapper object |
| `scripts/build-arm64.sh` | Cross-compile helper invoking `blood build` with a hard `readelf` 16 KB alignment gate |
| `.github/workflows/ci.yml` | SHA-pinned CI using `AkashPriyadarshii/setup-blood` (`0.0.26`) + Android NDK CMake build + `readelf` gate |

## Building locally

Prerequisites: Blood `v0.0.26` in `PATH`, `readelf` (binutils), Android NDK (`ANDROID_NDK_HOME` set), and Android SDK/Gradle for the `.aar` step.

```bash
# 1. Cross-compile Blood cdylib + generated C header for android-arm64
./scripts/build-arm64.sh

# Equivalent raw command:
# blood build blood_jni --release --target android-arm64 --emit cdylib --emit-header blood_jni.h -o libblood_jni.so

# 2. Build the C JNI shim with Android NDK CMake (optional standalone check)
cmake -S android/jni -B build/jni-arm64 \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a \
  -DANDROID_PLATFORM=android-28 \
  -DANDROID_STL=none \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build/jni-arm64 --config Release

# 3. Assemble the arm64-v8a .aar (requires Android SDK + Gradle installed)
cd android && gradle :lib:assembleRelease
```

> **Gradle wrapper note:** The `gradlew` / `gradle-wrapper.jar` binary is **not** committed in this pre-alpha scaffold. Use a local Gradle installation (`gradle wrapper` to generate one) or `gradle/actions/setup-gradle` in CI when wiring the `.aar` publish job.

### 16 KB ELF page alignment (Android 15/16)

- `android/jni/CMakeLists.txt` links `libblood_jni_bridge.so` with `-Wl,-z,max-page-size=16384`.
- `scripts/build-arm64.sh` exports `LDFLAGS="-Wl,-z,max-page-size=16384"` (NDK r28+ defaults to 16 KB alignment) and enforces a **hard `readelf -lW` gate**: it fails non-zero if there are zero `LOAD` segments or any `LOAD` segment alignment is `< 16384` bytes (`0x4000`, `0x10000`, `0x20000`, etc. pass).
- `android/lib/build.gradle.kts` sets `packaging.jniLibs.useLegacyPackaging = false` so uncompressed page-aligned `.so` libraries load directly from the APK.

## Verification status

| Check | Status |
|---|---|
| Shell syntax (`bash -n scripts/build-arm64.sh`) | Verified locally |
| Workflow lint (`actionlint .github/workflows/ci.yml`) | Verified locally |
| `readelf -lW` awk hard gate (empty / `0x1000` fail; `0x4000` / `0x20000` pass) | Verified locally |
| `blood_jni_bridge.c` C syntax (`clang -fsyntax-only -Wall -Wextra -Werror` w/ stub headers) | Verified locally |
| Blood `android-arm64` cross-compile (`libblood_jni.so`) | **CI configured (not yet pushed/run)** |
| Android NDK CMake build (`libblood_jni_bridge.so`) | **CI configured (not yet pushed/run)** |
| Gradle `.aar` build (`:lib:assembleRelease`) | Not yet configured in CI |
| Benchmarks & real-device smoke test (`realme GT 7`, arm64-v8a, API 35+) | **TBD (not yet measured)** |

## `realme GT 7` verification roadmap

1. Push and run CI to build `libblood_jni.so` + `libblood_jni_bridge.so` and verify `blood_last_trap_code()` appears in `blood_jni.h`.
2. Confirm `readelf -d` (`SONAME`) and `readelf -lW` (`>= 0x4000`) pass on both `.so` artifacts.
3. Package `blood-jni-android-0.1.0.aar` in a minimal Compose sample app targeting `arm64-v8a`, `minSdk 28`.
4. Install on **realme GT 7** via `adb`, call all four `BloodBridge` entry points, and assert deterministic results (including empty byte arrays and `Long.MAX_VALUE` saturation).
5. Capture `logcat` cold-start load trace and publish real benchmark numbers (zero fabricated numbers).
6. Add GPG signing + `javadocJar` and publish to Maven Central once upstream `blood` CLI and device tests are green.

## Suggested GitHub topics

`blood-lang` · `android` · `jni` · `arm64-v8a` · `kotlin` · `cmake` · `ndk` · `16kb-page-size` · `android-library` · `aar`

## Contributing & governance

- [CONTRIBUTING.md](CONTRIBUTING.md)
- [SECURITY.md](SECURITY.md)
- [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md)
- [NOTICE.md](NOTICE.md)
- [CHANGELOG.md](CHANGELOG.md)

## License

[MIT](LICENSE)
