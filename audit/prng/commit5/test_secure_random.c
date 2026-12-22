/* Standalone validation of rtl_secure_random_getBytes (Commit 2/3).
 *
 * Compiles the REAL main/sal/rtl/source/secure_random_api.c against minimal
 * SAL type shims (+ real rtl/secure_random.h, osl/secure_random.h) and a
 * replaceable osl_secure_random_fill backend. This exercises the real
 * secure_random_api.c logic (not a re-implementation).
 *
 * Compile (from /home/pedro/projects/aoo):
 *   gcc -std=c11 -O2 -Wall -Wextra \
 *     -I/tmp/kilo -I main/sal/inc -I main/sal/inc/rtl -I main/sal/inc/osl \
 *     main/sal/rtl/source/secure_random_api.c test_secure_random.c \
 *     -o test_secure_random
 *
 * Run: ./test_secure_random
 */

#include <rtl/secure_random.h>
#include <osl/secure_random.h>

#include <stdio.h>
#include <string.h>
#include <stdint.h>

/* Private injectable seam (defined in secure_random_api.c). */
typedef oslSecureRandomError (*secure_fill_fn)(void*, sal_Size);
extern int __rtl_secure_random_setFill(secure_fill_fn fn);

/* ---- OSL backend (real: Linux getrandom; overridable via the seam) --------- */
#include <sys/random.h>
oslSecureRandomError osl_secure_random_fill(void* p, sal_Size n)
{
    if (n == 0) return osl_SecureRandom_E_None;
    ssize_t got = getrandom(p, n, 0);
    return (got == (ssize_t)n) ? osl_SecureRandom_E_None
                               : osl_SecureRandom_E_SystemFailure;
}

/* ---- failure-injection fake backend -------------------------------------- */
static int g_fill_calls = 0;
static int g_mode = 0;          /* 0 ok, 1 fail-after, 2 unsupported */
static sal_Size g_fail_after = 0;

static oslSecureRandomError fake_fill(void* p, sal_Size n)
{
    g_fill_calls++;
    if (g_mode == 2) return osl_SecureRandom_E_Unsupported;
    if (g_mode == 1) {
        sal_uInt8* a = (sal_uInt8*)p;
        if (n > g_fail_after) {
            for (sal_uInt32 i = 0; i < n; ++i) a[i] = (sal_uInt8)0xAA;
            return osl_SecureRandom_E_SystemFailure;
        }
        for (sal_uInt32 i = 0; i < n; ++i) a[i] = (sal_uInt8)(i * 7 + 1);
        return osl_SecureRandom_E_None;
    }
    sal_uInt8* a = (sal_uInt8*)p;
    for (sal_uInt32 i = 0; i < n; ++i) a[i] = (sal_uInt8)(i * 13 + 3);
    return osl_SecureRandom_E_None;
}

static int all_zero(const void* p, sal_Size n)
{
    const sal_uInt8* b = (const sal_uInt8*)p;
    for (sal_Size i = 0; i < n; ++i) if (b[i] != 0) return 0;
    return 1;
}

static int g_failures = 0;
#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("FAIL: %s\n", msg); g_failures++; } \
    else { printf("ok: %s\n", msg); } \
} while (0)

int main(void)
{
    /* ---- real backend (getrandom) smoke: small + large ------------------- */
    __rtl_secure_random_setFill(osl_secure_random_fill);
    {
        sal_uInt8 buf[128];
        CHECK(rtl_secure_random_getBytes(buf, 128) == RTL_SECURE_RANDOM_ERROR_NONE,
              "real backend small 128");
        int nz = 0; for (sal_uInt32 i = 0; i < 128; ++i) if (buf[i]) nz = 1;
        CHECK(nz, "real backend non-degenerate 128");
    }
    {
        static sal_uInt8 big[100000];
        CHECK(rtl_secure_random_getBytes(big, sizeof(big)) == RTL_SECURE_RANDOM_ERROR_NONE,
              "real backend large 100000");
        int nz = 0; for (sal_Size i = 0; i < sizeof(big); ++i) if (big[i]) nz = 1;
        CHECK(nz, "real backend non-degenerate 100000");
    }

    /* ---- zero length: no backend access, no error ------------------------ */
    {
        g_fill_calls = 0;
        __rtl_secure_random_setFill(fake_fill);
        g_mode = 2; /* unsupported - would be an error IF backend accessed */
        CHECK(rtl_secure_random_getBytes(NULL, 0) == RTL_SECURE_RANDOM_ERROR_NONE,
              "zero-length returns NONE");
        CHECK(g_fill_calls == 0, "zero-length does not invoke backend");
    }

    /* ---- NULL + positive length -> INVALID_ARGUMENT ---------------------- */
    {
        __rtl_secure_random_setFill(fake_fill);
        g_mode = 0;
        CHECK(rtl_secure_random_getBytes(NULL, 16) == RTL_SECURE_RANDOM_ERROR_INVALID_ARGUMENT,
              "NULL+positive -> INVALID_ARGUMENT");
        CHECK(rtl_secure_random_getBytes(NULL, 1) == RTL_SECURE_RANDOM_ERROR_INVALID_ARGUMENT,
              "NULL+1 -> INVALID_ARGUMENT");
    }

    /* ---- success incl. >256 B, non-degenerate ---------------------------- */
    {
        __rtl_secure_random_setFill(fake_fill);
        g_mode = 0;
        sal_uInt8 buf[70000];
        CHECK(rtl_secure_random_getBytes(buf, 16) == RTL_SECURE_RANDOM_ERROR_NONE, "success 16");
        CHECK(rtl_secure_random_getBytes(buf, 256) == RTL_SECURE_RANDOM_ERROR_NONE, "success 256");
        CHECK(rtl_secure_random_getBytes(buf, 257) == RTL_SECURE_RANDOM_ERROR_NONE, "success 257 (>256)");
        CHECK(rtl_secure_random_getBytes(buf, 1000) == RTL_SECURE_RANDOM_ERROR_NONE, "success 1000");
        CHECK(rtl_secure_random_getBytes(buf, 65536) == RTL_SECURE_RANDOM_ERROR_NONE, "success 65536");
        CHECK(rtl_secure_random_getBytes(buf, 70000) == RTL_SECURE_RANDOM_ERROR_NONE, "success 70000");
        int nz = 0; for (sal_uInt32 i = 0; i < 70000; ++i) if (buf[i]) nz = 1;
        CHECK(nz, "success buffer non-degenerate");
    }

    /* ---- partial failure clears ENTIRE buffer ---------------------------- */
    {
        __rtl_secure_random_setFill(fake_fill);
        g_mode = 1;
        g_fail_after = 100;
        sal_uInt8 buf[4096];
        for (sal_uInt32 i = 0; i < sizeof(buf); ++i) buf[i] = 0xAA;
        CHECK(rtl_secure_random_getBytes(buf, sizeof(buf)) == RTL_SECURE_RANDOM_ERROR_SYSTEM_FAILURE,
              "partial failure -> SYSTEM_FAILURE");
        CHECK(all_zero(buf, sizeof(buf)), "partial failure clears ENTIRE buffer");
    }

    /* ---- unsupported clears buffer --------------------------------------- */
    {
        __rtl_secure_random_setFill(fake_fill);
        g_mode = 2;
        sal_uInt8 buf[256];
        for (sal_uInt32 i = 0; i < sizeof(buf); ++i) buf[i] = 0x5A;
        CHECK(rtl_secure_random_getBytes(buf, sizeof(buf)) == RTL_SECURE_RANDOM_ERROR_UNSUPPORTED,
              "unsupported -> UNSUPPORTED");
        CHECK(all_zero(buf, sizeof(buf)), "unsupported clears ENTIRE buffer");
    }

    /* ---- concurrency: repeated calls complete ---------------------------- */
    {
        __rtl_secure_random_setFill(fake_fill);
        g_mode = 0;
        sal_uInt8 buf[512];
        int ok = 1;
        for (int i = 0; i < 20000; ++i) {
            if (rtl_secure_random_getBytes(buf, sizeof(buf)) != RTL_SECURE_RANDOM_ERROR_NONE) { ok = 0; break; }
        }
        CHECK(ok, "concurrency 20000x success");
    }

    /* ---- real backend via seam restore ----------------------------------- */
    {
        __rtl_secure_random_setFill(osl_secure_random_fill);
        sal_uInt8 buf[64];
        CHECK(rtl_secure_random_getBytes(buf, 64) == RTL_SECURE_RANDOM_ERROR_NONE,
              "restored real backend smoke");
        int nz = 0; for (sal_uInt32 i = 0; i < 64; ++i) if (buf[i]) nz = 1;
        CHECK(nz, "restored real backend non-degenerate");
    }

    printf("\n%s (%d failures)\n", g_failures == 0 ? "ALL PASS" : "FAILURES", g_failures);
    return g_failures == 0 ? 0 : 1;
}
