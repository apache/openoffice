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

#ifndef _RTL_SECURE_RANDOM_H_
#define _RTL_SECURE_RANDOM_H_

#include <sal/types.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Error codes for the secure random byte API.
 */
typedef enum
{
    RTL_SECURE_RANDOM_ERROR_NONE = 0,
    RTL_SECURE_RANDOM_ERROR_INVALID_ARGUMENT,
    RTL_SECURE_RANDOM_ERROR_SYSTEM_FAILURE,
    RTL_SECURE_RANDOM_ERROR_UNSUPPORTED,
    RTL_SECURE_RANDOM_ERROR_FORCE_EQUAL_SIZE = SAL_MAX_ENUM
} rtlSecureRandomError;

/** Fill pBuffer (nBytes bytes) with cryptographically suitable random bytes
    from the operating system CSPRNG. Fails closed: on failure the entire
    pBuffer is cleared (non-optimizably) and an error is returned. Never falls
    back to the general-purpose generator or any non-cryptographic source.

    nBytes == 0: returns RTL_SECURE_RANDOM_ERROR_NONE without accessing the
    backend; pBuffer may be NULL.
    pBuffer == NULL && nBytes > 0: RTL_SECURE_RANDOM_ERROR_INVALID_ARGUMENT.

    @return RTL_SECURE_RANDOM_ERROR_NONE on success; otherwise an error, and
            pBuffer is cleared.
 */
rtlSecureRandomError SAL_CALL rtl_secure_random_getBytes(void* pBuffer, sal_Size nBytes)
    SAL_THROW_EXTERN_C();

#ifdef __cplusplus
}
#endif

#endif /* _RTL_SECURE_RANDOM_H_ */
