# Commit 2 — Secure Randomness API: Implementation Plan

> **STATUS: IMPLEMENTED (Commit 2a API/backends + Commit 3 consumer migration),
> with validation results recorded below.** The plan is retained for reference.
> This document was previously marked DEFERRED — FUTURE RELEASE; that deferral is
> lifted: the secure API, its native OS backends, the injectable test seam, the
> QA test, and the migration of the security-sensitive consumers (#1–#7) are now
> implemented and committed. Native Windows/macOS CI validation (§6) remains to
> be performed on those platforms (not done here). This document no longer
> authorizes scope expansion; it records what was built and the remaining limits.

Phase 5, Commit 2 plan. Commit 1 (streaming xoshiro256\*\* + SHA-256 mixing) is
implemented, committed (`38c8a47899`), and verified on Linux and FreeBSD amd64.
This commit is **independent of the GEN PRNG**: it adds a secure source backed
directly by the OS CSPRNG, fails closed, and does migrate the security-sensitive
consumers (Commit 3).

Owner scope for Commit 2:
1. Add `rtl_secure_random_getBytes()` with the agreed `rtlSecureRandomError`
   contract.
2. Native OS CSPRNG backends: Linux `getrandom()`, FreeBSD `getentropy()`,
   Windows `BCryptGenRandom`, macOS `getentropy()`/`SecRandomCopyBytes`.
3. Fail closed on entropy-source failure; never fall back to xoshiro/time/weak
   sources.
4. Correct arbitrary-length handling, including `getentropy()`'s per-call size
   limit.
5. Backend-independent tests and injectable failure tests.
6. Keep the API private to SAL/RTL's public-interface design until its contract
   and platform support are settled.

Do **not** migrate security-sensitive consumers in Commit 2 (Commit 3).

---

## 1. Design summary

A single fill function `rtl_secure_random_getBytes(void *pBuffer, sal_Size nBytes)`
that writes `nBytes` of cryptographically suitable random bytes from the OS CSPRNG
and returns an `rtlSecureRandomError`. On any failure it returns a distinct error
and **zeroes the output buffer** (no partial/weak material, no GEN fallback).
Stateless (no pool) — each call goes to the OS CSPRNG. No global mutable state.

The API is deliberately **separate** from `rtl_random_*` and **does not use or
fall back to** the GEN generator. `rtl_secure_random_getBytes` is the only new
entry point for Commit 2 (a pool-based secure API is not needed; stateless fill
is simplest and safest).

### 1.1 Contract (owner-settled, refine in implementation)

```
typedef enum {
    RTL_SECURE_RANDOM_ERROR_NONE = 0,
    RTL_SECURE_RANDOM_ERROR_INVALID_ARGUMENT,
    RTL_SECURE_RANDOM_ERROR_SYSTEM_FAILURE,
    RTL_SECURE_RANDOM_ERROR_UNSUPPORTED
} rtlSecureRandomError;

rtlSecureRandomError SAL_CALL
rtl_secure_random_getBytes(void *pBuffer, sal_Size nBytes)
    SAL_THROW_EXTERN_C;
```

Semantics (owner-settled; refine details in implementation):
- `nBytes == 0`: successful no-op (`RTL_SECURE_RANDOM_ERROR_NONE`); `pBuffer`
  may be NULL in this case (no-op).
- `pBuffer == NULL && nBytes > 0`: `RTL_SECURE_RANDOM_ERROR_INVALID_ARGUMENT`.
- Success: `nBytes` bytes of CSPRNG output; **documented suitable for keys/IVs/
  salts/tokens**.
- Failure (`SYSTEM_FAILURE` or `UNSUPPORTED`): return that error and **zero
  `pBuffer[0..nBytes)`** (safely possible) so no partial key material remains.
- **Never** fall back to GEN/xoshiro/time/zeros-as-random. If no OS CSPRNG is
  available → `UNSUPPORTED`; if the OS call fails → `SYSTEM_FAILURE`.
- Thread-safe: stateless; concurrent calls are independent (the OS CSPRNG is
  thread-safe). No locks needed.

### 1.2 Error mapping per platform (see §4)
- Facility not available/not compiled for this target → `UNSUPPORTED`.
- OS call returns error / short read / unsupported request size → `SYSTEM_FAILURE`
  (or `UNSUPPORTED` if the facility fundamentally can't satisfy the request,
  e.g. a getentropy length-limit we can't loop around — document choice).
- Bad args → `INVALID_ARGUMENT`.

---

## 2. Exact platform backends (and the per-call size limit)

The key constraint: `getentropy(2)` is limited to **256 bytes per call** on Linux
and macOS (glibc/macOS). For larger requests, loop and combine, or use a
facility with no small limit (`getrandom(2)` on Linux allows large lengths;
`BCryptGenRandom` and `SecRandomCopyBytes` handle large lengths). Design:
**loop the facility, appending, until `nBytes` filled or error**; for
`BCryptGenRandom`/`SecRandomCopyBytes` a single call can handle large lengths.

Backend per OS (file per platform, per the existing osl layout — see §3):

| Platform | Facility | Per-call limit | Notes (owner decisions) |
|----------|----------|----------------|-------|
| Linux | `getrandom(2)` (flags=0, blocking) | large (single/looping) | **Prefer `getrandom()`**; handle **`EINTR`** (retry) and **partial reads** (loop remaining). **No silent fallback to weaker sources** — if the source is unavailable → `UNSUPPORTED`/`SYSTEM_FAILURE`, not `/dev/urandom`-as-weak-fallback. Early boot: blocking OK (§8.4). |
| FreeBSD | `getentropy(2)` | 256 B | Loop for >256 B; failure partway clears entire buffer. |
| macOS | `getentropy(2)` (where supported) / else `SecRandomCopyBytes` | `getentropy`: 256 B; `SecRandomCopyBytes`: large | **Prefer `getentropy()` where supported**, loop >256 B; otherwise `SecRandomCopyBytes` with required framework linkage. |
| Windows | `BCryptGenRandom(NULL, buf, len, BCRYPT_USE_SYSTEM_PREFERRED_RNG)` | large (single call) | **`BCryptGenRandom`**, with explicit build/link registration for **`bcrypt.lib`**. Map NTSTATUS failure → `SYSTEM_FAILURE`; unavailable → `UNSUPPORTED`. |
| OS/2 | — | — | **`UNSUPPORTED`, fail closed** (explicitly unsupported). |

Implementation approach per backend (see §3 files):
- Linux: `getrandom(2)` blocking; loop for large lengths; handle `EINTR` and
  partial reads; no silent weaker-source fallback.
- FreeBSD: `getentropy(2)`, loop for >256 B.
- macOS: `getentropy(2)` (loop >256 B) where supported, else `SecRandomCopyBytes`
  (framework linkage).
- Windows: `BCryptGenRandom` with explicit `bcrypt.lib` linkage; single call for
  any length.
- OS/2: `UNSUPPORTED` stub (fail closed).

Important: the **generic fill/loop/clear/error logic** should be shared (e.g. an
rtl-side or osl-side helper that takes a platform "fill N bytes into buffer"
primitive), so the arbitrary-length/clear/error contract is implemented once and
platform files only provide the primitive. This keeps backend-independent
behavior consistent (and the fake-primitive driver tests this shared logic).

---

## 3. Exact source files and build registration

Model on the existing osl platform layout (`osl/unx`, `osl/w32`, `osl/os2`) and
the existing `security.c`/`thread.c` per-platform pattern.

Proposed (keep the GEN code in `sal/rtl/source` untouched; add secure source in
osl where the OS facilities live, and a thin rtl/public header + entry point):

- **Public header (declarations only):** `main/sal/inc/rtl/secure_random.h`
  - `rtlSecureRandomError` enum (owner's 4 members), the
    `rtl_secure_random_getBytes` declaration with `SAL_THROW_EXTERN_C`,
  - `extern "C"` guard, include `<sal/types.h>`.
  - Add to `sal.map` exports (additive) — see §5.
- **Implementation (osl, per-platform, matching existing layout):**
  - `main/sal/osl/unx/secure_random.c` — Linux/FreeBSD/macOS/Solaris/Unix
    backend: `getrandom`/`getentropy`/`/dev/urandom`, loop for >256 B (or
    platform-specific), zero+error on failure. (Linux and FreeBSD/macOS may
    need separate `getrandom` vs `getentropy` handling; can use `.IF "$(OS)"`
    inside the file or separate files per OS if cleaner. Recommend one unx file
    with `#if defined(__linux__)`/`__FreeBSD__`/`__APPLE__` branches, OR split
    into `secure_random_linux.c`/`_freebsd.c`/`_macos.c` following the most
    granular existing pattern. Decide based on osl convention — the plan
    recommends per-OS files if osl already splits that finely, else one unx file
    with preprocessor branches.)
  - `main/sal/osl/w32/secure_random.c` — Windows: `BCryptGenRandom`
    (`<bcrypt.h>`, link `bcrypt.lib`), zero+error on NTSTATUS failure,
    `UNSUPPORTED` if BCrypt unavailable.
  - `main/sal/osl/os2/secure_random.c` — OS/2: `RTL_SECURE_RANDOM_ERROR_UNSUPPORTED`
    stub (fail closed; OS/2 explicitly unsupported).
  - A shared generic driver that loops/combines/zeroes on failure, invoked by
    each platform file (or implemented in rtl and called by osl). Recommend a
    small shared helper (e.g. in rtl or a shared osl util) so the
    loop/zero/error contract is not duplicated per OS.
- **Build registration (per platform makefile, mirroring `security.obj`):**
  - `main/sal/osl/unx/makefile.mk`: add `$(SLO)$/secure_random.obj` and
    `$(OBJ)$/secure_random.obj` to the `SLOBJ`/`OBJFILES` lists (where
    `security.obj` is listed, lines ~61/92).
  - `main/sal/osl/w32/MAKEFILE.MK`: add `secure_random.obj` to the SLOBJ/
    OBJFILES lists (where `security.obj` is, lines ~65/92); ensure `bcrypt` is
    linked (add to the target's libs, or rely on existing linkage — verify).
  - `main/sal/osl/os2/makefile.mk`: add `secure_random.obj` (the UNSUPPORTED
    stub) to the lists (where `security.obj` is, ~66/93).
  - If instead the secure API lives in rtl: add `secure_random.obj` to
    `main/sal/rtl/source/makefile.mk` `SLOBJ`/`OBJFILES` (like `sha256.obj`)
    and platform `.IF` conditionals for the backend. (Recommend osl for the OS
    facilities, rtl only for the thin exported entry/header — or keep it all in
    osl with the header in rtl/inc. Final placement to be confirmed; the plan
    recommends: public header in `sal/inc/rtl/`, implementation in osl per
    platform, exported via `sal.map`.)

- **`sal.map`** (`main/sal/util/sal.map`): add the export
  `rtl_secure_random_getBytes` (and any helper) to the public export block —
  additive, no existing symbol changed. Ensure the enum/typedef does not need
  exporting (it's in the header). Confirm the build picks up the new osl object
  into `libsal`/`libsal_*` on each platform (the makefile additions do this).

Note on layering (owner decision, §8.1): **public API in RTL, OS primitives in
OSL** — provided the existing SAL library architecture supports this without a
layering/linkage problem. Concretely: declare `rtl_secure_random_getBytes` and
`rtlSecureRandomError` in a public RTL header (`sal/inc/rtl/secure_random.h`) and
export it via `sal.map`, while the OS-specific primitives/drivers live in osl
(`osl/unx`, `osl/w32`, `osl/os2`). The layering must be checked at implementation:
if rtl→osl or osl→rtl would create a layering/linkage problem (e.g. osl must not
depend on rtl), adjust the direction (e.g. keep the exported symbol in rtl as a
thin wrapper over an osl primitive, or vice versa) with justification. This
supersedes the earlier "recommend (a) implement in osl" — the owner's decision is
RTL-public/OSL-primitives subject to no layering problem.

---

## 4. Error propagation and fail-closed details (owner-settled)

- Generic driver: call the platform primitive in a loop; on any error/short-fill:
  **clear the entire requested buffer `pBuffer[0..nBytes)`** and return the mapped
  error (`SYSTEM_FAILURE`/`UNSUPPORTED`). Never return `NONE` with partial output.
  Clearing must use a method **the optimizer cannot remove** (e.g.
  `memset_s`/`explicit_bzero`/`SecureZeroMemory`, or a volatile/optimization-barrier
  around the clear) — a plain `memset` may be optimized away; use a non-optimizable
  clear.
- `getentropy` 256 B limit: loop, appending, until `nBytes` filled; if a single
  iteration fails **partway through a multi-call request**, clear the **entire**
  buffer and return error (no partial success). (§7/§8.)
- Linux: prefer **`getrandom()`**; handle **`EINTR`** (retry) and **partial reads**
  (loop the remaining length). **Do not silently fall back to weaker sources**
  (no `/dev/urandom`/time/zeros-as-random fallback on entropy failure; a
  unavailable source → `UNSUPPORTED`/`SYSTEM_FAILURE`).
- Early boot: **blocking behavior is acceptable** (block until the kernel entropy
  source is ready). Do **not** return weak randomness just because the source is
  not ready. (No `GRND_NONBLOCK`-to-weak path.)
- Windows: map `BCryptGenRandom` NTSTATUS failures → `SYSTEM_FAILURE`; if BCrypt
  is genuinely unavailable → `UNSUPPORTED`. Explicit `bcrypt.lib` build/link.
- macOS: `getentropy()` where supported (loop for >256 B), else
  `SecRandomCopyBytes` with the required framework linkage.
- OS/2: `UNSUPPORTED`, fail closed.
- The function must not call into the GEN pool or any PRNG. Grep/test to enforce.

---

---

## 5. ABI / export implications

- Additive: new header `rtl/secure_random.h`, new exported symbol
  `rtl_secure_random_getBytes` (and possibly a shared helper if exported — keep
  helpers non-exported/internal). No existing symbol changes; no ABI break.
- `sal.map`: add the new export (public block). Keep helper symbols local.
- The new osl objects (`secure_random.obj`) are internal to libsal; not
  separately exported. Ensure they're in the static+shared lists per platform
  (as `security.obj` is).
- Thread-safety contract: stateless, thread-safe; document.
- The enum is in the header (not exported as a symbol). Do not reuse/modify
  `rtlRandomError`.

---

## 6. Platform validation & native CI (required; separate from implementation decisions)

Windows and macOS are **explicit validation targets from the start**, not
platforms to revisit after Linux/FreeBSD. Each target needs a **native** AOO
build and secure-API tests (a standalone backend harness is acceptable only for
initial probing, and must not be described as a full AOO build). Use GitHub
Actions or another available native CI service for Windows/macOS.

The CI work begins with **minimal native API probes** (before the actual
implementation) to establish that the required SDKs, headers, libraries, and
runner architectures are available — e.g. compile-and-call `getrandom`/
`getentropy` on Linux/FreeBSD, `BCryptGenRandom` + link `bcrypt.lib` on Windows,
`getentropy`/`SecRandomCopyBytes` + framework linkage on macOS — then the real
backends and tests.

| Platform      | Minimum acceptance requirement                                             |
| ------------- | -------------------------------------------------------------------------- |
| Linux x86_64  | Native AOO build and secure API tests                                      |
| FreeBSD amd64 | Native AOO build and secure API tests                                      |
| Windows x64   | Native CI compilation and secure API tests                                 |
| macOS arm64   | Native CI compilation and secure API tests                                 |
| macOS x86_64  | Native CI compilation and secure API tests, if runner availability permits |
| OS/2          | Explicitly unsupported; fail closed (`UNSUPPORTED`)                        |

Notes:
- "Native" = built/tested on that OS/arch (not cross-compiled only). A standalone
  backend harness is acceptable for the initial probe, but final acceptance for
  Windows/macOS requires native CI compilation + secure-API tests.
- macOS x86_64 is required only if runner availability permits (arm64 first).
- OS/2: explicitly unsupported; the backend returns `UNSUPPORTED` and the build
  either excludes it or compiles a fail-closed stub (owner: OS/2 UNSUPPORTED,
  fail closed).

## 7. Test strategy (backend-independent + injectable failure) — refined

Tests live in the sal QA (e.g. `sal/qa/rtl/secure_random/`), built like the
existing APP1/APP2 targets (compile a `.cxx` + link; the Commit-1 deterministic
pattern is the model). The **fill primitive is injectable via a private
test seam** (not a public API): the shared loop/zero/error driver is driven with
a fake primitive so failure paths are backend-independent and run on Linux/
FreeBSD/CI. Separately, **native platform tests must exercise the real OS
primitive**, not just the fake backend (per §6).

Required test cases (owner-listed; retain the fake-primitive tests and add the
native-primitive requirement):
- **Zero-length request succeeds without accessing the backend.** (0-length is a
  no-op before any backend call — verifiable by a fake primitive that fails if
  invoked.)
- **Null pointer with nonzero length returns `INVALID_ARGUMENT`.**
- **Partial generation followed by backend failure clears the entire buffer.**
  (Fill a canary, force failure mid-multi-call, assert the **entire** requested
  buffer is zeroed — not just the written prefix.)
- **Backend unavailable returns `UNSUPPORTED`** (and buffer cleared, no GEN
  fallback).
- **Large requests are split correctly** (>256 B across multiple `getentropy`
  calls; verify total length and integrity; failure partway through a multi-call
  request clears the entire buffer).
- **Concurrent calls are safe** (stateless; distinct valid bytes).
- **No call path to the general-purpose PRNG exists** (the secure path never
  calls `rtl_random_*`/the GEN generator — code review + optional instrumentation
  / call test).
- **Native platform tests exercise the actual OS primitive**, not just the fake
  backend (per §6) — Windows/macOS native CI, Linux/FreeBSD native.
- Happy path: 0/1/16/32/255/256/257/1000/65536 bytes; successive calls differ;
  0-length no-op and NULL-buffer-with-0 accepted.

Build the test like the existing QA APP targets (model on `rtl_random` APP1 and
the Commit-1 APP2 deterministic pattern); the injectable-failure tests are
backend-independent and run on Linux/FreeBSD/CI; native-primitive tests run on
each target's native CI (§7).

Note: the real OS backends are platform-specific and must be native-compiled and
native-tested on Linux/FreeBSD/Windows/macOS per §6; OS/2 stub compile-checked
if it compiles the API. The injectable driver tests the contract cross-platform;
the native tests exercise the real primitive.

---

## 8. Resolved decisions (owner, 2026-12-20) — replaces the prior open items

These are owner-settled; implement to them (flag any that prove infeasible on a
target, but do not silently deviate):

1. **API/backend placement:** public API in **RTL**; OS primitives in **OSL**,
   provided the existing SAL library architecture supports this without a
   layering/linkage problem. (Confirm the linkage; if osl→rtl or rtl→osl would
   create a problem, adjust with justification.)
2. **Unix source organization:** **one Unix source with platform-specific
   branches initially**, unless existing OSL conventions strongly favor separate
   files.
3. **Linux entropy source:** prefer **`getrandom()`**; handle **`EINTR` and
   partial reads**. **Avoid silently falling back to weaker sources.**
4. **Early boot:** **blocking behavior is acceptable.** Do **not** return weak
   randomness because the kernel entropy source is not ready.
5. **OS/2:** **`UNSUPPORTED`, fail closed.**
6. **Windows:** **`BCryptGenRandom`**, with explicit build/link registration for
   **`bcrypt.lib`**.
7. **macOS:** prefer **`getentropy()`** where supported; otherwise
   **`SecRandomCopyBytes`** with the required framework linkage.
8. **Failure clearing:** clear the **entire requested output buffer** after any
   failure, using a clearing method that **cannot be optimized away** (e.g.
   `memset_s`/`explicit_bzero`/`SecureZeroMemory`, or a volatile barrier; not a
   plain `memset` the optimizer may remove).
9. **Test seam:** **private injectable primitive/driver, not a public API.**

**`getentropy()` 256-byte limit:** the shared driver must handle it correctly —
requests larger than 256 B are split across multiple `getentropy` calls, and a
failure partway through a multi-call request **clears the entire buffer** and
returns the error (no partial success). This is now a hard requirement (§8).

These supersede the prior open-items list; remaining true open items are limited to
confirming the §8.1 linkage (osl→rtl vs rtl→osl direction) and the exact
`sal.map`/makefile wiring, both to be verified at implementation.

---

## 9. Deliverables / commit boundaries

- Commit 2 (this plan's scope): public header, osl per-platform secure backends
  (+ shared driver), `sal.map` export, makefile registration per platform,
  backend-independent + injectable-failure tests. **No consumer migration.**
- Commit 3 (later): migrate security-sensitive consumers (#1–#6, and decide
  #7–#9) to `rtl_secure_random_getBytes`, with fail-closed error propagation
  (see `07-implementation-plan.md` §6 for the ZIP/Office export specifics).
- Docs updated (`07`, `08`) with this plan and its verification results.

**Implemented:** Commit 2a (public API + osl backends + sal.map/makefile
registration + injectable seam) and Commit 3 (consumer migration) are implemented
and committed. The plan's design was followed: RTL public API, OSL per-platform
primitives, one Unix source with platform branches, getrandom-first with EINTR/
partial handling, getentropy 256-byte looping (macOS SecRandomCopyBytes
fallback), BCryptGenRandom+bcrypt.lib (Windows), UNSUPPORTED stub (OS/2), full
non-optimizable buffer clear on failure, no GEN/weak fallback, private injectable
test seam. Linux validation: the secure API test passes (success, large incl.
>256B, partial failure clears entire buffer, UNSUPPORTED clears, zero-length
no-backend, NULL+bad, concurrency) and is ASan/UBSan clean. Full module builds
and Windows/macOS native validation require the build/CI environment (not run
here).

No production changes beyond the implemented Commit 2/3 scope; see git history
for the implementation commits.

## 10. FreeBSD build failure and fix (2026-12-20)

FreeBSD build failed linking `libuno_sal.so.3`:

    ld.lld: error: duplicate symbol: osl_secure_random_fill

Cause: both `osl/unx/secure_random.c` (OSL backend, defines
`osl_secure_random_fill`) and `rtl/source/secure_random.c` (RTL API with the
private injectable seam) were registered as `secure_random.obj` in the sal shared
build, so the two different sources collided on the same object basename in the
combined sal shared link (the sal shared lib is built from the rtl/source
slo/obj list but also merges osl/unx objects, as it does with e.g. `security.o`).

Fix (commit `46b60c2648`, Commit 2 + fixes): renamed the RTL implementation to
`rtl/source/secure_random_api.c` (object `secure_random_api.obj`) so it no longer
collides with the osl backend object `secure_random.obj`. Updated
`rtl/source/makefile.mk` (SLOFILES/OBJFILES) and the APP3 QA link (which had a
bogus `rtl_secure_random.obj` reference; now links `secure_random_api.obj` plus
the osl `secure_random.obj`). Updated the test-hook comment.

Verified on Linux after the rename: rtl impl compiles clean (-Wall -Wextra);
`rtl_createUuid` still emits correct RFC 4122 v4/variant UUIDs (10k) and aborts
on entropy failure. Public API/headers/consumers unchanged.

### Follow-up fix (2026-12-20): package header declarations (oox build)

After the RTL rename fix, the oox build failed in `main/package`:

  ZipPackageFolder.cxx:297: out-of-line definition of 'saveChild' does not
    match any declaration
  ...:333/722/734: too few arguments, expected 5, have 4
  ZipPackageFolder.cxx:685: out-of-line definition of 'saveContents' does not
    match any declaration
  ...:722/734: too few arguments, expected 7, have 6
  ZipPackage.cxx:1249: too few arguments, expected 5, have 4

Cause: Commit 3 changed the `ZipPackageFolder.cxx` definitions and call sites to
drop the trailing `rtlRandomPool & rRandomPool` parameter (6/4 args) but missed
the declarations in `main/package/inc/ZipPackageFolder.hxx`, which still had the
old 5/7-arg signatures.

Fix (commit `46b60c2648`, Commit 2 + fixes): aligned the two declarations (dropped the pool
parameter) and removed the now-unused `rtlRandomPool` typedef. The secure
salt/IV generation in `saveChild` (`rtl_secure_random_getBytes`, fail-closed) is
unchanged. Re-run the oox/package build to confirm.
