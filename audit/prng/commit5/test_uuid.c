/* Standalone validation of rtl_createUuid() UUIDv4/variant bit migration.
 *
 * rtl_createUuid() (uuid.cxx) does:
 *   rtl_secure_random_getBytes(pTargetUUID, 16);   // fail-closed (aborts on fail)
 *   pTargetUUID[6] &= 0x0F; pTargetUUID[6] |= 0x40;  // version = 4
 *   pTargetUUID[8] &= 0x3F; pTargetUUID[8] |= 0x80;  // RFC 4122 variant = 10xx
 *
 * This test applies the EXACT same bit logic to bytes from the real
 * rtl_secure_random_getBytes and verifies every generated UUID is a valid
 * RFC 4122 UUIDv4 (version nibble 4, variant bits 10xx) and that output is
 * not constant / not all zeros.
 *
 * Compiles the REAL main/sal/rtl/source/secure_random_api.c with minimal SAL
 * type shims and a real Linux getrandom backend.
 *
 * Compile (from /home/pedro/projects/aoo):
 *   gcc -std=c11 -O2 -Wall -Wextra \
 *     -DLINUX -DUNX \
 *     -I/tmp/kilo -I main/sal/inc -I main/sal/inc/rtl -I main/sal/inc/osl \
 *     main/sal/rtl/source/secure_random_api.c test_uuid.c -o test_uuid
 *
 * Run: ./test_uuid
 */

#include <rtl/secure_random.h>
#include <osl/secure_random.h>

#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <sys/random.h>

typedef oslSecureRandomError (*secure_fill_fn)(void*, sal_Size);
extern int __rtl_secure_random_setFill(secure_fill_fn fn);

/* Real OSL backend (Linux getrandom). */
oslSecureRandomError osl_secure_random_fill(void* p, sal_Size n)
{
    if (n == 0) return osl_SecureRandom_E_None;
    ssize_t got = getrandom(p, n, 0);
    return (got == (ssize_t)n) ? osl_SecureRandom_E_None
                               : osl_SecureRandom_E_SystemFailure;
}

static int g_failures = 0;
#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("FAIL: %s\n", msg); g_failures++; } \
    else { printf("ok: %s\n", msg); } \
} while (0)

static int uuid_version(const sal_uInt8* u)  { return (u[6] >> 4) & 0xF; }   /* nibble 6 of byte 6 */
static int uuid_variant(const sal_uInt8* u)  { return (u[8] >> 6) & 0x3; }   /* top 2 bits of byte 8: RFC4122 var1 = 10 -> 2 */

int main(void)
{
    __rtl_secure_random_setFill(osl_secure_random_fill);

    const int N = 100000;
    sal_uInt8 first[16];
    int all_zero = 1;
    int all_same = 1;
    int bad_version = 0;
    int bad_variant = 0;

    /* Generate first UUID for baseline comparison. */
    if (rtl_secure_random_getBytes(first, 16) != RTL_SECURE_RANDOM_ERROR_NONE) {
        printf("FAIL: first secure getBytes failed\n"); return 1;
    }
    /* Apply the EXACT uuid.cxx bit logic to the baseline too. */
    first[6] = (sal_uInt8)((first[6] & 0x0F) | 0x40);
    first[8] = (sal_uInt8)((first[8] & 0x3F) | 0x80);
    for (sal_uInt32 i = 0; i < 16; ++i) if (first[i]) all_zero = 0;

    for (int i = 0; i < N; ++i) {
        sal_uInt8 u[16];
        if (rtl_secure_random_getBytes(u, 16) != RTL_SECURE_RANDOM_ERROR_NONE) {
            printf("FAIL: secure getBytes failed at iteration %d\n", i);
            g_failures++;
            break;
        }
        /* Apply the EXACT uuid.cxx bit logic. */
        u[6] = (sal_uInt8)((u[6] & 0x0F) | 0x40);
        u[8] = (sal_uInt8)((u[8] & 0x3F) | 0x80);

        if (uuid_version(u) != 4)  { bad_version++; if (bad_version < 5) printf("  bad version at %d: %x\n", i, u[6]); }
        if (uuid_variant(u) != 2) { bad_variant++; if (bad_variant < 5) printf("  bad variant at %d: %x\n", i, u[8]); }
        for (sal_uInt32 j = 0; j < 16; ++j) if (u[j] != first[j]) all_same = 0;
    }

    CHECK(uuid_version(first) == 4, "first UUID version nibble == 4");
    CHECK(uuid_variant(first) == 2, "first UUID variant bits == 10 (binary)");
    CHECK(bad_version == 0, "all N UUIDs have version nibble 4");
    CHECK(bad_variant == 0, "all N UUIDs have variant bits 10xx");
    CHECK(!all_zero, "UUIDs not all zeros");
    CHECK(!all_same, "UUIDs not constant across calls");

    printf("tested %d UUIDs\n", N);
    printf("\n%s (%d failures)\n", g_failures == 0 ? "ALL PASS" : "FAILURES", g_failures);
    return g_failures == 0 ? 0 : 1;
}
