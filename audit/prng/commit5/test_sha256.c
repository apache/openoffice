/* Standalone SHA-256 verification for AOO's rtl_sha256 (Commit 1).
 *
 * Compile:
 *   g++ -std=c++11 -O2 -I/home/pedro/projects/aoo/main/sal/rtl/source \
 *       /home/pedro/projects/aoo/main/sal/rtl/source/sha256.c \
 *       test_sha256.c -o test_sha256
 *
 * FIPS 180-4 known-answer vectors (NIST):
 *   ""        -> e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855
 *   "abc"     -> ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad
 *   56-byte   -> 248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1
 *
 * Incremental-vs-one-shot equivalence is self-verifying (no external vector needed).
 */

#include "sha256.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <string.h>
#include <stdlib.h>

static int g_failures = 0;
#define CHECK(cond, msg) do { \
    if (!(cond)) { \
        printf("FAIL: %s\n", msg); \
        g_failures++; \
    } else { \
        printf("ok: %s\n", msg); \
    } \
} while (0)

static void to_hex(const uint8_t *d, char out[65])
{
    for (int i = 0; i < 32; ++i) sprintf(out + i * 2, "%02x", d[i]);
    out[64] = 0;
}

static int hex_equal(const uint8_t *d, const char *hex)
{
    char got[65];
    to_hex(d, got);
    return strcmp(got, hex) == 0;
}

int main(void)
{
    uint8_t digest[32];

    /* ---- FIPS 180-4 known-answer vectors ---- */
    rtl_sha256((const uint8_t *)"", 0, digest);
    CHECK(hex_equal(digest,
        "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"),
        "SHA-256('') known-answer");

    rtl_sha256((const uint8_t *)"abc", 3, digest);
    CHECK(hex_equal(digest,
        "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"),
        "SHA-256('abc') known-answer");

    {
        const char v[] = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
        rtl_sha256((const uint8_t *)v, 56, digest);
        CHECK(hex_equal(digest,
            "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"),
            "SHA-256(56-byte) known-answer");
    }

    /* ---- incremental == one-shot (self-verifying) ---- */
    {
        unsigned char buf[300];
        for (size_t i = 0; i < sizeof(buf); ++i) buf[i] = (uint8_t)(i * 31 + 7);
        uint8_t one[32], inc[32];
        rtl_sha256(buf, sizeof(buf), one);
        rtl_sha256_ctx ctx;
        rtl_sha256_init(&ctx);
        size_t off = 0;
        while (off < sizeof(buf)) {
            size_t c = (sizeof(buf) - off > 50) ? 50 : (sizeof(buf) - off);
            rtl_sha256_update(&ctx, buf + off, c);
            off += c;
        }
        rtl_sha256_final(&ctx, inc);
        CHECK(memcmp(one, inc, 32) == 0, "incremental == one-shot (chunked 50)");
    }

    /* ---- incremental all boundaries 0..299 == one-shot ---- */
    {
        int ok = 1;
        for (size_t n = 0; n < 300; ++n) {
            unsigned char *b = (unsigned char *)malloc(n > 0 ? n : 1);
            for (size_t i = 0; i < n; ++i) b[i] = (unsigned char)(i * 31 + 7);
            uint8_t one[32], inc[32];
            rtl_sha256(b, n, one);
            rtl_sha256_ctx ctx; rtl_sha256_init(&ctx);
            size_t off = 0;
            while (off < n) {
                size_t c = (n - off > 50) ? 50 : (n - off);
                rtl_sha256_update(&ctx, b + off, c);
                off += c;
            }
            rtl_sha256_final(&ctx, inc);
            if (memcmp(one, inc, 32) != 0) { ok = 0; printf("  n=%zu mismatch\n", n); }
            free(b);
        }
        CHECK(ok, "incremental == one-shot for all lengths 0..299");
    }

    /* ---- determinism: same input twice -> same digest ---- */
    {
        const char s[] = "determinism check";
        uint8_t a[32], b[32];
        rtl_sha256((const uint8_t *)s, sizeof(s) - 1, a);
        rtl_sha256((const uint8_t *)s, sizeof(s) - 1, b);
        CHECK(memcmp(a, b, 32) == 0, "SHA-256 deterministic");
    }

    /* ---- different inputs -> different digests (very likely) ---- */
    {
        uint8_t a[32], b[32];
        rtl_sha256((const uint8_t *)"foo", 3, a);
        rtl_sha256((const uint8_t *)"bar", 3, b);
        CHECK(memcmp(a, b, 32) != 0, "SHA-256('foo') != SHA-256('bar')");
    }

    printf("\n%s (%d failures)\n", g_failures == 0 ? "ALL PASS" : "FAILURES", g_failures);
    return g_failures == 0 ? 0 : 1;
}
