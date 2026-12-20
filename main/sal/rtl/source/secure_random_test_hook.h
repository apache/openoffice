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

#ifndef _RTL_SECURE_RANDOM_TEST_H_
#define _RTL_SECURE_RANDOM_TEST_H_

#include <sal/types.h>
#include <rtl/secure_random.h>
#include <osl/secure_random.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The injectable primitive type (matches rtl/source/secure_random_api.c). */
typedef oslSecureRandomError (*secure_fill_fn)(void* pBuffer, sal_Size nBytes);

/* Private test-only seam: install a fill function (e.g. a fake for deterministic
   failure injection). NOT part of the public ABI. Returns 1 on success, 0 on
   null. */
int __rtl_secure_random_setFill(secure_fill_fn fn);

#ifdef __cplusplus
}
#endif

#endif /* _RTL_SECURE_RANDOM_TEST_H_ */
