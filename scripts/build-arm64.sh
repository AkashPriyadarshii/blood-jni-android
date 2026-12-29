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
export LDFLAGS="${LDFLAGS:-} -Wl,-z,max-page-size=16384"

if ! command -v blood >/dev/null 2>&1; then
  echo "error: 'blood' compiler not found in PATH" >&2
  exit 1
fi

if ! command -v readelf >/dev/null 2>&1; then
  echo "error: 'readelf' not found in PATH (required for mandatory 16 KB ELF alignment gate)" >&2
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
if readelf -d "${SO_PATH}" | grep -q '(SONAME)'; then
  readelf -d "${SO_PATH}" | grep '(SONAME)'
else
  echo "info: no DT_SONAME entry present in ${SO_PATH}; CMake uses IMPORTED_NO_SONAME fallback if needed"
fi

echo "Checking ELF LOAD segment alignment (hard gate: >= 16384 bytes / 0x4000):"
readelf -lW "${SO_PATH}" | awk '/LOAD/ { print }'
readelf -lW "${SO_PATH}" | awk '
  function hex_to_dec(s,    i, c, v, n) {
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
  /LOAD/ {
    count++
    align = hex_to_dec($NF)
    if (align < 16384) {
      bad++
      printf "error: LOAD segment alignment %s (%d bytes) < 16384\n", $NF, align > "/dev/stderr"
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
