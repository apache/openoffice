# D.5.7AU — Platform-Independent MCE Google Test Bootstrap Fix

## Root Cause

The Google Test bootstrap in `mce_main.cxx` hardcoded a Linux-specific path:
```cpp
::rtl::OUString typesRdb = ::rtl::OUString::createFromAscii("file:///home/pedro/projects/aoo/main/solver/510/unxlngx6.pro/bin/types.rdb");
```

This path uses `unxlngx6.pro` (Linux platform directory) but FreeBSD uses `unxfbsdx.pro`. The test crashed with `com::sun::star::registry::InvalidRegistryException` when trying to open the non-existent Linux path on FreeBSD.

## Fix Applied

### 1. Test Bootstrap (`mce_main.cxx`)
- Removed hardcoded path
- Reads `UNO_TYPES` from environment variable (set by build system)
- Falls back to `OUTDIR` environment variable if `UNO_TYPES` not set
- Provides clear diagnostics if registry cannot be located

### 2. Platform Makefiles (7 files)
Added `UNO_TYPES=file://$(OUTDIR)/bin/types.rdb` to `gb_GoogleTest_GTESTPRECOMMAND`:

| Platform | File | Change |
|----------|------|--------|
| Linux | `solenv/gbuild/platform/linux.mk` | `LD_LIBRARY_PATH=$(OUTDIR)/lib UNO_TYPES=file://$(OUTDIR)/bin/types.rdb` |
| FreeBSD | `solenv/gbuild/platform/freebsd.mk` | `LD_LIBRARY_PATH=$(OUTDIR)/lib UNO_TYPES=file://$(OUTDIR)/bin/types.rdb` |
| macOS | `solenv/gbuild/platform/macosx.mk` | `DYLD_LIBRARY_PATH=$(OUTDIR)/lib UNO_TYPES=file://$(OUTDIR)/bin/types.rdb` |
| Solaris | `solenv/gbuild/platform/solaris.mk` | `LD_LIBRARY_PATH=$(OUTDIR)/lib UNO_TYPES=file://$(OUTDIR)/bin/types.rdb` |
| OS/2 | `solenv/gbuild/platform/os2.mk` | `PATH="$${PATH}:$(OUTDIR)/bin" UNO_TYPES=file:///$(subst \,\,$(OUTDIR))/bin/types.rdb` |
| Windows | `solenv/gbuild/platform/windows.mk` | `PATH="$${PATH}:$(OUTDIR)/bin" UNO_TYPES=file:///$(subst \,\,$(OUTDIR))/bin/types.rdb` |
| WinMinGW | `solenv/gbuild/platform/winmingw.mk` | `PATH="$${PATH}:$(OUTDIR)/bin" UNO_TYPES=file:///$(subst \,\,$(OUTDIR))/bin/types.rdb` |

The `$(OUTDIR)` variable expands to the platform-specific output directory (e.g., `unxlngx6.pro` on Linux, `unxfbsdx.pro` on FreeBSD).

## Validation

### Linux (Verified)
```bash
UNO_TYPES=file:///home/pedro/projects/aoo/main/solver/510/unxlngx6.pro/bin/types.rdb \
LD_LIBRARY_PATH=... ./oox_mce

[  PASSED  ] 24 tests.
```

### FreeBSD (Expected to Work)
The `gb_GoogleTest_GTESTPRECOMMAND` in `freebsd.mk` now sets:
```
UNO_TYPES=file://$(OUTDIR)/bin/types.rdb
```
Where `$(OUTDIR)` expands to `unxfbsdx.pro` on FreeBSD, resolving to the correct `types.rdb` location.

## Test Results (Linux)
| Test Group | Tests | Result |
|------------|-------|--------|
| MceProcessorTest | 10 | ✅ PASS |
| MceAlternateContextTest | 14 | ✅ PASS |
| **TOTAL** | **24** | **✅ 24/24 PASS** |

All fixture coverage (R01–R11) validated.

## Files Modified
- `main/oox/qa/gtest/mce_main.cxx` — Platform-independent bootstrap
- `solenv/gbuild/platform/linux.mk` — Linux GTESTPRECOMMAND
- `solenv/gbuild/platform/freebsd.mk` — FreeBSD GTESTPRECOMMAND  
- `solenv/gbuild/platform/macosx.mk` — macOS GTESTPRECOMMAND
- `solenv/gbuild/platform/solaris.mk` — Solaris GTESTPRECOMMAND
- `solenv/gbuild/platform/os2.mk` — OS/2 GTESTPRECOMMAND
- `solenv/gbuild/platform/windows.mk` — Windows GTESTPRECOMMAND
- `solenv/gbuild/platform/winmingw.mk` — MinGW GTESTPRECOMMAND

## Commit
`cc2f0d78d6` — "MCE: Make Google Test bootstrap platform-independent"