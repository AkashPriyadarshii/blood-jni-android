package dev.akashpriyadarshi.bloodjni

/**
 * Kotlin wrapper around the Blood `android-arm64` shared library (`libblood_jni.so`)
 * and the thin C JNI shim (`libblood_jni_bridge.so`).
 *
 * Platform constraint: `arm64-v8a` only, Android API 28+.
 * Blood `v0.0.26` emits `cdylib` (`libblood_jni.so`) and does not yet support
 * `armeabi-v7a`, `x86_64`, `x86`, or `staticlib`.
 */
object BloodBridge {
    init {
        System.loadLibrary("blood_jni")
        System.loadLibrary("blood_jni_bridge")
    }

    /** Returns the exported Blood C-ABI contract version. */
    fun abiVersion(): Int = nativeAbiVersion()

    /** Computes `a + b` with saturating signed 64-bit bounds in Blood. */
    fun saturatingAdd(a: Long, b: Long): Long = nativeSaturatingAdd(a, b)

    /** Computes a 64-bit FNV-1a hash over [bytes] in Blood. */
    fun fnv1a64(bytes: ByteArray): Long = nativeFnv1a64(bytes)

    /** Computes a 64-bit FNV-1a hash over the UTF-8 encoding of [text]. */
    fun fnv1a64(text: String): Long = nativeFnv1a64(text.encodeToByteArray())

    /** Counts ASCII uppercase bytes (`A`..`Z`) in [bytes] inside Blood. */
    fun asciiUpperCount(bytes: ByteArray): Int = nativeAsciiUpperCount(bytes)

    /** Counts ASCII uppercase bytes (`A`..`Z`) in the UTF-8 encoding of [text]. */
    fun asciiUpperCount(text: String): Int = nativeAsciiUpperCount(text.encodeToByteArray())

    @JvmStatic
    private external fun nativeAbiVersion(): Int

    @JvmStatic
    private external fun nativeSaturatingAdd(a: Long, b: Long): Long

    @JvmStatic
    private external fun nativeFnv1a64(input: ByteArray): Long

    @JvmStatic
    private external fun nativeAsciiUpperCount(input: ByteArray): Int
}
