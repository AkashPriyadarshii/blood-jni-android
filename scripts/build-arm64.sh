#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

BLOOD_PKG_DIR="${REPO_ROOT}/blood"
OUT_DIR="${REPO_ROOT}/android/lib/src/main/jniLibs/arm64-v8a"
INCLUDE_DIR="${REPO_ROOT}/dist/include"
SO_PATH="${OUT_DIR}/libblood_jni.so"
HEADER_PATH="${INCLUDE_DIR}/blood_jni.h"

# Linker alignment note:
# Android 15/16 require 16 KB (0x4000) ELF LOAD segment alignment on arm64-v8a.
# NDK r28+ defaults to 16 KB alignment; Blood's linker inherits the NDK linker
# defaults. If using an older NDK or overriding flags, pass:
#   LDFLAGS="${LDFLAGS:-} -Wl,-z,max-page-size=16384"
# The readelf gate below enforces LOAD alignment >= 16384 unconditionally.
export LDFLAGS="${LDFLAGS:+${LDFLAGS} }-Wl,-z,max-page-size=16384"

if ! command -v blood >/dev/null 2>&1; then
  echo "error: 'blood' compiler not found in PATH" >&2
  exit 1
fi

if [[ -z "${ANDROID_NDK_HOME:-}" ]]; then
  echo "error: ANDROID_NDK_HOME is not set (required for android-arm64 / API 28 linking)" >&2
  exit 1
fi

if [[ ! -d "${ANDROID_NDK_HOME}" ]]; then
  echo "error: ANDROID_NDK_HOME directory does not exist: ${ANDROID_NDK_HOME}" >&2
  exit 1
fi

if command -v readelf >/dev/null 2>&1; then
  READELF_BIN="$(command -v readelf)"
else
  READELF_BIN="$(find "${ANDROID_NDK_HOME}/toolchains/llvm/prebuilt" -maxdepth 3 -name llvm-readelf -type f 2>/dev/null | head -n 1 || true)"
  if [[ -z "${READELF_BIN}" ]]; then
    echo "error: neither 'readelf' nor NDK 'llvm-readelf' found" >&2
    exit 1
  fi
fi

mkdir -p "${OUT_DIR}" "${INCLUDE_DIR}"

echo "Building libblood_jni.so for android-arm64 (arm64-v8a, API 28+)..."
(
  cd "${BLOOD_PKG_DIR}"
  blood build blood_jni \
    --release \
    --target android-arm64 \
    --emit cdylib \
    --emit-header "${HEADER_PATH}" \
    -o "${SO_PATH}"
)

if [[ ! -f "${SO_PATH}" ]]; then
  echo "error: expected output missing: ${SO_PATH}" >&2
  exit 1
fi

echo "Built: ${SO_PATH}"
echo "Header: ${HEADER_PATH}"

echo "Checking dynamic SONAME entry (informational):"
SONAME_OUT="$("${READELF_BIN}" -d "${SO_PATH}" | grep '(SONAME)' || true)"
if [[ -n "${SONAME_OUT}" ]]; then
  echo "${SONAME_OUT}"
else
  echo "info: no DT_SONAME entry present in ${SO_PATH}; CMake uses IMPORTED_NO_SONAME fallback if needed"
fi

echo "Checking ELF LOAD segment alignment (hard gate: power-of-2 >= 16384 bytes / 0x4000):"
"${READELF_BIN}" -lW "${SO_PATH}" | awk '$1 == "LOAD" { print }'
"${READELF_BIN}" -lW "${SO_PATH}" | awk '
  function hex_to_dec(s,    i, c, v, n) {
    if (s !~ /^0[xX][0-9a-fA-F]+$/) return -1
    sub(/^0[xX]/, "", s)
    n = 0
    for (i = 1; i <= length(s); i++) {
      c = tolower(substr(s, i, 1))
      v = index("0123456789abcdef", c) - 1
      if (v < 0) return -1
      n = n * 16 + v
    }
    return n
  }
  function is_pow2(x) {
    if (x <= 0) return 0
    while (x % 2 == 0) x = x / 2
    return (x == 1)
  }
  $1 == "LOAD" {
    count++
    align = hex_to_dec($NF)
    if (align < 16384 || !is_pow2(align)) {
      bad++
      printf "error: LOAD segment alignment %s (%d bytes) must be a power of 2 >= 16384\n", $NF, align > "/dev/stderr"
    }
  }
  END {
    if (count == 0) {
      print "error: zero ELF LOAD segments found" > "/dev/stderr"
      exit 1
    }
    if (bad > 0) {
      exit 1
    }
  }
'
echo "Alignment check: OK (all LOAD segments >= 16384 bytes)"
