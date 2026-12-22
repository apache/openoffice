/**************************************************************
 *
 * Licensed to the Apache Software Foundation (ASF) under one
 * or more contributor license agreements.  See the NOTICE file
 * distributed with this work for additional information
 * regarding copyright ownership.  The ASF licenses this file
 * to you under the Apache License, Version 2.0 (the
 * "License"); you may not use this file except in compliance
 * with the License.  You may obtain a copy of the License at
 *
 *   http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing,
 * software distributed under the License is distributed on an
 * "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY
 * KIND, either express or implied.  See the License for the
 * specific language governing permissions and limitations
 * under the License.
 *
 *************************************************************/

// MARKER(update_precomp.py): autogen include statement, do not remove
#include "precompiled_sal.hxx"

// Deterministic / internal test for the streaming rtl random pool and the
// private SHA-256. This target compiles random.c + sha256.c together with this
// test so it can use the private test hook (__rtl_random_setTestSeed) and the
// private SHA-256 WITHOUT exporting them in the public ABI. Not part of the
// shared-library public API.
//
// Build: see makefile entry (compiles random.c, sha256.c, and this test).

#include <gtest/gtest.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

// Private test hook (declared in the private header next to random.c). Included
// by relative path so it resolves without needing sal/rtl/source on the include
// path. (The header is C++-safe; it has extern "C" guards.)
#include "../../../rtl/source/random_test_hook.h"

// Private SHA-256 interface (private to sal/rtl; internal to this target).
#include "../../../rtl/source/sha256.h"

// NOTE: do NOT #include random.c/sha256.c here. This .cxx is compiled as C++,
// and including the C implementations would mis-handle their C declarations
// (e.g. SAL_THROW_EXTERN_C = throw()). Instead this target compiles random.c
// and sha256.c separately (as C) and links them, so the private hook/SHA-256
// symbols resolve from those objects without exporting them in the public ABI.
// See makefile.mk APP2OBJS.

class StreamingDeterministic : public ::testing::Test
{
};

// FIPS 180-4 known-answer vectors for the private SHA-256.
static std::string toHex(const unsigned char* d)
{
    char h[65];
    for (int i = 0; i < 32; ++i) std::sprintf(h + i * 2, "%02x", d[i]);
    h[64] = 0;
    return std::string(h);
}

TEST(Sha256, KnownAnswerVectors)
{
    unsigned char digest[32];

    rtl_sha256(reinterpret_cast<const unsigned char*>(""), 0, digest);
    EXPECT_EQ("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", toHex(digest));

    rtl_sha256(reinterpret_cast<const unsigned char*>("abc"), 3, digest);
    EXPECT_EQ("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", toHex(digest));

    const char* v = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    rtl_sha256(reinterpret_cast<const unsigned char*>(v), 56, digest);
    EXPECT_EQ("248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1", toHex(digest));
}

TEST(Sha256, IncrementalMatchesOneShot)
{
    unsigned char buf[200];
    for (size_t i = 0; i < sizeof(buf); ++i) buf[i] = (unsigned char)(i * 7 + 3);

    unsigned char one[32];
    rtl_sha256(buf, sizeof(buf), one);

    rtl_sha256_ctx ctx;
    rtl_sha256_init(&ctx);
    const size_t chunks[] = { 1, 3, 63, 64, 65, 127, 128 };
    size_t off = 0; unsigned ci = 0;
    while (off < sizeof(buf)) {
        size_t c = chunks[ci % sizeof(chunks)];
        if (off + c > sizeof(buf)) c = sizeof(buf) - off;
        rtl_sha256_update(&ctx, buf + off, c);
        off += c; ++ci;
    }
    unsigned char inc[32];
    rtl_sha256_final(&ctx, inc);
    EXPECT_EQ(0, std::memcmp(one, inc, 32));
}

TEST(Sha256, IncrementalAllBoundaries)
{
    for (size_t n = 0; n < 300; ++n) {
        unsigned char* b = new unsigned char[n > 0 ? n : 1];
        for (size_t i = 0; i < n; ++i) b[i] = (unsigned char)(i * 31 + 7);
        unsigned char one[32], inc[32];
        rtl_sha256(b, n, one);
        rtl_sha256_ctx ctx;
        rtl_sha256_init(&ctx);
        size_t off = 0;
        while (off < n) { size_t c = (n - off > 50) ? 50 : (n - off); rtl_sha256_update(&ctx, b + off, c); off += c; }
        rtl_sha256_final(&ctx, inc);
        EXPECT_EQ(0, std::memcmp(one, inc, 32)) << "n=" << n;
        delete[] b;
    }
}

TEST(Streaming, DeterministicSeedingMatches)
{
    rtlRandomPool p1 = rtl_random_createPool();
    rtlRandomPool p2 = rtl_random_createPool();
    ASSERT_NE(nullptr, p1);
    ASSERT_NE(nullptr, p2);

    ASSERT_EQ(1, __rtl_random_setTestSeed(p1, 0x12345678));
    ASSERT_EQ(1, __rtl_random_setTestSeed(p2, 0x12345678));

    for (int round = 0; round < 5; ++round) {
        unsigned char x[64], y[64];
        ASSERT_EQ(rtl_Random_E_None, rtl_random_getBytes(p1, x, sizeof(x)));
        ASSERT_EQ(rtl_Random_E_None, rtl_random_getBytes(p2, y, sizeof(y)));
        EXPECT_EQ(0, std::memcmp(x, y, sizeof(x))) << "round " << round;
    }

    rtl_random_destroyPool(p1);
    rtl_random_destroyPool(p2);
}

TEST(Streaming, MixDeterministicAndDiffers)
{
    rtlRandomPool p1 = rtl_random_createPool();
    rtlRandomPool p2 = rtl_random_createPool();
    ASSERT_NE(nullptr, p1);
    ASSERT_NE(nullptr, p2);
    ASSERT_EQ(1, __rtl_random_setTestSeed(p1, 0xaaaa));
    ASSERT_EQ(1, __rtl_random_setTestSeed(p2, 0xaaaa));

    unsigned char a[32], b[32];
    rtl_random_getBytes(p1, a, sizeof(a));
    rtl_random_getBytes(p2, b, sizeof(b));
    EXPECT_EQ(0, std::memcmp(a, b, sizeof(a)));

    rtl_random_addBytes(p1, "seed", 4);
    unsigned char mixed[32], cont[32];
    rtl_random_getBytes(p1, mixed, sizeof(mixed));
    rtl_random_getBytes(p2, cont, sizeof(cont));
    EXPECT_NE(0, std::memcmp(mixed, cont, sizeof(mixed)))
        << "addBytes did not change subsequent output";
}

TEST(Streaming, SeedZeroProducesNonDegenerateOutput)
{
    rtlRandomPool p = rtl_random_createPool();
    ASSERT_NE(nullptr, p);
    ASSERT_EQ(1, __rtl_random_setTestSeed(p, 0));
    unsigned char buf[128];
    ASSERT_EQ(rtl_Random_E_None, rtl_random_getBytes(p, buf, sizeof(buf)));
    bool nonzero = false;
    for (size_t i = 0; i < sizeof(buf); ++i) if (buf[i]) { nonzero = true; break; }
    EXPECT_TRUE(nonzero);
    rtl_random_destroyPool(p);
}

/* Concurrent access to the general-purpose pool: each thread owns its own
 * pool (different-pool access) and all threads share one pool (same-pool
 * access). Each pool is internally mutex-protected, so concurrent callers
 * must neither crash nor observe corrupted state. */
TEST(Streaming, ConcurrencySameAndDifferentPool)
{
    const int nThreads = 8;
    const int nIter    = 1000;

    /* Different pools: every thread drives its own pool. */
    std::vector<std::thread> threads;
    threads.reserve(nThreads);
    for (int t = 0; t < nThreads; ++t)
    {
        threads.emplace_back([&](){
            rtlRandomPool p = rtl_random_createPool();
            ASSERT_NE(nullptr, p);
            for (int i = 0; i < nIter; ++i)
            {
                unsigned char b[32];
                ASSERT_EQ(rtl_Random_E_None, rtl_random_getBytes(p, b, sizeof(b)));
            }
            rtl_random_destroyPool(p);
        });
    }
    for (auto& t : threads) t.join();

    /* Same pool: all threads share a single pool (mutex serializes access). */
    rtlRandomPool shared = rtl_random_createPool();
    ASSERT_NE(nullptr, shared);
    threads.clear();
    for (int t = 0; t < nThreads; ++t)
    {
        threads.emplace_back([&](){
            for (int i = 0; i < nIter; ++i)
            {
                unsigned char b[32];
                ASSERT_EQ(rtl_Random_E_None, rtl_random_getBytes(shared, b, sizeof(b)));
            }
        });
    }
    for (auto& t : threads) t.join();
    rtl_random_destroyPool(shared);
}

int main(int argc, char **argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
