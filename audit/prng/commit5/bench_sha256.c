/* Standalone SHA-256 throughput benchmark for AOO's rtl_sha256 (Commit 1).
 *
 * Compile (from /home/pedro/projects/aoo):
 *   gcc -std=c11 -O2 \
 *     -I main/sal/rtl/source \
 *     main/sal/rtl/source/sha256.c bench_sha256.c -o bench_sha256
 *
 * Run: ./bench_sha256
 */

#include "sha256.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static double now_sec(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static void bench_one_shot(const char *name, size_t len, int reps)
{
    uint8_t *buf = (uint8_t *)malloc(len);
    uint8_t digest[32];
    for (size_t i = 0; i < len; ++i) buf[i] = (uint8_t)(i * 7 + 3);

    /* warmup */
    rtl_sha256(buf, len, digest);

    double t0 = now_sec();
    for (int i = 0; i < reps; ++i) rtl_sha256(buf, len, digest);
    double t1 = now_sec();

    double sec = t1 - t0;
    double bytes = (double)len * (double)reps;
    printf("%-28s len=%-7zu reps=%-6d  %9.3f MB/s  %9.3f us/op\n",
           name, len, reps,
           bytes / sec / 1e6,
           sec * 1e6 / (double)reps);
    free(buf);
}

static void bench_incremental(size_t total, size_t chunk, int reps)
{
    uint8_t *buf = (uint8_t *)malloc(total);
    uint8_t digest[32];
    for (size_t i = 0; i < total; ++i) buf[i] = (uint8_t)(i * 31 + 7);

    /* warmup */
    {
        rtl_sha256_ctx ctx; rtl_sha256_init(&ctx);
        for (size_t off = 0; off < total; off += chunk) {
            size_t c = (total - off < chunk) ? (total - off) : chunk;
            rtl_sha256_update(&ctx, buf + off, c);
        }
        rtl_sha256_final(&ctx, digest);
    }

    double t0 = now_sec();
    for (int i = 0; i < reps; ++i) {
        rtl_sha256_ctx ctx;
        rtl_sha256_init(&ctx);
        for (size_t off = 0; off < total; off += chunk) {
            size_t c = (total - off < chunk) ? (total - off) : chunk;
            rtl_sha256_update(&ctx, buf + off, c);
        }
        rtl_sha256_final(&ctx, digest);
    }
    double t1 = now_sec();

    double sec = t1 - t0;
    double bytes = (double)total * (double)reps;
    printf("%-28s total=%-7zu chunk=%-5zu reps=%-5d  %9.3f MB/s  %9.3f us/op\n",
           "incremental", total, chunk, reps,
           bytes / sec / 1e6,
           sec * 1e6 / (double)reps);
    free(buf);
}

int main(void)
{
    printf("SHA-256 throughput benchmark (AOO rtl_sha256, FIPS 180-4)\n");
    printf("============================================================\n\n");

    /* one-shot: small to large */
    bench_one_shot("one-shot   ", 64,      20000);
    bench_one_shot("one-shot   ", 256,     10000);
    bench_one_shot("one-shot   ", 1024,    5000);
    bench_one_shot("one-shot   ", 65536,   100);
    bench_one_shot("one-shot   ", 1048576, 100);

    /* incremental: same total, various chunk sizes */
    bench_incremental(1048576, 64,   5);
    bench_incremental(1048576, 256,  5);
    bench_incremental(1048576, 4096, 5);
    bench_incremental(1048576, 65536,20);

    printf("\nDone.\n");
    return 0;
}
