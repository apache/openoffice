# D.5.7AT — FreeBSD oox/prj Build Failure Analysis

## Root Cause Identified

The FreeBSD build failure in `oox/prj` is caused by a **hardcoded Linux-specific path** in the Google Test bootstrap code.

### Failing File
**File:** `main/oox/qa/gtest/mce_main.cxx`  
**Line:** 37

### Hardcoded Path
```cpp
::rtl::OUString typesRdb = ::rtl::OUString::createFromAscii("file:///home/pedro/projects/aoo/main/solver/510/unxlngx6.pro/bin/types.rdb");
```

### Problem
- **Linux platform directory:** `unxlngx6.pro` (used in the hardcoded path)
- **FreeBSD platform directory:** `unxfbsdx.pro` (actual FreeBSD build directory)
- The test hardcodes `unxlngx6.pro` (Linux 64-bit) but FreeBSD uses `unxfbsdx.pro`

### Error Manifestation
```
UNO_TYPES from bootstrap: file:///home/pedro/projects/aoo/main/solver/510/unxlngx6.pro/bin/types.rdb
Terminating due to uncaught exception 0xbc0c3412300 of type com::sun::star::registry::InvalidRegistryException
```

The test tries to open `types.rdb` from a Linux-specific path that doesn't exist on FreeBSD, causing `com::sun::star::registry::InvalidRegistryException` which terminates the test process with SIGABRT (exit code 255 → 65280).

## Commits Analysis

| Commit | Description | Impact on FreeBSD |
|--------|-------------|-------------------|
| `c8c6b55868` | Production fix | No direct impact |
| `da9c63a227` | Test infrastructure (includes `mce_main.cxx`) | **INTRODUCES the hardcoded path** |
| `280ca04c8c` | Module registration | Enables the failing test |

The bug was introduced in commit `da9c63a227` which added the test infrastructure including `mce_main.cxx` with the hardcoded path.

## Fix Required

The hardcoded path in `main/oox/qa/gtest/mce_main.cxx` line 37 must be made platform-agnostic. Options:

1. **Use environment variable** - Read from `SOLARVERSION`/`INPATH` or similar build environment
2. **Use relative path** - Compute from `SRCDIR` or `OUTDIR` 
3. **Use bootstrap API** - Use `::cppu::defaultBootstrap_InitialComponentContext()` which should find the types.rdb automatically
4. **Platform detection** - Use `OS`/`CPU`/`INPATH` to construct the correct path

### Recommended Fix
Use the build environment variables to construct the path dynamically:

```cpp
// Use build environment to find types.rdb
::rtl::OUString typesRdb = ::rtl::OUString::createFromAscii("file://")
    + ::rtl::OUString::createFromAscii(getenv("OUTDIR"))
    + ::rtl::OUString::createFromAscii("/bin/types.rdb");
```

Or better, use the UNO bootstrap which should locate the registry automatically without explicit path.

## Verification

The fix should:
1. Work on Linux (unxlngx6.pro)
2. Work on FreeBSD (unxfbsdx.pro)
3. Work on other platforms (Windows, macOS, etc.)

## Commits Not to Blame

- `c8c6b55868` - Production code fix (correct)
- `280ca04c8c` - Module registration (correct, just enables the test)

Only `da9c63a227` introduced the bug via the test infrastructure.

## Next Steps

1. Fix the hardcoded path in `mce_main.cxx`
2. Re-test on FreeBSD
3. Verify Linux still works