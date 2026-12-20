/**
 * Private SHA-256 interface (FIPS 180-4), internal to sal/rtl.
 * Not part of any public API; do not expose.
 */
#ifndef _RTL_SHA256_H_
#define _RTL_SHA256_H_

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct rtl_sha256_ctx_st
{
    uint32_t m_state[8];
    uint64_t m_bitLength;
    uint8_t  m_buffer[64];
    size_t   m_bufferLen;
} rtl_sha256_ctx;

void rtl_sha256_init(rtl_sha256_ctx *ctx);
void rtl_sha256_update(rtl_sha256_ctx *ctx, const uint8_t *data, size_t len);
void rtl_sha256_final(rtl_sha256_ctx *ctx, uint8_t digest[32]);
void rtl_sha256(const uint8_t *data, size_t len, uint8_t digest[32]);

#ifdef __cplusplus
}
#endif

#endif /* _RTL_SHA256_H_ */
