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
#include <windows.h>
#include <bcrypt.h>

#include <osl/secure_random.h>

#pragma comment(lib, "bcrypt.lib")

oslSecureRandomError SAL_CALL osl_secure_random_fill(void* pBuffer, sal_Size nBytes)
    SAL_THROW_EXTERN_C
{
    if (nBytes == 0)
        return osl_SecureRandom_E_None;

    /* BCryptGenRandom handles large lengths in a single call. */
    NTSTATUS status = BCryptGenRandom(
        NULL, (PUCHAR)pBuffer, (ULONG)nBytes, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    if (status != 0)  /* STATUS_SUCCESS */
        return osl_SecureRandom_E_SystemFailure;

    return osl_SecureRandom_E_None;
}
