#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

BLOOD_PKG_DIR="${REPO_ROOT}/blood"
OUT_DIR="${REPO_ROOT}/android/lib/src/main/jniLibs/arm64-v8a"
INCLUDE_DIR="${REPO_ROOT}/dist/include"
SO_PATH="${OUT_DIR}/libblood_jni.so"
HEADER_PATH="${INCLUDE_DIR}/blood_jni.h"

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

if command -v readelf >/dev/null 2>&1; then
  echo "Checking ELF LOAD segment alignment (Android 15/16 require 0x4000 / 16 KB):"
  readelf -lW "${SO_PATH}" | awk '/LOAD/ { print }'
  if readelf -lW "${SO_PATH}" | awk '/LOAD/ { if ($NF != "0x4000" && $NF != "0x10000") exit 1 }'; then
    echo "Alignment check: OK (>= 16 KB)"
  else
    echo "warning: one or more LOAD segments are not 16 KB (0x4000) aligned" >&2
  fi
else
  echo "info: readelf not installed; skipping ELF alignment check"
fi
