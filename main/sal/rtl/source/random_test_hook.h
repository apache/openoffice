/**
 * Private test hook for the SAL random pool (internal to sal/rtl QA).
 * Not a public API; not exported. Allows deterministic seeding for tests.
 */
#ifndef _RTL_RANDOM_TEST_H_
#define _RTL_RANDOM_TEST_H_

#include <sal/types.h>
#include <rtl/random.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Set a deterministic seed on an existing pool. Returns 1 on success, 0 on
 * failure (null pool / mutex). Internal test-only. */
int __rtl_random_setTestSeed(rtlRandomPool Pool, sal_uInt64 seed);

#ifdef __cplusplus
}
#endif

#endif /* _RTL_RANDOM_TEST_H_ */
