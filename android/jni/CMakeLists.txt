cmake_minimum_required(VERSION 3.22.1)
project(blood_jni_bridge LANGUAGES C)

if(ANDROID AND NOT ANDROID_ABI STREQUAL "arm64-v8a")
    message(FATAL_ERROR "blood-jni-android supports arm64-v8a (API 28+) only. Got ABI: ${ANDROID_ABI}")
endif()

set(BLOOD_JNI_LIB_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../lib/src/main/jniLibs/arm64-v8a"
    CACHE PATH "Directory containing prebuilt libblood_jni.so")
set(BLOOD_JNI_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../dist/include"
    CACHE PATH "Directory containing generated blood_jni.h")

add_library(blood_jni SHARED IMPORTED)
set_target_properties(blood_jni PROPERTIES
    IMPORTED_LOCATION "${BLOOD_JNI_LIB_DIR}/libblood_jni.so"
    # Verified on Blood v0.0.26 (linux-arm64 cdylib): libblood_jni.so is emitted
    # without DT_SONAME. IMPORTED_NO_SONAME TRUE makes CMake link via -L/-lblood_jni
    # so libblood_jni_bridge.so records a bare DT_NEEDED [libblood_jni.so].
    IMPORTED_NO_SONAME TRUE
)

add_library(blood_jni_bridge SHARED
    blood_jni_bridge.c
)

target_include_directories(blood_jni_bridge PRIVATE
    "${BLOOD_JNI_INCLUDE_DIR}"
)

target_compile_options(blood_jni_bridge PRIVATE
    -Wall
    -Wextra
    -Werror
    -fvisibility=hidden
)

# Android 15/16 require 16 KB ELF LOAD segment alignment on arm64-v8a.
target_link_options(blood_jni_bridge PRIVATE
    -Wl,-z,max-page-size=16384
)

# Links against imported blood_jni (-lblood_jni / IMPORTED_NO_SONAME fallback).
# Ensure DT_SONAME and DT_NEEDED match when packaging inside an .aar / APK.
target_link_libraries(blood_jni_bridge PRIVATE
    blood_jni
)
