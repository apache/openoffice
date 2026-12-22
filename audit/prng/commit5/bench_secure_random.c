#define _GNU_SOURCE
/* Standalone secure-random throughput benchmark for AOO's
 * rtl_secure_random_getBytes (Commit 2/3).
 *
 * Compile (from /home/pedro/projects/aoo):
 *   gcc -std=c11 -O2 -Wall -Wextra \
 *     -DLINUX -DUNX \
 *     -I/tmp/kilo -I main/sal/inc -I main/sal/inc/rtl -I main/sal/inc/osl \
 *     main/sal/rtl/source/secure_random_api.c bench_secure_random.c \
 *     -o bench_secure_random
 *
 * Run: ./bench_secure_random
 */

#include <rtl/secure_random.h>
#include <osl/secure_random.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include <sys/time.h>
#include <sys/time.h>
#include <sys/random.h>

/* Real OSL backend (Linux getrandom). */
oslSecureRandomError osl_secure_random_fill(void* p, sal_Size n)
{
    if (n == 0) return osl_SecureRandom_E_None;
    ssize_t got = getrandom(p, n, 0);
    return (got == (ssize_t)n) ? osl_SecureRandom_E_None
                               : osl_SecureRandom_E_SystemFailure;
}

static double now_sec(void)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (double)tv.tv_sec + (double)tv.tv_usec * 1e-6;
}

static void bench_one_shot(const char *name, size_t len, int reps)
{
    uint8_t *buf = (uint8_t *)malloc(len);
    double t0 = now_sec();
    for (int i = 0; i < reps; ++i) {
        if (rtl_secure_random_getBytes(buf, len) != RTL_SECURE_RANDOM_ERROR_NONE) {
            printf("FAIL: getBytes failed at rep %d\n", i);
            exit(1);
        }
    }
    double t1 = now_sec();
    double sec = t1 - t0;
    double bytes = (double)len * (double)reps;
    printf("%-28s len=%-7zu reps=%-6d  %9.3f MB/s  %9.3f us/op\n",
           name, len, reps,
           bytes / sec / 1e6,
           sec * 1e6 / (double)reps);
    free(buf);
}

int main(void)
{
    printf("Secure random throughput benchmark (AOO rtl_secure_random_getBytes, OS getrandom)\n");
    printf("================================================================================\n\n");

    /* small requests: measures per-call overhead (syscall + API) */
    bench_one_shot("secure    ", 16,   100000);
    bench_one_shot("secure    ", 64,   100000);
    bench_one_shot("secure    ", 256,  100000);
    bench_one_shot("secure    ", 1024, 50000);
    bench_one_shot("secure    ", 65536, 1000);
    bench_one_shot("secure    ", 1048576, 100);

    /* reference: raw getrandom syscall (no AOO API layer) for comparison */
    {
        const size_t len = 65536;
        const int reps = 1000;
        uint8_t *buf = (uint8_t *)malloc(len);
        double t0 = now_sec();
        for (int i = 0; i < reps; ++i) {
            if (getrandom(buf, len, 0) != (ssize_t)len) { printf("FAIL\n"); exit(1); }
        }
        double t1 = now_sec();
        double sec = t1 - t0;
        double bytes = (double)len * (double)reps;
        printf("%-28s len=%-7zu reps=%-6d  %9.3f MB/s  %9.3f us/op\n",
               "getrandom raw", len, reps,
               bytes / sec / 1e6,
               sec * 1e6 / (double)reps);
        free(buf);
    }

    printf("\nDone.\n");
    return 0;
}
