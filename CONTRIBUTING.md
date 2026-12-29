# Contributing to blood-jni-android

Thank you for your interest in contributing to `blood-jni-android`.

## Scope & Hard Constraints

- **ABI:** `arm64-v8a` (`aarch64-unknown-linux-android28`) **only**. Do not add `x86_64`, `x86`, or `armeabi-v7a` claims until Blood upstream supports them.
- **API level:** `minSdk = 28`.
- **16 KB ELF alignment:** Both `libblood_jni.so` and `libblood_jni_bridge.so` must pass the `readelf -lW` hard gate (`LOAD` alignment `>= 16384` bytes).
- **No build artifacts:** Never commit `*.so`, `*.aar`, or generated `*.h` headers.
- **No unverified claims:** Never report CI passes, benchmarks, or device tests without reproducible command output or attached logs.

## Local Checks Before Opening a PR

```bash
bash -n scripts/build-arm64.sh
test -x scripts/build-arm64.sh
actionlint .github/workflows/ci.yml
```

If you have Blood `v0.0.26` and the Android NDK installed:

```bash
./scripts/build-arm64.sh
```

## Commit Style

Use [Conventional Commits](https://www.conventionalcommits.org/) (`feat:`, `fix:`, `docs:`, `ci:`, `chore:`) with one logical change per commit.
