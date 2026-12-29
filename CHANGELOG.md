# Changelog

All notable changes to `blood-jni-android` are documented in this file.

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Changed
- Aligned `blood/package.blood` and `blood/src/lib.blood` to canonical Blood `v0.0.26` syntax (`Package { name: ... ffi: Ffi { ... } }`, `namespace blood_jni`, `@export("...")`).
- Replaced per-byte recursion in `blood_jni_fnv1a_64` and `blood_jni_ascii_upper_count` with iterative `while` loops to eliminate Android thread stack-overflow risk.
- Removed unused `BridgeResult` struct from `blood/src/lib.blood`.
- Converted `scripts/build-arm64.sh` 16 KB `readelf -lW` alignment check into a hard gate (`LOAD` count > 0 and all numeric alignments `>= 16384`).
- Added `IMPORTED_NO_SONAME TRUE` fallback notes in `android/jni/CMakeLists.txt` and unified `len == 0` handling in `android/jni/blood_jni_bridge.c`.
- Added root `android/build.gradle.kts` and explicit AGP (`8.5.2`) / Kotlin (`2.0.21`) plugin versions in `android/settings.gradle.kts`.
- SHA-pinned all GitHub Actions in `.github/workflows/ci.yml`, removed `curl | bash` actionlint download, added `timeout-minutes: 10`, NDK CMake build step, `blood_last_trap_code` header check, and dual-`.so` `readelf` hard gate.
- Added governance files (`CONTRIBUTING.md`, `SECURITY.md`, `CODE_OF_CONDUCT.md`, `NOTICE.md`, `CHANGELOG.md`, `.github/dependabot.yml`, `.github/PULL_REQUEST_TEMPLATE.md`) and updated `README.md` with honest verification status and pre-alpha caveats.

## [0.1.0] - 2026-12-29

### Added
- Initial scaffold for `blood-jni-android` (`arm64-v8a` only, API 28+).
