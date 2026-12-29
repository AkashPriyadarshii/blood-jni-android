# Security Policy

## Reporting a Vulnerability

Please **do not** open a public GitHub issue for security vulnerabilities involving memory safety, JNI boundary checks, or supply-chain integrity.

Instead, report vulnerabilities via GitHub's private Security Advisory tab on `AkashPriyadarshii/blood-jni-android` (or contact the maintainer directly through the email on their GitHub profile).

Include:
1. Affected file(s) and commit SHA.
2. Minimal reproduction steps or proof-of-concept input.
3. Expected vs. actual behavior (including trap/crash logs if applicable).

## Scope

This repository is a pre-alpha reference JNI bridge (`arm64-v8a` only, API 28+). Vulnerabilities in the upstream Blood compiler or Android NDK should also be reported to their respective upstream maintainers.
