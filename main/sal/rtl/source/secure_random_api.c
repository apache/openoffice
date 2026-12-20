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

#include <stddef.h>
#include <string.h>

#include <rtl/secure_random.h>
#include <osl/secure_random.h>

/* Non-optimizable clear of nBytes bytes at p. Uses a volatile pointer so the
   compiler cannot remove the writes (plain memset may be elided). */
static void secure_clear(void* pBuffer, sal_Size nBytes)
{
    if (nBytes == 0)
        return;
    volatile sal_uInt8* p = (volatile sal_uInt8*)pBuffer;
    sal_Size i;
    for (i = 0; i < nBytes; ++i)
        p[i] = 0;
    /* A volatile store loop cannot be optimized away. */
}

/* The OS primitive (in osl). Defaults to the real implementation; tests may
   replace it via __rtl_secure_random_setFill (private, not exported). */
typedef oslSecureRandomError (*secure_fill_fn)(void*, sal_Size);
static secure_fill_fn g_secure_fill = &osl_secure_random_fill;

rtlSecureRandomError SAL_CALL rtl_secure_random_getBytes(void* pBuffer, sal_Size nBytes)
    SAL_THROW_EXTERN_C()
{
    if (nBytes == 0)
        return RTL_SECURE_RANDOM_ERROR_NONE;   /* no-op, no backend access */

    if (pBuffer == NULL)
        return RTL_SECURE_RANDOM_ERROR_INVALID_ARGUMENT;

    oslSecureRandomError err = g_secure_fill(pBuffer, nBytes);
    if (err != osl_SecureRandom_E_None)
    {
        /* Fail closed: clear the ENTIRE buffer with a non-optimizable wipe. */
        secure_clear(pBuffer, nBytes);
        switch (err)
        {
            case osl_SecureRandom_E_Unsupported:
                return RTL_SECURE_RANDOM_ERROR_UNSUPPORTED;
            case osl_SecureRandom_E_SystemFailure:
            default:
                return RTL_SECURE_RANDOM_ERROR_SYSTEM_FAILURE;
        }
    }
    return RTL_SECURE_RANDOM_ERROR_NONE;
}

/* Private, test-only seam (NOT exported, not public ABI). Install a fill
   function (e.g. a fake for deterministic failure injection); returns 1 on
   success. Pass NULL to restore the default (osl) implementation. */
int __rtl_secure_random_setFill(secure_fill_fn fn)
{
    if (fn == NULL)
        fn = &osl_secure_random_fill;
    g_secure_fill = fn;
    return 1;
}
