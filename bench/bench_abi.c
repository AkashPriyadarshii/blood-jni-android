#define _POSIX_C_SOURCE 200809L

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "blood_jni.h"

#define BUF_SMALL_LEN 1024u
#define BUF_LARGE_LEN 65536u
#define PASSES 3

#define WARMUP_FNV_1K 10000u
#define ITERS_FNV_1K 100000u

#define WARMUP_FNV_64K 200u
#define ITERS_FNV_64K 2000u

#define WARMUP_UPPER_1K 10000u
#define ITERS_UPPER_1K 100000u

#define WARMUP_UPPER_64K 200u
#define ITERS_UPPER_64K 2000u

#define WARMUP_SAT_ADD 1000000u
#define ITERS_SAT_ADD 10000000u

#define PAIR_COUNT 64u

static const uint64_t FNV1A_OFFSET_BASIS = 14695981039346656037ULL;
static const uint64_t FNV1A_PRIME = 1099511628211ULL;

typedef struct {
    int64_t a;
    int64_t b;
} i64_pair_t;

typedef struct {
    uint64_t blood_passes_ns[PASSES];
    uint64_t c_passes_ns[PASSES];
    uint64_t blood_median_ns;
    uint64_t c_median_ns;
    double blood_ns_per_op;
    double c_ns_per_op;
    double blood_mb_per_s;
    double c_mb_per_s;
    double ratio_blood_over_c;
    uint64_t checksum;
} bench_result_t;

static volatile uint64_t g_sink_u64 = 0;
static volatile int64_t g_sink_i64 = 0;

__attribute__((noinline))
static uint64_t c_ref_fnv1a_64(const uint8_t *data, size_t len) {
    uint64_t acc = FNV1A_OFFSET_BASIS;
    for (size_t i = 0; i < len; i++) {
        acc = (acc ^ (uint64_t)data[i]) * FNV1A_PRIME;
    }
    return acc;
}

__attribute__((noinline))
static uint64_t c_ref_ascii_upper_count(const uint8_t *data, size_t len) {
    uint64_t count = 0;
    for (size_t i = 0; i < len; i++) {
        uint8_t byte = data[i];
        if (byte >= (uint8_t)'A' && byte <= (uint8_t)'Z') {
            count++;
        }
    }
    return count;
}

__attribute__((noinline))
static int64_t c_ref_saturating_add_i64(int64_t a, int64_t b) {
    if (b > 0 && a > INT64_MAX - b) {
        return INT64_MAX;
    }
    if (b < 0 && a < INT64_MIN - b) {
        return INT64_MIN;
    }
    return a + b;
}

static uint64_t now_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        perror("clock_gettime");
        exit(2);
    }
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static uint64_t median3(uint64_t a, uint64_t b, uint64_t c) {
    if (a > b) {
        uint64_t t = a;
        a = b;
        b = t;
    }
    if (b > c) {
        uint64_t t = b;
        b = c;
        c = t;
    }
    if (a > b) {
        uint64_t t = a;
        a = b;
        b = t;
    }
    return b;
}

static void fill_deterministic_bytes(uint8_t *buf, size_t len, uint64_t seed) {
    uint64_t x = seed;
    for (size_t i = 0; i < len; i++) {
        x ^= x >> 12;
        x ^= x << 25;
        x ^= x >> 27;
        uint64_t r = x * 2685821657736338717ULL;
        buf[i] = (uint8_t)(r >> 56);
    }
}

static void fill_sat_add_pairs(i64_pair_t *pairs, size_t count) {
    pairs[0] = (i64_pair_t){ INT64_MAX, 1 };
    pairs[1] = (i64_pair_t){ INT64_MIN, -1 };
    pairs[2] = (i64_pair_t){ INT64_MAX, INT64_MAX };
    pairs[3] = (i64_pair_t){ INT64_MIN, INT64_MIN };
    pairs[4] = (i64_pair_t){ INT64_MAX, INT64_MIN };
    pairs[5] = (i64_pair_t){ 0, 0 };
    pairs[6] = (i64_pair_t){ 42, -100 };
    pairs[7] = (i64_pair_t){ INT64_MAX - 10, 10 };

    uint64_t x = 0x9e3779b97f4a7c15ULL;
    for (size_t i = 8; i < count; i++) {
        x ^= x >> 12;
        x ^= x << 25;
        x ^= x >> 27;
        int64_t a = (int64_t)(x * 2685821657736338717ULL);
        x ^= x >> 12;
        x ^= x << 25;
        x ^= x >> 27;
        int64_t b = (int64_t)(x * 2685821657736338717ULL);
        pairs[i] = (i64_pair_t){ a, b };
    }
}

static int check_trap(const char *label) {
    int32_t trap = blood_last_trap_code();
    if (trap != 0) {
        fprintf(stderr, "error: Blood trap %d during %s\n", trap, label);
        return 1;
    }
    return 0;
}

static int verify_checksums(
    const uint8_t *buf_1k,
    const uint8_t *buf_64k,
    const i64_pair_t *pairs,
    uint64_t *out_fnv_1k,
    uint64_t *out_fnv_64k,
    uint64_t *out_upper_1k,
    uint64_t *out_upper_64k,
    uint64_t *out_sat_fold
) {
    int32_t abi_ver = blood_jni_abi_version();
    if (check_trap("blood_jni_abi_version") != 0 || abi_ver != 1) {
        fprintf(stderr, "error: unexpected abi_version=%d\n", abi_ver);
        return 1;
    }

    uint64_t b_empty_fnv = blood_jni_fnv1a_64(NULL, 0);
    if (check_trap("blood_jni_fnv1a_64(NULL, 0)") != 0) {
        return 1;
    }
    uint64_t c_empty_fnv = c_ref_fnv1a_64(NULL, 0);
    if (b_empty_fnv != c_empty_fnv) {
        fprintf(stderr, "error: fnv1a_64 empty mismatch: blood=%" PRIu64 " c=%" PRIu64 "\n",
                b_empty_fnv, c_empty_fnv);
        return 1;
    }

    uint64_t b_empty_upper = blood_jni_ascii_upper_count(NULL, 0);
    if (check_trap("blood_jni_ascii_upper_count(NULL, 0)") != 0) {
        return 1;
    }
    uint64_t c_empty_upper = c_ref_ascii_upper_count(NULL, 0);
    if (b_empty_upper != c_empty_upper) {
        fprintf(stderr, "error: ascii_upper_count empty mismatch: blood=%" PRIu64 " c=%" PRIu64 "\n",
                b_empty_upper, c_empty_upper);
        return 1;
    }

    uint64_t b_fnv_1k = blood_jni_fnv1a_64(buf_1k, BUF_SMALL_LEN);
    if (check_trap("blood_jni_fnv1a_64(1KB)") != 0) {
        return 1;
    }
    uint64_t c_fnv_1k = c_ref_fnv1a_64(buf_1k, BUF_SMALL_LEN);
    if (b_fnv_1k != c_fnv_1k) {
        fprintf(stderr, "error: fnv1a_64 1KB mismatch: blood=%" PRIx64 " c=%" PRIx64 "\n",
                b_fnv_1k, c_fnv_1k);
        return 1;
    }

    uint64_t b_fnv_64k = blood_jni_fnv1a_64(buf_64k, BUF_LARGE_LEN);
    if (check_trap("blood_jni_fnv1a_64(64KB)") != 0) {
        return 1;
    }
    uint64_t c_fnv_64k = c_ref_fnv1a_64(buf_64k, BUF_LARGE_LEN);
    if (b_fnv_64k != c_fnv_64k) {
        fprintf(stderr, "error: fnv1a_64 64KB mismatch: blood=%" PRIx64 " c=%" PRIx64 "\n",
                b_fnv_64k, c_fnv_64k);
        return 1;
    }

    uint64_t b_upper_1k = blood_jni_ascii_upper_count(buf_1k, BUF_SMALL_LEN);
    if (check_trap("blood_jni_ascii_upper_count(1KB)") != 0) {
        return 1;
    }
    uint64_t c_upper_1k = c_ref_ascii_upper_count(buf_1k, BUF_SMALL_LEN);
    if (b_upper_1k != c_upper_1k) {
        fprintf(stderr, "error: ascii_upper_count 1KB mismatch: blood=%" PRIu64 " c=%" PRIu64 "\n",
                b_upper_1k, c_upper_1k);
        return 1;
    }

    uint64_t b_upper_64k = blood_jni_ascii_upper_count(buf_64k, BUF_LARGE_LEN);
    if (check_trap("blood_jni_ascii_upper_count(64KB)") != 0) {
        return 1;
    }
    uint64_t c_upper_64k = c_ref_ascii_upper_count(buf_64k, BUF_LARGE_LEN);
    if (b_upper_64k != c_upper_64k) {
        fprintf(stderr, "error: ascii_upper_count 64KB mismatch: blood=%" PRIu64 " c=%" PRIu64 "\n",
                b_upper_64k, c_upper_64k);
        return 1;
    }

    uint64_t b_sat_fold = FNV1A_OFFSET_BASIS;
    uint64_t c_sat_fold = FNV1A_OFFSET_BASIS;
    for (size_t i = 0; i < PAIR_COUNT; i++) {
        int64_t br = blood_jni_saturating_add_i64(pairs[i].a, pairs[i].b);
        if (check_trap("blood_jni_saturating_add_i64") != 0) {
            return 1;
        }
        int64_t cr = c_ref_saturating_add_i64(pairs[i].a, pairs[i].b);
        if (br != cr) {
            fprintf(stderr,
                    "error: saturating_add_i64[%zu] mismatch: blood=%" PRId64 " c=%" PRId64 "\n",
                    i, br, cr);
            return 1;
        }
        b_sat_fold = (b_sat_fold ^ (uint64_t)br) * FNV1A_PRIME;
        c_sat_fold = (c_sat_fold ^ (uint64_t)cr) * FNV1A_PRIME;
    }
    if (b_sat_fold != c_sat_fold) {
        fprintf(stderr, "error: saturating_add_i64 fold mismatch\n");
        return 1;
    }

    *out_fnv_1k = b_fnv_1k;
    *out_fnv_64k = b_fnv_64k;
    *out_upper_1k = b_upper_1k;
    *out_upper_64k = b_upper_64k;
    *out_sat_fold = b_sat_fold;
    return 0;
}

typedef uint64_t (*slice_fn_t)(const uint8_t *data, size_t len);

static void bench_slice(
    const char *name,
    slice_fn_t blood_fn,
    slice_fn_t c_fn,
    const uint8_t *buf,
    size_t len,
    size_t warmup,
    size_t iters,
    uint64_t expected_checksum,
    bench_result_t *out
) {
    (void)name;
    const uint8_t *volatile vbuf = buf;
    volatile size_t vlen = len;

    uint64_t acc = 0;
    for (size_t i = 0; i < warmup; i++) {
        acc += blood_fn(vbuf, vlen);
    }
    g_sink_u64 = acc;

    for (size_t i = 0; i < warmup; i++) {
        acc += c_fn(vbuf, vlen);
    }
    g_sink_u64 = acc;

    for (int p = 0; p < PASSES; p++) {
        uint64_t b_acc = 0;
        uint64_t t0 = now_ns();
        for (size_t i = 0; i < iters; i++) {
            b_acc += blood_fn(vbuf, vlen);
        }
        uint64_t t1 = now_ns();
        g_sink_u64 = b_acc;
        out->blood_passes_ns[p] = t1 - t0;

        uint64_t c_acc = 0;
        uint64_t t2 = now_ns();
        for (size_t i = 0; i < iters; i++) {
            c_acc += c_fn(vbuf, vlen);
        }
        uint64_t t3 = now_ns();
        g_sink_u64 = c_acc;
        out->c_passes_ns[p] = t3 - t2;

        if (b_acc != c_acc) {
            fprintf(stderr, "error: runtime checksum divergence in %s pass %d\n", name, p);
            exit(1);
        }
    }

    out->blood_median_ns = median3(
        out->blood_passes_ns[0], out->blood_passes_ns[1], out->blood_passes_ns[2]);
    out->c_median_ns = median3(
        out->c_passes_ns[0], out->c_passes_ns[1], out->c_passes_ns[2]);
    out->blood_ns_per_op = (double)out->blood_median_ns / (double)iters;
    out->c_ns_per_op = (double)out->c_median_ns / (double)iters;
    out->blood_mb_per_s = ((double)len * 1000.0) / out->blood_ns_per_op;
    out->c_mb_per_s = ((double)len * 1000.0) / out->c_ns_per_op;
    out->ratio_blood_over_c = out->blood_ns_per_op / out->c_ns_per_op;
    out->checksum = expected_checksum;
}

static void bench_sat_add(
    const i64_pair_t *pairs,
    size_t warmup,
    size_t iters,
    uint64_t expected_fold,
    bench_result_t *out
) {
    uint64_t acc = 0;
    for (size_t i = 0; i < warmup; i++) {
        const i64_pair_t p = pairs[i & (PAIR_COUNT - 1u)];
        acc += (uint64_t)blood_jni_saturating_add_i64(p.a, p.b);
    }
    g_sink_i64 = (int64_t)acc;

    for (size_t i = 0; i < warmup; i++) {
        const i64_pair_t p = pairs[i & (PAIR_COUNT - 1u)];
        acc += (uint64_t)c_ref_saturating_add_i64(p.a, p.b);
    }
    g_sink_i64 = (int64_t)acc;

    for (int pass = 0; pass < PASSES; pass++) {
        uint64_t b_acc = 0;
        uint64_t t0 = now_ns();
        for (size_t i = 0; i < iters; i++) {
            const i64_pair_t p = pairs[i & (PAIR_COUNT - 1u)];
            b_acc += (uint64_t)blood_jni_saturating_add_i64(p.a, p.b);
        }
        uint64_t t1 = now_ns();
        g_sink_i64 = (int64_t)b_acc;
        out->blood_passes_ns[pass] = t1 - t0;

        uint64_t c_acc = 0;
        uint64_t t2 = now_ns();
        for (size_t i = 0; i < iters; i++) {
            const i64_pair_t p = pairs[i & (PAIR_COUNT - 1u)];
            c_acc += (uint64_t)c_ref_saturating_add_i64(p.a, p.b);
        }
        uint64_t t3 = now_ns();
        g_sink_i64 = (int64_t)c_acc;
        out->c_passes_ns[pass] = t3 - t2;

        if (b_acc != c_acc) {
            fprintf(stderr, "error: runtime checksum divergence in saturating_add_i64 pass %d\n", pass);
            exit(1);
        }
    }

    out->blood_median_ns = median3(
        out->blood_passes_ns[0], out->blood_passes_ns[1], out->blood_passes_ns[2]);
    out->c_median_ns = median3(
        out->c_passes_ns[0], out->c_passes_ns[1], out->c_passes_ns[2]);
    out->blood_ns_per_op = (double)out->blood_median_ns / (double)iters;
    out->c_ns_per_op = (double)out->c_median_ns / (double)iters;
    out->blood_mb_per_s = 0.0;
    out->c_mb_per_s = 0.0;
    out->ratio_blood_over_c = out->blood_ns_per_op / out->c_ns_per_op;
    out->checksum = expected_fold;
}

static void print_json_bench(
    const char *name,
    size_t buffer_bytes,
    size_t warmup,
    size_t iters,
    const bench_result_t *r,
    int has_throughput,
    int trailing_comma
) {
    printf("    {\n");
    printf("      \"name\": \"%s\",\n", name);
    if (buffer_bytes > 0) {
        printf("      \"buffer_bytes\": %zu,\n", buffer_bytes);
    } else {
        printf("      \"buffer_bytes\": null,\n");
    }
    printf("      \"warmup_ops\": %zu,\n", warmup);
    printf("      \"iters_per_pass\": %zu,\n", iters);
    printf("      \"checksum_hex\": \"0x%016" PRIx64 "\",\n", r->checksum);
    printf("      \"blood_passes_ns\": [%" PRIu64 ", %" PRIu64 ", %" PRIu64 "],\n",
           r->blood_passes_ns[0], r->blood_passes_ns[1], r->blood_passes_ns[2]);
    printf("      \"c_passes_ns\": [%" PRIu64 ", %" PRIu64 ", %" PRIu64 "],\n",
           r->c_passes_ns[0], r->c_passes_ns[1], r->c_passes_ns[2]);
    printf("      \"blood_median_ns\": %" PRIu64 ",\n", r->blood_median_ns);
    printf("      \"c_median_ns\": %" PRIu64 ",\n", r->c_median_ns);
    printf("      \"blood_ns_per_op\": %.3f,\n", r->blood_ns_per_op);
    printf("      \"c_ns_per_op\": %.3f,\n", r->c_ns_per_op);
    if (has_throughput) {
        printf("      \"blood_mb_per_s\": %.2f,\n", r->blood_mb_per_s);
        printf("      \"c_mb_per_s\": %.2f,\n", r->c_mb_per_s);
    } else {
        printf("      \"blood_mb_per_s\": null,\n");
        printf("      \"c_mb_per_s\": null,\n");
    }
    printf("      \"ratio_blood_over_c\": %.3f\n", r->ratio_blood_over_c);
    printf("    }%s\n", trailing_comma ? "," : "");
}

int main(int argc, char **argv) {
    int json_mode = (argc == 2 && strcmp(argv[1], "--json") == 0);
    if (argc > 2 || (argc == 2 && !json_mode)) {
        fprintf(stderr, "usage: %s [--json]\n", argv[0]);
        return 2;
    }

    uint8_t *buf_1k = (uint8_t *)malloc(BUF_SMALL_LEN);
    uint8_t *buf_64k = (uint8_t *)malloc(BUF_LARGE_LEN);
    if (buf_1k == NULL || buf_64k == NULL) {
        fprintf(stderr, "error: malloc failed\n");
        free(buf_1k);
        free(buf_64k);
        return 2;
    }

    fill_deterministic_bytes(buf_1k, BUF_SMALL_LEN, 0x123456789abcdef0ULL);
    fill_deterministic_bytes(buf_64k, BUF_LARGE_LEN, 0xfedcba9876543210ULL);

    i64_pair_t pairs[PAIR_COUNT];
    fill_sat_add_pairs(pairs, PAIR_COUNT);

    uint64_t chk_fnv_1k = 0;
    uint64_t chk_fnv_64k = 0;
    uint64_t chk_upper_1k = 0;
    uint64_t chk_upper_64k = 0;
    uint64_t chk_sat_fold = 0;

    if (verify_checksums(
            buf_1k, buf_64k, pairs,
            &chk_fnv_1k, &chk_fnv_64k, &chk_upper_1k, &chk_upper_64k, &chk_sat_fold) != 0) {
        free(buf_1k);
        free(buf_64k);
        return 1;
    }

    bench_result_t r_fnv_1k, r_fnv_64k, r_upper_1k, r_upper_64k, r_sat;

    bench_slice("fnv1a_64_1kb", blood_jni_fnv1a_64, c_ref_fnv1a_64,
                buf_1k, BUF_SMALL_LEN, WARMUP_FNV_1K, ITERS_FNV_1K, chk_fnv_1k, &r_fnv_1k);
    bench_slice("fnv1a_64_64kb", blood_jni_fnv1a_64, c_ref_fnv1a_64,
                buf_64k, BUF_LARGE_LEN, WARMUP_FNV_64K, ITERS_FNV_64K, chk_fnv_64k, &r_fnv_64k);
    bench_slice("ascii_upper_count_1kb", blood_jni_ascii_upper_count, c_ref_ascii_upper_count,
                buf_1k, BUF_SMALL_LEN, WARMUP_UPPER_1K, ITERS_UPPER_1K, chk_upper_1k, &r_upper_1k);
    bench_slice("ascii_upper_count_64kb", blood_jni_ascii_upper_count, c_ref_ascii_upper_count,
                buf_64k, BUF_LARGE_LEN, WARMUP_UPPER_64K, ITERS_UPPER_64K, chk_upper_64k, &r_upper_64k);
    bench_sat_add(pairs, WARMUP_SAT_ADD, ITERS_SAT_ADD, chk_sat_fold, &r_sat);

    if (check_trap("post-benchmark") != 0) {
        free(buf_1k);
        free(buf_64k);
        return 1;
    }

    if (json_mode) {
        printf("{\n");
        printf("  \"checksums_match\": true,\n");
        printf("  \"trap_code\": 0,\n");
        printf("  \"passes\": %d,\n", PASSES);
        printf("  \"clock\": \"CLOCK_MONOTONIC\",\n");
        printf("  \"throughput_unit\": \"MB/s (10^6 bytes/s)\",\n");
        printf("  \"benchmarks\": [\n");
        print_json_bench("fnv1a_64 (1 KB)", BUF_SMALL_LEN, WARMUP_FNV_1K, ITERS_FNV_1K, &r_fnv_1k, 1, 1);
        print_json_bench("fnv1a_64 (64 KB)", BUF_LARGE_LEN, WARMUP_FNV_64K, ITERS_FNV_64K, &r_fnv_64k, 1, 1);
        print_json_bench("ascii_upper_count (1 KB)", BUF_SMALL_LEN, WARMUP_UPPER_1K, ITERS_UPPER_1K, &r_upper_1k, 1, 1);
        print_json_bench("ascii_upper_count (64 KB)", BUF_LARGE_LEN, WARMUP_UPPER_64K, ITERS_UPPER_64K, &r_upper_64k, 1, 1);
        print_json_bench("saturating_add_i64 (scalar)", 0, WARMUP_SAT_ADD, ITERS_SAT_ADD, &r_sat, 0, 0);
        printf("  ]\n");
        printf("}\n");
    } else {
        printf("CHECKSUMS MATCH (abi_version=1, trap_code=0, empty+1KB+64KB+64 pairs)\n");
        printf("  fnv1a_64 (1 KB):             0x%016" PRIx64 "\n", chk_fnv_1k);
        printf("  fnv1a_64 (64 KB):            0x%016" PRIx64 "\n", chk_fnv_64k);
        printf("  ascii_upper_count (1 KB):    %" PRIu64 "\n", chk_upper_1k);
        printf("  ascii_upper_count (64 KB):   %" PRIu64 "\n", chk_upper_64k);
        printf("  saturating_add_i64 (fold):   0x%016" PRIx64 "\n", chk_sat_fold);
        printf("\n");
        printf("%-28s %12s %12s %12s %12s %10s\n",
               "benchmark", "blood ns/op", "C -O2 ns/op", "blood MB/s", "C -O2 MB/s", "ratio B/C");
        printf("%-28s %12.3f %12.3f %12.2f %12.2f %9.3fx\n",
               "fnv1a_64 (1 KB)",
               r_fnv_1k.blood_ns_per_op, r_fnv_1k.c_ns_per_op,
               r_fnv_1k.blood_mb_per_s, r_fnv_1k.c_mb_per_s,
               r_fnv_1k.ratio_blood_over_c);
        printf("%-28s %12.3f %12.3f %12.2f %12.2f %9.3fx\n",
               "fnv1a_64 (64 KB)",
               r_fnv_64k.blood_ns_per_op, r_fnv_64k.c_ns_per_op,
               r_fnv_64k.blood_mb_per_s, r_fnv_64k.c_mb_per_s,
               r_fnv_64k.ratio_blood_over_c);
        printf("%-28s %12.3f %12.3f %12.2f %12.2f %9.3fx\n",
               "ascii_upper_count (1 KB)",
               r_upper_1k.blood_ns_per_op, r_upper_1k.c_ns_per_op,
               r_upper_1k.blood_mb_per_s, r_upper_1k.c_mb_per_s,
               r_upper_1k.ratio_blood_over_c);
        printf("%-28s %12.3f %12.3f %12.2f %12.2f %9.3fx\n",
               "ascii_upper_count (64 KB)",
               r_upper_64k.blood_ns_per_op, r_upper_64k.c_ns_per_op,
               r_upper_64k.blood_mb_per_s, r_upper_64k.c_mb_per_s,
               r_upper_64k.ratio_blood_over_c);
        printf("%-28s %12.3f %12.3f %12s %12s %9.3fx\n",
               "saturating_add_i64 (scalar)",
               r_sat.blood_ns_per_op, r_sat.c_ns_per_op,
               "n/a", "n/a",
               r_sat.ratio_blood_over_c);
        printf("\n");
        printf("Sinks: u64=0x%016" PRIx64 " i64=%" PRId64 "\n", g_sink_u64, g_sink_i64);
        printf("Note: c_ref_* are local __attribute__((noinline)) C -O2 functions; blood_jni_* cross the libblood_jni.so C-ABI boundary.\n");
        printf("      No JNI crossing overhead or realme GT 7 Android runtime cost is included.\n");
    }

    free(buf_1k);
    free(buf_64k);
    return 0;
}
