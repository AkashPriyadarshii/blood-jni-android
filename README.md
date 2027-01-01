<div align="center">

# blood-jni-android

**Minimal Kotlin/Android JNI bridge packaging a [Blood](https://github.com/anomalyco/blood) `cdylib` (`libblood_jni.so`) as a Gradle Android library module (`.aar` layout).**

<p>
  <a href="https://github.com/AkashPriyadarshii/blood-jni-android/actions/workflows/ci.yml"><img alt="CI" src="https://github.com/AkashPriyadarshii/blood-jni-android/actions/workflows/ci.yml/badge.svg" /></a>
  <a href="https://awesome-blood.pages.dev/projects/AkashPriyadarshii/blood-jni-android"><img alt="Awesome Blood Verified" src="https://awesome-blood.pages.dev/badges/AkashPriyadarshii/blood-jni-android.svg" /></a>
  <a href="https://github.com/AkashPriyadarshii/blood-jni-android/releases"><img alt="Release" src="https://img.shields.io/github/v/release/AkashPriyadarshii/blood-jni-android?include_prereleases&style=flat-square" /></a>
  <a href="https://github.com/AkashPriyadarshii/blood-jni-android/releases"><img alt="GitHub Downloads" src="https://img.shields.io/github/downloads/AkashPriyadarshii/blood-jni-android/total?style=flat-square" /></a>
  <a href="https://github.com/AkashPriyadarshii/blood-jni-android/stargazers"><img alt="Stars" src="https://img.shields.io/github/stars/AkashPriyadarshii/blood-jni-android?style=flat-square&label=stars" /></a>
  <br />
  <img alt="Blood 0.0.30" src="https://img.shields.io/badge/Blood-0.0.30-8B0000?style=flat-square" />
  <img alt="Android arm64-v8a" src="https://img.shields.io/badge/Android-arm64--v8a%20(API%2028%2B)-3DDC84?style=flat-square" />
  <img alt="16 KB ELF" src="https://img.shields.io/badge/ELF%20LOAD-%E2%89%A5%2016%20KB-0969DA?style=flat-square" />
  <a href="LICENSE"><img alt="License: MIT" src="https://img.shields.io/badge/License-MIT-blue?style=flat-square" /></a>
</p>

[Architecture](#architecture) · [Artifacts](#prebuilt-release-artifacts) · [Build](#building-locally) · [Benchmarks](#host-c-abi-benchmarks-linux-aarch64) · [Automation](#automation) · [Limits](#limits-and-non-goals) · [Ecosystem](#ecosystem)

</div>

> [!WARNING]
> **Pre-alpha & platform constraint:** **`arm64-v8a` only (`aarch64-unknown-linux-android28`), `minSdk = 28`.**
> Blood `v0.0.30` does **not** support `armeabi-v7a`, `x86_64`, `x86`, or `--emit staticlib` on Android.
> Emulators running `x86_64` system images are **not** supported by this library.
>
> **Verified in CI & locally:** `ci.yml` builds both `libblood_jni.so` and `libblood_jni_bridge.so` on NDK `android-arm64` and passes the bare `DT_NEEDED: [libblood_jni.so]` and power-of-2 16 KB ELF `LOAD` alignment gates. Local Linux `aarch64` host ABI smoke test (`ver=1`, `fnv1a`, `upper`, `trap=9` → reset `0`) and host C-ABI benchmarks passed. Gradle `.aar` and `realme GT 7` testing pending.

> [!NOTE]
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
| **`pkg/jni` (Blood stdlib)** | Zero-C JNI bindings inside Blood `v0.0.30` | Pure-Blood Android libraries that want to avoid a C shim altogether |
| **`blood-native`** | Full mobile UI app framework (Expo Fabric / Plasma) | Building entire mobile apps directly in Blood |

## Repository layout

| Path | Purpose |
|---|---|
| `blood/package.blood` | Blood `v0.0.30` package manifest (`Package { name: "blood_jni" ffi: Ffi { symbols: ["blood_jni_*"] } }`) |
| `blood/src/lib.blood` | Iterative `@export("blood_jni_...")` C-ABI functions (`abi_version`, `saturating_add_i64`, `fnv1a_64`, `ascii_upper_count`) |
| `android/jni/blood_jni_bridge.c` | Minimal C JNI shim checking `blood_last_trap_code()` and null/bounds guards |
| `android/jni/CMakeLists.txt` | CMake build enforcing `arm64-v8a`, `IMPORTED_NO_SONAME` fallback, and `-Wl,-z,max-page-size=16384` |
| `android/build.gradle.kts` | Root Gradle build pinning AGP `8.5.2` and Kotlin `2.0.21` (`apply false`) |
| `android/settings.gradle.kts` | Gradle settings (`pluginManagement` + `:lib` module) |
| `android/lib/build.gradle.kts` | Android library module (`minSdk = 28`, `abiFilters += "arm64-v8a"`, Maven Central POM metadata) |
| `android/lib/src/main/kotlin/dev/akashpriyadarshi/bloodjni/BloodBridge.kt` | Kotlin wrapper object |
| `scripts/build-arm64.sh` | Cross-compile helper invoking `blood build` with a hard `readelf` 16 KB alignment gate |
| `bench/bench_abi.c` | Reproducible Linux `aarch64` host C-ABI benchmark harness comparing `libblood_jni.so` vs C `-O2` |
| `bench/results-aarch64.json` | Raw 3-pass median host C-ABI benchmark JSON (excludes JNI and Android device overhead) |
| `.github/workflows/ci.yml` | SHA-pinned CI using `AkashPriyadarshii/setup-blood` (`0.0.26`) + Android NDK CMake build + `readelf` gate |

## Prebuilt Release Artifacts

Every tagged `v*.*.*` release builds and attaches verified `arm64-v8a` binaries via [`.github/workflows/release.yml`](.github/workflows/release.yml):

- `libblood_jni.so` (Blood `v0.0.30` `android-arm64` `cdylib`, `>= 16 KB` ELF `LOAD` alignment)
- `libblood_jni_bridge.so` (NDK C JNI shim, bare `DT_NEEDED: [libblood_jni.so]`, `>= 16 KB` ELF `LOAD` alignment)
- `blood_jni.h` (generated C header exposing `blood_last_trap_code()`)
- `SHA256SUMS.txt`

Download from [GitHub Releases](https://github.com/AkashPriyadarshii/blood-jni-android/releases). Maven Central publishing (`dev.akashpriyadarshi:blood-jni-android`) is **not live yet**: GPG signing, `javadocJar`, and `realme GT 7` verification are required before publishing the `.aar`.

## Building locally

Prerequisites: Blood `v0.0.30` in `PATH`, `readelf` (binutils), Android NDK (`ANDROID_NDK_HOME` set), and Android SDK/Gradle for the `.aar` step.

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

## Host C-ABI Benchmarks (Linux `aarch64`)

> **Scope caveat:** These numbers measure the **Linux `aarch64` host C-ABI only** (`libblood_jni.so` vs local C `-O2`). They do **not** include JNI crossing overhead (`GetByteArrayElements` / `ReleaseByteArrayElements`, `blood_last_trap_code()`) or `realme GT 7` Android runtime numbers (**TBD**).

Measured on `2026-12-29` (`aarch64`, kernel `6.1.172-android14-11-o-gf87ad508a2ff`), `blood 0.0.26 (#be87d287, store vintage #33f2e756)` (`BLOOD_JOBS=1 BLOOD_CPU=generic`, `libblood_jni.so` = `82,608` bytes), `clang version 23.1.7` (`-O2 -Wall -Wextra -Werror`), warmup + median of 3 passes via `clock_gettime(CLOCK_MONOTONIC)`. Both implementations matched checksums on empty, 1 KB, 64 KB, and 64 scalar pairs with `blood_last_trap_code() == 0`. Raw per-pass data: [`bench/results-aarch64.json`](bench/results-aarch64.json).

| Benchmark | Blood `ns/op` | C `-O2` `ns/op` | Blood `MB/s` | C `-O2` `MB/s` | Ratio (`Blood / C`) |
|---|---:|---:|---:|---:|---:|
| `fnv1a_64` (1 KB) | `1733.476` | `1464.801` | `590.72` | `699.07` | `1.183x` |
| `fnv1a_64` (64 KB) | `114766.923` | `100453.807` | `571.04` | `652.40` | `1.142x` |
| `ascii_upper_count` (1 KB) | `760.748` | `557.128` | `1346.04` | `1838.00` | `1.365x` |
| `ascii_upper_count` (64 KB) | `48201.692` | `35735.961` | `1359.62` | `1833.89` | `1.349x` |
| `saturating_add_i64` (scalar) | `18.051` | `1.588` | n/a | n/a | `11.370x` |

Notes:
- Throughput uses SI megabytes per second (`10^6 bytes/s`). Ratio `< 1.0x` would be faster for Blood; `> 1.0x` is slower than C `-O2`.
- `c_ref_*` functions are local `static __attribute__((noinline))` C `-O2` functions; `blood_jni_*` cross the `libblood_jni.so` shared-library boundary, so the `saturating_add_i64` scalar row (`+16.5 ns` delta) reflects Blood's cdylib entry and trap-record overhead. The byte-loop benchmarks amortize that fixed per-call cost.

Reproduce:

```bash
mkdir -p /tmp/blood-jni-bench
(cd blood && BLOOD_JOBS=1 BLOOD_CPU=generic blood build blood_jni \
  --release --emit cdylib --emit-header /tmp/blood-jni-bench/blood_jni.h \
  -o /tmp/blood-jni-bench/libblood_jni.so)
clang -O2 -Wall -Wextra -Werror \
  -I/tmp/blood-jni-bench -L/tmp/blood-jni-bench \
  -l:libblood_jni.so -Wl,-rpath,/tmp/blood-jni-bench \
  bench/bench_abi.c -o /tmp/blood-jni-bench/bench_abi
/tmp/blood-jni-bench/bench_abi
```

## Verification status

| Check | Status |
|---|---|
| Shell syntax (`bash -n scripts/build-arm64.sh`) | Verified locally |
| Workflow lint (`actionlint .github/workflows/ci.yml`) | Verified locally |
| `readelf -lW` awk hard gate (empty / `0x1000` fail; `0x4000` / `0x20000` pass) | Verified locally |
| `blood_jni_bridge.c` C syntax (`clang -fsyntax-only -Wall -Wextra -Werror` w/ stub headers) | Verified locally |
| Blood `android-arm64` cross-compile (`libblood_jni.so`) | **Verified in CI** (`ci.yml`) |
| Android NDK CMake build (`libblood_jni_bridge.so`) | **Verified in CI** (`ci.yml`) |
| Automated release artifacts (`libblood_jni.so`, `libblood_jni_bridge.so`, `blood_jni.h`, `SHA256SUMS.txt`) | **Configured** (`release.yml`, not yet pushed/run) |
| Gradle `.aar` build (`:lib:assembleRelease`) | Not yet configured in CI |
| Host C-ABI benchmarks (Linux `aarch64`, `libblood_jni.so` vs C `-O2`, no JNI) | Verified locally ([`bench/results-aarch64.json`](bench/results-aarch64.json)) |
| Android JNI benchmarks & real-device smoke test (`realme GT 7`, arm64-v8a, API 35+) | **TBD (not yet measured)** |

## `realme GT 7` verification roadmap

1. Push and run CI to build `libblood_jni.so` + `libblood_jni_bridge.so` and verify `blood_last_trap_code()` appears in `blood_jni.h`.
2. Confirm `readelf -d` (`SONAME`) and `readelf -lW` (`>= 0x4000`) pass on both `.so` artifacts.
3. Package `blood-jni-android-0.1.0.aar` in a minimal Compose sample app targeting `arm64-v8a`, `minSdk 28`.
4. Install on **realme GT 7** via `adb`, call all four `BloodBridge` entry points, and assert deterministic results (including empty byte arrays and `Long.MAX_VALUE` saturation).
5. Capture `logcat` cold-start load trace and publish real benchmark numbers (zero fabricated numbers).
6. Add GPG signing + `javadocJar` and publish to Maven Central once upstream `blood` CLI and device tests are green.

## Suggested GitHub topics

`blood-lang` · `android` · `jni` · `arm64-v8a` · `kotlin` · `cmake` · `ndk` · `16kb-page-size` · `android-library` · `aar`

## Automation

- **Upstream Blood tracker ([`watch-blood.yml`](.github/workflows/watch-blood.yml)):** runs daily (`03:41 UTC`). On a new `anomalyco/blood` release, it cross-compiles `libblood_jni.so`, builds `libblood_jni_bridge.so` with NDK CMake, and runs the bare `DT_NEEDED` + power-of-2 16 KB ELF gate. On pass, it updates [`TESTED_BLOOD_VERSION`](TESTED_BLOOD_VERSION), this badge, and `setup-blood` pins, and closes any prior failure issue for that tag. On fail, it keeps the pin and opens/updates one deduped issue.
- **Artifact releases ([`release.yml`](.github/workflows/release.yml)):** pushing a `v*.*.*` tag (or dispatching `workflow_dispatch`) attaches `libblood_jni.so`, `libblood_jni_bridge.so`, `blood_jni.h`, and `SHA256SUMS.txt`.
- **Dependency updates ([`dependabot.yml`](.github/dependabot.yml)):** weekly PRs for pinned GitHub Actions and Gradle.

## Limits and Non-Goals

- **`arm64-v8a` only (API 28+):** no `armeabi-v7a`, `x86_64`, `x86`, or `--emit staticlib`.
- **No Maven Central AAR yet:** GPG signing, `javadocJar`, Gradle wrapper, and `realme GT 7` verification are pending.
- **Host benchmarks exclude JNI:** real Android JNI crossing overhead is still TBD.

## Ecosystem

- [`awesome-blood`](https://github.com/AkashPriyadarshii/awesome-blood): live `blood check` CI compatibility matrix and SVG badges ([site](https://awesome-blood.pages.dev/))
- [`setup-blood`](https://github.com/AkashPriyadarshii/setup-blood): 4-OS SHA-256-verified Blood GitHub Action ([Marketplace](https://github.com/marketplace/actions/setup-blood-verified))
- [`blood-croniter`](https://github.com/AkashPriyadarshii/blood-croniter): cron expression engine in Blood (`9.4 KB` WASM, `17.07x` faster than Python `croniter`)
- [`blood-rrule`](https://github.com/AkashPriyadarshii/blood-rrule): zero-dependency RFC 5545 `RRULE` engine in Blood (`23 KB` WASM)
- [`tdlib-android`](https://github.com/AkashPriyadarshii/tdlib-android): precompiled TDLib AARs for Android (4 ABIs, Maven Central)

## Contributing & governance

- [CONTRIBUTING.md](CONTRIBUTING.md)
- [SECURITY.md](SECURITY.md)
- [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md)
- [NOTICE.md](NOTICE.md)
- [CHANGELOG.md](CHANGELOG.md)

## Star History

<a href="https://star-history.com/#AkashPriyadarshii/blood-jni-android&Date">
  <img src="https://api.star-history.com/svg?repos=AkashPriyadarshii/blood-jni-android&type=Date" alt="Star History Chart" width="100%" />
</a>

## Author & Support

**Akash Priyadarshi**, Patna, Bihar, India · [Portfolio](https://akashpriyadarshi.is-a.dev) · [GitHub](https://github.com/AkashPriyadarshii) · [LinkedIn](https://linkedin.com/in/akashpriyadarshii) · [X](https://x.com/AkashPdarshii)

<p>
  <a href="https://github.com/sponsors/AkashPriyadarshii"><img alt="GitHub Sponsors" src="https://img.shields.io/badge/GitHub%20Sponsors-ea4aaa?style=flat-square&logo=githubsponsors&logoColor=white" /></a>
  <a href="https://buymeacoffee.com/AkashPriyadarshi"><img alt="Buy Me a Coffee" src="https://img.shields.io/badge/Buy%20Me%20a%20Coffee-ffdd00?style=flat-square&logo=buy-me-a-coffee&logoColor=black" /></a>
</p>

## License

[MIT](LICENSE)
