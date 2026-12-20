/**
 * Independent SHA-256 implementation (FIPS 180-4), private to sal/rtl.
 *
 * Used solely by the rtl random pool for addBytes() state mixing. It is NOT a
 * public digest API and is not intended for any other use.
 *
 * Copyright: This implementation is a clean, standard FIPS 180-4 SHA-256
 * implementation written for this codebase. It places no restriction on use.
 * (If a specific reference implementation's license is adopted instead, retain
 * that license here.)
 *
 * Fixed-width 32-bit words; avoids undefined behavior (no shift by >= width,
 * unsigned arithmetic throughout).
 */

#ifndef _RTL_SHA256_C_
#define _RTL_SHA256_C_

#include <stdint.h>
#include <string.h>

#include "sha256.h"

#define RTL_SHA256_BLOCK_SIZE 64
#define RTL_SHA256_DIGEST_SIZE 32

static const uint32_t g_rtl_sha256_k[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,
    0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
    0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
    0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u,
    0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
    0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u,
    0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u,
    0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
    0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

static inline uint32_t rtl_sha256_rotr(uint32_t x, uint32_t n)
{
    return (x >> n) | (x << (32u - n));
}

static void rtl_sha256_transform(rtl_sha256_ctx *ctx, const uint8_t block[64])
{
    uint32_t w[64];
    uint32_t a, b, c, d, e, f, g, h, t1, t2;
    int i;

    for (i = 0; i < 16; i++)
    {
        w[i] = ((uint32_t)block[i * 4] << 24) |
               ((uint32_t)block[i * 4 + 1] << 16) |
               ((uint32_t)block[i * 4 + 2] << 8) |
               ((uint32_t)block[i * 4 + 3]);
    }
    for (i = 16; i < 64; i++)
    {
        uint32_t s0 = rtl_sha256_rotr(w[i - 15], 7) ^ rtl_sha256_rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = rtl_sha256_rotr(w[i - 2], 17) ^ rtl_sha256_rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }

    a = ctx->m_state[0];
    b = ctx->m_state[1];
    c = ctx->m_state[2];
    d = ctx->m_state[3];
    e = ctx->m_state[4];
    f = ctx->m_state[5];
    g = ctx->m_state[6];
    h = ctx->m_state[7];

    for (i = 0; i < 64; i++)
    {
        uint32_t S1 = rtl_sha256_rotr(e, 6) ^ rtl_sha256_rotr(e, 11) ^ rtl_sha256_rotr(e, 25);
        uint32_t ch = (e & f) ^ (~e & g);
        t1 = h + S1 + ch + g_rtl_sha256_k[i] + w[i];
        uint32_t S0 = rtl_sha256_rotr(a, 2) ^ rtl_sha256_rotr(a, 13) ^ rtl_sha256_rotr(a, 22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        t2 = S0 + maj;

        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }

    ctx->m_state[0] += a;
    ctx->m_state[1] += b;
    ctx->m_state[2] += c;
    ctx->m_state[3] += d;
    ctx->m_state[4] += e;
    ctx->m_state[5] += f;
    ctx->m_state[6] += g;
    ctx->m_state[7] += h;
}

void rtl_sha256_init(rtl_sha256_ctx *ctx)
{
    ctx->m_state[0] = 0x6a09e667u;
    ctx->m_state[1] = 0xbb67ae85u;
    ctx->m_state[2] = 0x3c6ef372u;
    ctx->m_state[3] = 0xa54ff53au;
    ctx->m_state[4] = 0x510e527fu;
    ctx->m_state[5] = 0x9b05688cu;
    ctx->m_state[6] = 0x1f83d9abu;
    ctx->m_state[7] = 0x5be0cd19u;
    ctx->m_bitLength = 0;
    ctx->m_bufferLen = 0;
}

void rtl_sha256_update(rtl_sha256_ctx *ctx, const uint8_t *data, size_t len)
{
    size_t i = 0;

    ctx->m_bitLength += (uint64_t)len * 8u;

    if (ctx->m_bufferLen > 0)
    {
        size_t need = RTL_SHA256_BLOCK_SIZE - ctx->m_bufferLen;
        size_t take = (len < need) ? len : need;
        memcpy(ctx->m_buffer + ctx->m_bufferLen, data, take);
        ctx->m_bufferLen += take;
        i += take;
        if (ctx->m_bufferLen == RTL_SHA256_BLOCK_SIZE)
        {
            rtl_sha256_transform(ctx, ctx->m_buffer);
            ctx->m_bufferLen = 0;
        }
    }

    for (; i + RTL_SHA256_BLOCK_SIZE <= len; i += RTL_SHA256_BLOCK_SIZE)
    {
        rtl_sha256_transform(ctx, data + i);
    }

    if (i < len)
    {
        memcpy(ctx->m_buffer, data + i, len - i);
        ctx->m_bufferLen = len - i;
    }
}

void rtl_sha256_final(rtl_sha256_ctx *ctx, uint8_t digest[32])
{
    uint64_t bitLength = ctx->m_bitLength;
    uint8_t finalBlock[64];
    size_t i;

    /* Build the final 64-byte block(s): remaining buffered data, 0x80, zeros,
       then the 64-bit big-endian bit length in the last 8 bytes. */
    memset(finalBlock, 0, sizeof(finalBlock));
    if (ctx->m_bufferLen < 56)
    {
        /* data fits with room for 0x80 + length in this block */
        memcpy(finalBlock, ctx->m_buffer, ctx->m_bufferLen);
        finalBlock[ctx->m_bufferLen] = 0x80;
        for (i = 0; i < 8; i++)
            finalBlock[63 - i] = (uint8_t)(bitLength >> (i * 8));
        rtl_sha256_transform(ctx, finalBlock);
    }
    else
    {
        /* fill current block with data + 0x80, pad a full block, then a block
           of zeros + length */
        memcpy(finalBlock, ctx->m_buffer, ctx->m_bufferLen);
        finalBlock[ctx->m_bufferLen] = 0x80;
        rtl_sha256_transform(ctx, finalBlock);

        memset(finalBlock, 0, sizeof(finalBlock));
        for (i = 0; i < 8; i++)
            finalBlock[63 - i] = (uint8_t)(bitLength >> (i * 8));
        rtl_sha256_transform(ctx, finalBlock);
    }

    for (i = 0; i < 8; i++)
    {
        digest[i * 4 + 0] = (uint8_t)(ctx->m_state[i] >> 24);
        digest[i * 4 + 1] = (uint8_t)(ctx->m_state[i] >> 16);
        digest[i * 4 + 2] = (uint8_t)(ctx->m_state[i] >> 8);
        digest[i * 4 + 3] = (uint8_t)(ctx->m_state[i]);
    }
}

/* Convenience one-shot (used by tests / any internal one-shot need). */
void rtl_sha256(const uint8_t *data, size_t len, uint8_t digest[32])
{
    rtl_sha256_ctx ctx;
    rtl_sha256_init(&ctx);
    if (len > 0)
        rtl_sha256_update(&ctx, data, len);
    rtl_sha256_final(&ctx, digest);
}

#endif /* _RTL_SHA256_C_ */
