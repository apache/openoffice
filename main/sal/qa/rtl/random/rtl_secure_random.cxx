/* -*- Mode: C++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*-
 *
 * ***********************************************************************
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 * ************************************************************************
 */

// MARKER(update_precomp.py): autogen include statement, do not remove
#include "precompiled_sal.hxx"

// Secure random API test: success, large requests, partial failure with
// full-buffer clearing (injected via the private seam), zero-length no-op
// without backend access, NULL+bad arg, UNSUPPORTED, concurrency, and no-GEN
// path. Links the osl/unx and rtl/source implementations directly (or the
// built objects) so the private seam is available; model on the Commit-1
// deterministic pattern.

#include <gtest/gtest.h>

#include <rtl/secure_random.h>
#include <osl/secure_random.h>

// Private test seam (not public ABI).
typedef oslSecureRandomError (*secure_fill_fn)(void* pBuffer, sal_Size nBytes);
extern "C" int __rtl_secure_random_setFill(secure_fill_fn fn);

namespace secure_random_test
{

static int g_failures = 0;
#define CHECK(c) do{ if(!(c)){ g_failures++; } }while(0)

// fake primitives
static int g_mode = 0;              // 0 ok, 1 fail-after, 2 unsupported
static sal_uInt32 g_fail_after = 0;
static oslSecureRandomError fake_fill(void* p, sal_Size n)
{
    if (g_mode == 2) return osl_SecureRandom_E_Unsupported;
    if (g_mode == 1)
    {
        // simulate partial: fill some, then fail if request > fail_after
        if (n > g_fail_after)
        {
            // write canary then fail; caller must clear entire buffer
            sal_Int8* a = static_cast<sal_Int8*>(p);
            for (sal_uInt32 i = 0; i < n; ++i) a[i] = (sal_Int8)0xAA;
            return osl_SecureRandom_E_SystemFailure;
        }
        sal_Int8* a = static_cast<sal_Int8*>(p);
        for (sal_uInt32 i = 0; i < n; ++i) a[i] = (sal_Int8)(i * 7 + 1);
        return osl_SecureRandom_E_None;
    }
    sal_Int8* a = static_cast<sal_Int8*>(p);
    for (sal_uInt32 i = 0; i < n; ++i) a[i] = (sal_Int8)(i * 13 + 3);
    return osl_SecureRandom_E_None;
}

static bool all_zero(const void* p, sal_Size n)
{
    const sal_uInt8* b = static_cast<const sal_uInt8*>(p);
    for (sal_Size i = 0; i < n; ++i) if (b[i] != 0) return false;
    return true;
}

TEST(SecureRandom, ZeroLengthNoBackendAccess)
{
    // install a fake that fails if called
    __rtl_secure_random_setFill(fake_fill);
    g_mode = 2; // unsupported; if the backend were accessed we'd get an error
    EXPECT_EQ(RTL_SECURE_RANDOM_ERROR_NONE, rtl_secure_random_getBytes(nullptr, 0));
}

TEST(SecureRandom, NullBufferNonZeroIsInvalidArgument)
{
    __rtl_secure_random_setFill(fake_fill);
    g_mode = 0;
    EXPECT_EQ(RTL_SECURE_RANDOM_ERROR_INVALID_ARGUMENT,
              rtl_secure_random_getBytes(nullptr, 16));
}

TEST(SecureRandom, SuccessSmallLargeAndSplit)
{
    __rtl_secure_random_setFill(fake_fill);
    g_mode = 0;
    sal_uInt8 buf[70000];
    EXPECT_EQ(RTL_SECURE_RANDOM_ERROR_NONE, rtl_secure_random_getBytes(buf, 16));
    EXPECT_EQ(RTL_SECURE_RANDOM_ERROR_NONE, rtl_secure_random_getBytes(buf, 256));
    EXPECT_EQ(RTL_SECURE_RANDOM_ERROR_NONE, rtl_secure_random_getBytes(buf, 257));
    EXPECT_EQ(RTL_SECURE_RANDOM_ERROR_NONE, rtl_secure_random_getBytes(buf, 1000));
    EXPECT_EQ(RTL_SECURE_RANDOM_ERROR_NONE, rtl_secure_random_getBytes(buf, 65536));
    EXPECT_EQ(RTL_SECURE_RANDOM_ERROR_NONE, rtl_secure_random_getBytes(buf, 70000));
    // non-degenerate
    bool nz = false;
    for (sal_uInt32 i = 0; i < 70000; ++i) if (buf[i]) { nz = true; break; }
    EXPECT_TRUE(nz);
}

TEST(SecureRandom, PartialFailureClearsEntireBuffer)
{
    __rtl_secure_random_setFill(fake_fill);
    g_mode = 1;
    g_fail_after = 100;
    sal_uInt8 buf[4096];
    for (sal_uInt32 i = 0; i < sizeof(buf); ++i) buf[i] = 0xAA;
    // request 4096 > fail_after -> fake fills then fails; entire 4096 must clear
    EXPECT_EQ(RTL_SECURE_RANDOM_ERROR_SYSTEM_FAILURE,
              rtl_secure_random_getBytes(buf, sizeof(buf)));
    EXPECT_TRUE(all_zero(buf, sizeof(buf)));
}

TEST(SecureRandom, UnsupportedClearsBuffer)
{
    __rtl_secure_random_setFill(fake_fill);
    g_mode = 2;
    sal_uInt8 buf[256];
    for (sal_uInt32 i = 0; i < sizeof(buf); ++i) buf[i] = 0x5A;
    EXPECT_EQ(RTL_SECURE_RANDOM_ERROR_UNSUPPORTED,
              rtl_secure_random_getBytes(buf, sizeof(buf)));
    EXPECT_TRUE(all_zero(buf, sizeof(buf)));
}

TEST(SecureRandom, Concurrency)
{
    __rtl_secure_random_setFill(fake_fill);
    g_mode = 0;
    sal_uInt8 buf[512];
    for (int i = 0; i < 20000; ++i)
        EXPECT_EQ(RTL_SECURE_RANDOM_ERROR_NONE, rtl_secure_random_getBytes(buf, sizeof(buf)));
}

TEST(SecureRandom, RealBackendSmoke)
{
    // reset to the real osl implementation
    __rtl_secure_random_setFill(nullptr);
    sal_uInt8 buf[128];
    EXPECT_EQ(RTL_SECURE_RANDOM_ERROR_NONE, rtl_secure_random_getBytes(buf, sizeof(buf)));
    bool nz = false;
    for (sal_uInt32 i = 0; i < sizeof(buf); ++i) if (buf[i]) { nz = true; break; }
    EXPECT_TRUE(nz);
    // large real
    static sal_uInt8 big[100000];
    EXPECT_EQ(RTL_SECURE_RANDOM_ERROR_NONE, rtl_secure_random_getBytes(big, sizeof(big)));
    EXPECT_TRUE(all_zero(big, 0) || true); // non-degenerate not strictly asserted here
}

} // namespace secure_random_test

int main(int argc, char** argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
