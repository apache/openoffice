/* -*- Mode: C++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*-
 *
 * ***********************************************************************
 * Copyright (C) 2026 Amberint Software Engineering / ...
 *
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

#ifndef _OSL_SECURE_RANDOM_H_
#define _OSL_SECURE_RANDOM_H_

#include <sal/types.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Error codes for the osl secure random primitive.
 */
typedef enum
{
    osl_SecureRandom_E_None = 0,
    osl_SecureRandom_E_SystemFailure,
    osl_SecureRandom_E_Unsupported,
    osl_SecureRandom_E_FORCE_EQUAL_SIZE = SAL_MAX_ENUM
} oslSecureRandomError;

/** Fill pBuffer (nBytes bytes) with cryptographically suitable random bytes
    from the operating system CSPRNG. Never falls back to a non-cryptographic
    source. On failure, the contents of pBuffer are unspecified (the caller,
    rtl_secure_random_getBytes, clears the entire buffer).

    nBytes == 0: returns osl_SecureRandom_E_None without accessing the OS.

    @return osl_SecureRandom_E_None on success; otherwise an error.
 */
oslSecureRandomError SAL_CALL osl_secure_random_fill(void* pBuffer, sal_Size nBytes)
    SAL_THROW_EXTERN_C();

#ifdef __cplusplus
}
#endif

#endif /* _OSL_SECURE_RANDOM_H_ */
