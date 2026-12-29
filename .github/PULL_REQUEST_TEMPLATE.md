## Summary

<!-- Describe what changed and why. -->

## Checks

- [ ] `bash -n scripts/build-arm64.sh`
- [ ] `actionlint .github/workflows/ci.yml`
- [ ] No build artifacts (`*.so`, `*.aar`, generated `*.h`) committed
- [ ] No unverified ABI (`x86_64` / `x86` / `armeabi-v7a`), CI, or benchmark claims added
