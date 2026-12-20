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
#include <stdint.h>
#include <string.h>
#include <errno.h>

#include <osl/secure_random.h>

#if defined(__linux__)
#  include <sys/syscall.h>
#  include <unistd.h>
#elif defined(__FreeBSD__)
#  include <unistd.h>
#elif defined(__APPLE__)
#  include <unistd.h>
#  include <Security/SecRandom.h>
#endif

/* One OS CSPRNG fill of up to nBytes bytes. Returns 0 on success (nBytes
   written), -1 on error (no weaker fallback). Does not loop for the
   getentropy 256-byte per-call limit; the caller loops. */
static int os_fill_once(void* pBuffer, sal_Size nBytes)
{
    if (nBytes == 0)
        return 0;

#if defined(__linux__)
    /* getrandom(2): fill nBytes; retry on EINTR; handle partial writes. */
    sal_uInt8* p = (sal_uInt8*)pBuffer;
    sal_Size done = 0;
    while (done < nBytes)
    {
        ssize_t r = syscall(SYS_getrandom, p + done, nBytes - done, 0);
        if (r < 0)
        {
            if (errno == EINTR)
                continue;
            return -1;
        }
        if (r == 0)
            return -1;
        done += (sal_Size)r;
    }
    return 0;
#elif defined(__FreeBSD__)
    if (nBytes > 256)
        return -1;                      /* caller loops (256 limit) */
    if (getentropy(pBuffer, (size_t)nBytes) != 0)
        return -1;
    return 0;
#elif defined(__APPLE__)
    if (nBytes > 256)
        return -1;                      /* caller loops (getentropy limit) */
    if (getentropy(pBuffer, (size_t)nBytes) == 0)
        return 0;
    /* getentropy unavailable/unsupported: fall back to SecRandomCopyBytes. */
    if (SecRandomCopyBytes(kSecRandomDefault, (uint8_t*)pBuffer, (size_t)nBytes) != 0)
        return -1;
    return 0;
#else
    (void)pBuffer; (void)nBytes;
    return -1;                          /* unsupported platform */
#endif
}

oslSecureRandomError SAL_CALL osl_secure_random_fill(void* pBuffer, sal_Size nBytes)
    SAL_THROW_EXTERN_C()
{
    if (nBytes == 0)
        return osl_SecureRandom_E_None;

#if defined(__FreeBSD__) || defined(__APPLE__)
    /* getentropy is limited to 256 bytes per call; loop, appending. On macOS
       SecRandomCopyBytes also handles large lengths, but chunking at 256 is
       uniform and correct for both. */
    sal_uInt8* p = (sal_uInt8*)pBuffer;
    sal_Size done = 0;
    while (done < nBytes)
    {
        sal_Size chunk = nBytes - done;
        if (chunk > 256)
            chunk = 256;
        if (os_fill_once(p + done, chunk) != 0)
            return osl_SecureRandom_E_SystemFailure;
        done += chunk;
    }
    return osl_SecureRandom_E_None;
#else
    /* Linux: getrandom handles large lengths in one call (loops inside). */
    if (os_fill_once(pBuffer, nBytes) != 0)
        return osl_SecureRandom_E_SystemFailure;
    return osl_SecureRandom_E_None;
#endif
}
