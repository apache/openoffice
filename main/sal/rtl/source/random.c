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




#define _RTL_RANDOM_C_ "$Revision$"

#include <sal/types.h>
#include <osl/thread.h>
#include <osl/time.h>
#include <osl/mutex.h>
#include <rtl/alloc.h>
#include <rtl/random.h>

#include "sha256.h"

#include <string.h>
#include <stdint.h>

/*========================================================================
 *
 * rtlRandom internals: streaming xoshiro256** pool.
 *
 * Replaces the former MD5-hash + 1023-byte buffer pool. Creation is cheap
 * (seed a 256-bit state); getBytes emits xoshiro256** output directly;
 * addBytes mixes caller bytes into the state via a SHA-256 diffusion step
 * (mixing only - it does not make the generator cryptographic).
 *
 * Each pool has independent state protected by its own mutex: concurrent
 * operations on different pools are independent and same-pool get/add are
 * serialized. No process-global mutable PRNG state.
 *
 *======================================================================*/

typedef struct xoshiro256ss_st
{
    sal_uInt64 m_s[4];
} Xoshiro256ss;

typedef struct random_pool_impl_st
{
    oslMutex     m_hMutex;        /* protects m_state / m_nMixCounter / test seed */
    Xoshiro256ss m_state;         /* 256-bit generator state (non-zero) */
    sal_uInt64   m_nMixCounter;   /* incremented per addBytes (domain separation) */
    sal_uInt64   m_nTestSeed;     /* deterministic test-only seed */
    sal_Bool     m_bTestSeeded;   /* use test seed instead of entropy */
} RandomPool_Impl;

/* splitmix64 (for seeding) */
static sal_uInt64 __rtl_splitmix64(sal_uInt64 *x)
{
    sal_uInt64 z = (*x += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

static sal_uInt64 __rtl_rotl64(sal_uInt64 x, int k)
{
    return (x << k) | (x >> (64 - k));
}

static sal_uInt64 __rtl_xoshiro256ss_next(Xoshiro256ss *s)
{
    sal_uInt64 result = __rtl_rotl64(s->m_s[1] * 5, 7) * 9;
    sal_uInt64 t = s->m_s[1] << 17;

    s->m_s[2] ^= s->m_s[0];
    s->m_s[3] ^= s->m_s[1];
    s->m_s[1] ^= s->m_s[2];
    s->m_s[0] ^= s->m_s[3];
    s->m_s[2] ^= t;
    s->m_s[3] = __rtl_rotl64(s->m_s[3], 45);

    return result;
}

static void __rtl_xoshiro256ss_seed(Xoshiro256ss *s, const sal_uInt64 seed[4])
{
    int i;
    sal_uInt64 x = 0x9e3779b97f4a7c15ULL;
    for (i = 0; i < 4; i++)
    {
        x ^= seed[i];
        s->m_s[i] = __rtl_splitmix64(&x);
    }
    if ((s->m_s[0] | s->m_s[1] | s->m_s[2] | s->m_s[3]) == 0)
        s->m_s[0] = 1;
}

static void __rtl_seed_from_digest(sal_uInt64 seed[4], const sal_uInt8 digest[32])
{
    int i;
    for (i = 0; i < 4; i++)
    {
        seed[i] = ((sal_uInt64)digest[i * 4] << 56) |
                  ((sal_uInt64)digest[i * 4 + 1] << 48) |
                  ((sal_uInt64)digest[i * 4 + 2] << 40) |
                  ((sal_uInt64)digest[i * 4 + 3] << 32) |
                  ((sal_uInt64)digest[i * 4 + 4] << 24) |
                  ((sal_uInt64)digest[i * 4 + 5] << 16) |
                  ((sal_uInt64)digest[i * 4 + 6] << 8) |
                  ((sal_uInt64)digest[i * 4 + 7]);
    }
}

/* Entropy for GEN seeding (non-CSPRNG; thread id + time + per-process counter).
   MIXED via SHA-256 below. */
static sal_uInt64 __rtl_next_entropy_u64(void)
{
    static sal_Int32 nCounter = 0; /* counter only, not PRNG state */
    oslThreadIdentifier id = osl_getThreadIdentifier(NULL);
    TimeValue tv;
    sal_uInt64 c = (sal_uInt64)(++nCounter) * 0x9e3779b97f4a7c15ULL;

    osl_getSystemTime(&tv);
    sal_uInt64 h = 0x9e3779b97f4a7c15ULL
                 ^ ((sal_uInt64)tv.Seconds * 0xbf58476d1ce4e5b9ULL)
                 ^ ((sal_uInt64)tv.Nanosec << 32)
                 ^ ((sal_uInt64)id << 17)
                 ^ c;
    h ^= h >> 30; h *= 0xbf58476d1ce4e5b9ULL;
    h ^= h >> 27; h *= 0x94d049bb133111ebULL;
    h ^= h >> 31;
    return h;
}

/* Hash four 64-bit inputs with SHA-256 and use the 32-byte digest as the seed. */
static void __rtl_make_seed(sal_uInt64 seed[4],
                            sal_uInt64 n0, sal_uInt64 n1,
                            sal_uInt64 n2, sal_uInt64 n3)
{
    sal_uInt8 in[32];
    sal_uInt8 digest[32];
    int i;
    sal_uInt64 v[4] = { n0, n1, n2, n3 };
    for (i = 0; i < 4; i++)
    {
        in[i * 8 + 0] = (sal_uInt8)(v[i] >> 56); in[i * 8 + 1] = (sal_uInt8)(v[i] >> 48);
        in[i * 8 + 2] = (sal_uInt8)(v[i] >> 40); in[i * 8 + 3] = (sal_uInt8)(v[i] >> 32);
        in[i * 8 + 4] = (sal_uInt8)(v[i] >> 24); in[i * 8 + 5] = (sal_uInt8)(v[i] >> 16);
        in[i * 8 + 6] = (sal_uInt8)(v[i] >> 8);  in[i * 8 + 7] = (sal_uInt8)(v[i]);
    }
    rtl_sha256(in, sizeof(in), digest);
    __rtl_seed_from_digest(seed, digest);
}

static sal_Bool __rtl_random_initPool(RandomPool_Impl *pImpl)
{
    sal_uInt64 seed[4];

    if (pImpl->m_bTestSeeded)
    {
        seed[0] = pImpl->m_nTestSeed;
        seed[1] = pImpl->m_nTestSeed ^ 0xa5a5a5a5a5a5a5a5ULL;
        seed[2] = pImpl->m_nTestSeed ^ 0x5a5a5a5a5a5a5a5aULL;
        seed[3] = pImpl->m_nTestSeed ^ 0x3c3c3c3c3c3c3c3cULL;
    }
    else
    {
        __rtl_make_seed(seed,
                        __rtl_next_entropy_u64(),
                        __rtl_next_entropy_u64(),
                        __rtl_next_entropy_u64(),
                        __rtl_next_entropy_u64());
    }

    __rtl_xoshiro256ss_seed(&pImpl->m_state, seed);
    pImpl->m_nMixCounter = 0;
    return sal_True;
}

/* Mix input into the state via SHA-256. Caller holds the lock. */
static void __rtl_random_mixPool(RandomPool_Impl *pImpl,
                                 const sal_uInt8 *pBuffer, sal_Size nBufLen)
{
    rtl_sha256_ctx ctx;
    sal_uInt64 counter = pImpl->m_nMixCounter;
    sal_uInt64 len64 = (sal_uInt64)nBufLen;
    sal_uInt8 digest[32];
    sal_uInt64 seed[4];
    sal_uInt8 buf[8];
    sal_uInt64 v;
    int i, k;

    rtl_sha256_init(&ctx);

    /* state words (little-endian) */
    for (i = 0; i < 4; i++)
    {
        v = pImpl->m_state.m_s[i];
        for (k = 0; k < 8; k++) buf[k] = (sal_uInt8)((v >> (k * 8)) & 0xFF);
        rtl_sha256_update(&ctx, buf, 8);
    }
    /* counter (little-endian) */
    for (k = 0; k < 8; k++) buf[k] = (sal_uInt8)((counter >> (k * 8)) & 0xFF);
    rtl_sha256_update(&ctx, buf, 8);
    /* length (little-endian) */
    for (k = 0; k < 8; k++) buf[k] = (sal_uInt8)((len64 >> (k * 8)) & 0xFF);
    rtl_sha256_update(&ctx, buf, 8);
    /* data */
    if (nBufLen > 0)
        rtl_sha256_update(&ctx, pBuffer, nBufLen);

    rtl_sha256_final(&ctx, digest);
    __rtl_seed_from_digest(seed, digest);

    /* non-zero state guarantee: re-mix with a bumped counter if zero */
    if ((seed[0] | seed[1] | seed[2] | seed[3]) == 0)
    {
        counter = pImpl->m_nMixCounter + 1;
        rtl_sha256_init(&ctx);
        for (i = 0; i < 4; i++)
        {
            v = pImpl->m_state.m_s[i];
            for (k = 0; k < 8; k++) buf[k] = (sal_uInt8)((v >> (k * 8)) & 0xFF);
            rtl_sha256_update(&ctx, buf, 8);
        }
        for (k = 0; k < 8; k++) buf[k] = (sal_uInt8)((counter >> (k * 8)) & 0xFF);
        rtl_sha256_update(&ctx, buf, 8);
        for (k = 0; k < 8; k++) buf[k] = (sal_uInt8)((len64 >> (k * 8)) & 0xFF);
        rtl_sha256_update(&ctx, buf, 8);
        if (nBufLen > 0)
            rtl_sha256_update(&ctx, pBuffer, nBufLen);
        rtl_sha256_final(&ctx, digest);
        __rtl_seed_from_digest(seed, digest);
    }

    for (i = 0; i < 4; i++)
        pImpl->m_state.m_s[i] = seed[i];

    pImpl->m_nMixCounter = counter + 1;
}

/* Emit nBufLen bytes. Caller holds the lock. */
static void __rtl_random_readPool(RandomPool_Impl *pImpl, sal_uInt8 *pBuffer, sal_Size nBufLen)
{
    sal_Size i = 0;
    while (i < nBufLen)
    {
        sal_uInt64 v = __rtl_xoshiro256ss_next(&pImpl->m_state);
        sal_Size chunk = nBufLen - i;
        sal_uInt8 b[8];
        int k;
        if (chunk > 8) chunk = 8;
        for (k = 0; k < 8; k++) b[k] = (sal_uInt8)((v >> (k * 8)) & 0xFF);
        memcpy(pBuffer + i, b, chunk);
        i += chunk;
    }
}

/*========================================================================
 *
 * rtlRandom implementation.
 *
 *======================================================================*/
/*
 * rtl_random_createPool.
 */
rtlRandomPool SAL_CALL rtl_random_createPool (void)
{
    RandomPool_Impl *pImpl = (RandomPool_Impl*)NULL;
    pImpl = (RandomPool_Impl*)rtl_allocateZeroMemory (sizeof(RandomPool_Impl));
    if (pImpl)
    {
        pImpl->m_hMutex = osl_createMutex();
        if (!pImpl->m_hMutex)
        {
            rtl_freeZeroMemory (pImpl, sizeof(RandomPool_Impl));
            pImpl = (RandomPool_Impl*)NULL;
        }
        else if (!__rtl_random_initPool(pImpl))
        {
            osl_destroyMutex(pImpl->m_hMutex);
            rtl_freeZeroMemory (pImpl, sizeof(RandomPool_Impl));
            pImpl = (RandomPool_Impl*)NULL;
        }
    }
    return ((rtlRandomPool)pImpl);
}

/*
 * rtl_random_destroyPool.
 *
 * Contract: the caller must ensure no operation on the pool is in progress
 * (no concurrent getBytes/addBytes). The pool cannot defensively detect misuse
 * in general; documented caller responsibility.
 */
void SAL_CALL rtl_random_destroyPool (rtlRandomPool Pool)
{
	RandomPool_Impl *pImpl = (RandomPool_Impl *)Pool;
	if (pImpl)
	{
		osl_destroyMutex(pImpl->m_hMutex);
		rtl_freeZeroMemory (pImpl, sizeof (RandomPool_Impl));
	}
}

/*
 * rtl_random_addBytes.
 *
 * Mixes Buffer/Bytes into the pool state immediately via SHA-256 diffusion.
 * Null pool or null buffer (regardless of length) -> E_Argument, no state
 * change. A non-null buffer with Bytes == 0 is a successful no-op (no state
 * or counter change).
 */
rtlRandomError SAL_CALL rtl_random_addBytes (
	rtlRandomPool Pool, const void *Buffer, sal_Size Bytes)
{
	RandomPool_Impl *pImpl   = (RandomPool_Impl *)Pool;
	const sal_uInt8 *pBuffer = (const sal_uInt8 *)Buffer;

	if ((pImpl == NULL) || (pBuffer == NULL))
		return rtl_Random_E_Argument;

	if (osl_acquireMutex(pImpl->m_hMutex))
	{
		if (Bytes > 0)
			__rtl_random_mixPool(pImpl, pBuffer, Bytes);
		osl_releaseMutex(pImpl->m_hMutex);
	}
	return rtl_Random_E_None;
}

/*
 * rtl_random_getBytes.
 *
 * Emits Bytes random bytes from the streaming xoshiro256** state.
 * Null pool or null buffer -> E_Argument. Bytes == 0 is a successful no-op.
 */
rtlRandomError SAL_CALL rtl_random_getBytes (
	rtlRandomPool Pool, void *Buffer, sal_Size Bytes)
{
	RandomPool_Impl *pImpl   = (RandomPool_Impl *)Pool;
	sal_uInt8       *pBuffer = (sal_uInt8 *)Buffer;

	if ((pImpl == NULL) || (pBuffer == NULL))
		return rtl_Random_E_Argument;

	if (osl_acquireMutex(pImpl->m_hMutex))
	{
		if (Bytes > 0)
			__rtl_random_readPool(pImpl, pBuffer, Bytes);
		osl_releaseMutex(pImpl->m_hMutex);
	}
	return rtl_Random_E_None;
}

/*========================================================================
 *
 * Internal test-only hook (NOT public API, not exported).
 * Declared in a private header included by SAL QA tests.
 *======================================================================*/
int __rtl_random_setTestSeed(rtlRandomPool Pool, sal_uInt64 seed)
{
    RandomPool_Impl *pImpl = (RandomPool_Impl *)Pool;
    if (pImpl == NULL)
        return 0;
    if (!osl_acquireMutex(pImpl->m_hMutex))
        return 0;
    pImpl->m_nTestSeed = seed;
    pImpl->m_bTestSeeded = sal_True;
    {
        sal_uInt64 s[4];
        s[0] = seed;
        s[1] = seed ^ 0xa5a5a5a5a5a5a5a5ULL;
        s[2] = seed ^ 0x5a5a5a5a5a5a5a5aULL;
        s[3] = seed ^ 0x3c3c3c3c3c3c3c3cULL;
        __rtl_xoshiro256ss_seed(&pImpl->m_state, s);
        pImpl->m_nMixCounter = 0;
    }
    osl_releaseMutex(pImpl->m_hMutex);
    return 1;
}
