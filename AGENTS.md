# AGENTS.md — blood-jni-android

- **Repo:** Reference Android JNI bridge (`arm64-v8a` only, API 28+) wrapping a Blood `cdylib` (`android-arm64`).
- **Owner:** Akash Priyadarshi (`AkashPriyadarshii <272530059+AkashPriyadarshii@users.noreply.github.com>`).
- **Hard constraints:**
  - `arm64-v8a` (`aarch64-unknown-linux-android28`) only; `armeabi-v7a`, `x86_64`, and `x86` are not supported by Blood `v0.0.26`.
  - `minSdk = 28`; Blood emits `cdylib` / `dylib` / `exe` / `ir` (no `staticlib`).
  - 16 KB ELF page alignment (`-Wl,-z,max-page-size=16384`) is mandatory for Android 15/16 compatibility.
  - Zero-C alternative note: Blood `v0.0.26` stdlib includes `pkg/jni`; this repo provides the minimal C-ABI shim pattern for existing Kotlin/Gradle `.aar` libraries.
- **Verification commands:**
  - `bash -n scripts/build-arm64.sh`
  - `actionlint .github/workflows/ci.yml`
  - With Blood + Android NDK installed: `./scripts/build-arm64.sh`
  - With Gradle + Android SDK/NDK installed: `cd android && ./gradlew :lib:assembleRelease`
- **Style:** Minimal diffs, no speculative abstractions, no `TODO` stubs, never commit build outputs (`*.so`, `*.aar`, `*.h` generated artifacts).
