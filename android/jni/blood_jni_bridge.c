#include <jni.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "blood_jni.h"

static int throw_on_blood_trap(JNIEnv *env, const char *fn_name) {
    int32_t trap = blood_last_trap_code();
    if (trap == 0) {
        return 0;
    }

    jclass ex_cls = (*env)->FindClass(env, "java/lang/RuntimeException");
    if (ex_cls == NULL) {
        return 1;
    }

    char msg[128];
    (void)snprintf(msg, sizeof(msg), "Blood trap %d in %s", trap, fn_name);
    (void)(*env)->ThrowNew(env, ex_cls, msg);
    (*env)->DeleteLocalRef(env, ex_cls);
    return 1;
}

static void throw_illegal_arg(JNIEnv *env, const char *msg) {
    jclass ex_cls = (*env)->FindClass(env, "java/lang/IllegalArgumentException");
    if (ex_cls != NULL) {
        (void)(*env)->ThrowNew(env, ex_cls, msg);
        (*env)->DeleteLocalRef(env, ex_cls);
    }
}

JNIEXPORT jint JNICALL
Java_dev_akashpriyadarshi_bloodjni_BloodBridge_nativeAbiVersion(
    JNIEnv *env,
    jclass clazz
) {
    (void)clazz;
    if (env == NULL) {
        return -1;
    }
    int32_t ver = blood_jni_abi_version();
    if (throw_on_blood_trap(env, "blood_jni_abi_version")) {
        return -1;
    }
    return (jint)ver;
}

JNIEXPORT jlong JNICALL
Java_dev_akashpriyadarshi_bloodjni_BloodBridge_nativeSaturatingAdd(
    JNIEnv *env,
    jclass clazz,
    jlong a,
    jlong b
) {
    (void)clazz;
    if (env == NULL) {
        return 0;
    }
    int64_t out = blood_jni_saturating_add_i64((int64_t)a, (int64_t)b);
    if (throw_on_blood_trap(env, "blood_jni_saturating_add_i64")) {
        return 0;
    }
    return (jlong)out;
}

JNIEXPORT jlong JNICALL
Java_dev_akashpriyadarshi_bloodjni_BloodBridge_nativeFnv1a64(
    JNIEnv *env,
    jclass clazz,
    jbyteArray input
) {
    (void)clazz;
    if (env == NULL) {
        return 0;
    }
    if (input == NULL) {
        throw_illegal_arg(env, "input byte array must not be null");
        return 0;
    }

    jsize len = (*env)->GetArrayLength(env, input);
    if (len < 0) {
        throw_illegal_arg(env, "input byte array length must be non-negative");
        return 0;
    }
    if (len == 0) {
        uint64_t empty_hash = blood_jni_fnv1a_64(NULL, 0);
        if (throw_on_blood_trap(env, "blood_jni_fnv1a_64")) {
            return 0;
        }
        return (jlong)empty_hash;
    }

    jbyte *bytes = (*env)->GetByteArrayElements(env, input, NULL);
    if (bytes == NULL) {
        return 0;
    }

    uint64_t hash = blood_jni_fnv1a_64((const uint8_t *)bytes, (size_t)len);
    (*env)->ReleaseByteArrayElements(env, input, bytes, JNI_ABORT);

    if (throw_on_blood_trap(env, "blood_jni_fnv1a_64")) {
        return 0;
    }
    return (jlong)hash;
}

JNIEXPORT jint JNICALL
Java_dev_akashpriyadarshi_bloodjni_BloodBridge_nativeAsciiUpperCount(
    JNIEnv *env,
    jclass clazz,
    jbyteArray input
) {
    (void)clazz;
    if (env == NULL) {
        return 0;
    }
    if (input == NULL) {
        throw_illegal_arg(env, "input byte array must not be null");
        return 0;
    }

    jsize len = (*env)->GetArrayLength(env, input);
    if (len < 0) {
        throw_illegal_arg(env, "input byte array length must be non-negative");
        return 0;
    }
    if (len == 0) {
        return 0;
    }

    jbyte *bytes = (*env)->GetByteArrayElements(env, input, NULL);
    if (bytes == NULL) {
        return 0;
    }

    size_t count = blood_jni_ascii_upper_count((const uint8_t *)bytes, (size_t)len);
    (*env)->ReleaseByteArrayElements(env, input, bytes, JNI_ABORT);

    if (throw_on_blood_trap(env, "blood_jni_ascii_upper_count")) {
        return 0;
    }
    return (jint)count;
}
