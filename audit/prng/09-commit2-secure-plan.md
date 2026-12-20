# Commit 2 — Secure Randomness API: Implementation Plan

Phase 5, Commit 2 plan. **No production changes until this plan is reviewed.**
Commit 1 (streaming xoshiro256\*\* + SHA-256 mixing) is implemented, committed
(`38c8a47899`), and verified on Linux and FreeBSD amd64. This commit is
**independent of the GEN PRNG**: it adds a secure source backed directly by the
OS CSPRNG, fails closed, and does **not** migrate consumers (that is Commit 3).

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

| Platform | Facility | Per-call limit | Notes |
|----------|----------|----------------|-------|
| Linux | `getrandom(2)` (flags=0; or `getentropy(2)` as fallback) | `getrandom`: large; `getentropy`: 256 B | Prefer `getrandom`; loop for large. `getrandom` blocks until pool initialized (or `GRND_NONBLOCK`→`SYSTEM_FAILURE` per policy). Fall back to `getentropy`/`/dev/urandom` if `getrandom` unavailable (ENOSYS/old glibc). |
| FreeBSD | `getentropy(2)` | 256 B | Loop for >256 B. (`/dev/urandom` fallback if needed.) |
| macOS | `getentropy(2)` (10.12+) or `SecRandomCopyBytes` | `getentropy`: 256 B; `SecRandomCopyBytes`: large | Prefer `getentropy`; loop >256 B; `SecRandomCopyBytes` alternative. |
| Windows | `BCryptGenRandom(NULL, buf, len, BCRYPT_USE_SYSTEM_PREFERRED_RNG)` | large (single call) | Map NTSTATUS failure → `SYSTEM_FAILURE`; if BCrypt not available → `UNSUPPORTED`. |
| OS/2 | **not in Commit 2 scope** (owner: OS/2 out of scope) | — | If/when added: use the OS facility if confirmed; else `UNSUPPORTED` (fail closed). Document exclusion. |

Implementation approach per backend (see §3 files):
- Linux: a `secure_random_unx.c` (or extend `security.c`) that uses
  `getrandom(2)` with a fallback to `getentropy(2)` then `/dev/urandom`; loops
  to fill `nBytes`; zeroes buffer and returns error on failure.
  - Build-time: use feature detection (`getrandom` availability) or provide both
    and choose; do not require a specific glibc for the base build (use
    `getentropy` as the portable Unix path, `getrandom` where available). Given
    AOO targets old platforms, `getentropy` (available on Linux via glibc 2.25+
    and on FreeBSD/macOS) is the common Unix primitive; loop its 256 B limit.
- FreeBSD: `getentropy(2)`, loop for >256 B.
- macOS: `getentropy(2)` (loop >256 B) with `SecRandomCopyBytes` fallback/alternative.
- Windows: `BCryptGenRandom` (link `bcrypt.lib`); single call for any length.
- OS/2: excluded (returns `UNSUPPORTED` if a stub is needed to keep the API
  compiling on OS/2, documented — or omit the symbol there; decide; see §7).

Important: the **generic fill/loop/zero/error logic** should be shared (e.g. an
rtl-side or osl-side helper that takes a platform "fill N bytes into buffer"
callback/primitive), so the arbitrary-length/zero/error contract is implemented
once and platform files only provide the primitive. This keeps backend-independent
behavior consistent.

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
    stub (fail closed) OR the OS facility if confirmed. Owner: OS/2 out of scope;
    a stub that returns `UNSUPPORTED` keeps the API compiling on OS/2 with fail-
    closed semantics — recommended unless OS/2 is fully excluded from the build.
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

Note on layering: osl is the OS-abstraction layer — the right place for OS
CSPRNG calls. The public `rtl_secure_random_getBytes` can either (a) be the osl
entry point declared in `rtl/secure_random.h` and implemented in osl, or
(b) be a thin rtl wrapper calling an osl primitive. Recommend (a): implement
`rtl_secure_random_getBytes` in osl (it has the OS calls and the object-build
machinery), declare it in `sal/inc/rtl/secure_random.h`, export via `sal.map`.
This keeps rtl's GEN code untouched and puts the OS-specific code where osl
already organizes it. (If the team prefers rtl-only, mirror the sha256.obj
pattern with `.IF "$(OS)"` backends; either is acceptable — recommend osl.)

---

## 4. Error propagation and fail-closed details

- Generic driver: call platform primitive in a loop; on any error/short-fill:
  **zero the requested buffer region** (or the whole `nBytes`), return the
  mapped error (`SYSTEM_FAILURE`/`UNSUPPORTED`). Never return `NONE` with partial
  output.
- `getentropy` 256 B limit: loop, appending, until `nBytes` filled; if a single
  iteration fails mid-way, zero and return error (do not return partial success).
- `getrandom` early boot: decide block-vs-nonblock. Recommend block (flags=0)
  with documented behavior; if a fail-fast policy is preferred, use
  `GRND_NONBLOCK` and map `EAGAIN`→`SYSTEM_FAILURE`. (Document; owner to confirm
  if a specific policy is required.)
- Zeroing: use a constant-time-agnostic `memset` of the buffer on failure
  (zeroing is not secret-sensitive on the failure path; the buffer may contain
  prior data — zeroing it is the goal). Document that on error the buffer is
  zeroed.
- Windows: map `BCryptGenRandom` NTSTATUS failures → `SYSTEM_FAILURE`;
  detect BCrypt availability → `UNSUPPORTED` if truly unavailable.
- The function must not call into the GEN pool or any PRNG. Grep/test to enforce.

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

## 6. Test strategy (backend-independent + injectable failure)

Tests live in the sal QA (e.g. `sal/qa/rtl/random/` or a new
`sal/qa/rtl/secure_random/`), built like the existing APP1/APP2 targets
(compile a `.cxx` + link; the deterministic pattern from Commit 1 is the model).
Because the backends are platform-specific, make the **fill primitive injectable
for tests** so failure paths are testable on any platform:

- **Dependency injection for tests:** introduce an internal/test seam — e.g. the
  osl implementation routes through an internal function pointer/`setter` (test-
  only, not public) that the test replaces to (a) succeed, (b) fail after N
  bytes, (c) report "unavailable". Or, simpler and platform-independent: factor
  the generic loop/zero/error driver so the test can drive it with a fake
  primitive. Recommend the latter (test the shared driver with a fake primitive)
  so failure paths are backend-independent and run on Linux/FreeBSD/CI.
- **Tests:**
  - Happy path: fill 0/1/16/32/255/256/257/1000/65536 bytes; verify non-degenerate
    and (for determinism of the harness) that successive calls differ; verify
    0-length no-op and NULL-buffer-with-0 accepted.
  - Invalid args: `NULL` buffer with `n>0` → `INVALID_ARGUMENT`.
  - Failure injection (fake primitive returns error mid-fill): expect
    `SYSTEM_FAILURE` (or mapped) **and buffer zeroed** (verify no partial material
    remains — e.g. fill a canary, force failure, assert zeroed).
  - "Unavailable" (fake primitive reports unsupported) → `UNSUPPORTED`, buffer
    zeroed, no GEN fallback (instrument to assert GEN not called).
  - Arbitrary length / `getentropy` 256 B limit: request >256 B (exercises the
    loop) on Linux/macOS; on FreeBSD too. Verify correct total length and no
    partial on failure mid-loop.
  - Threading: concurrent fills produce distinct valid bytes (stateless).
  - No-GEN-fallback: static/instrumentation check that the secure path never
    calls `rtl_random_*` or the GEN generator (code review + optional symbol/
    call test).
- Build the test like the existing QA APP targets; add to the sal QA makefile
  (model on `rtl_random` APP1 and the Commit-1 APP2 deterministic pattern).
- The injectable-failure tests must be **backend-independent** (run on Linux and
  FreeBSD), per the owner's requirement.

Note: the real OS backends are platform-specific and should be compile-checked on
each target (Linux/FreeBSD at minimum; Windows/macOS if available); OS/2 stub
compile-checked if included. The injectable driver tests the contract cross-platform.

---

## 7. Open items / decisions to confirm before implementation

1. **Placement:** osl implementation (recommended, per §3) vs rtl-only. Confirm.
2. **Unix backend strategy:** one `osl/unx/secure_random.c` with `#if defined(__linux__)/__FreeBSD__/__APPLE__` branches, vs per-OS files (`secure_random_linux.c` etc.) matching osl's granularity. Recommend per-OS files if osl already splits that finely; else one unx file with branches. Confirm.
3. **`getrandom` vs `getentropy` on Linux:** prefer `getrandom` with `getentropy`/`/dev/urandom` fallback, or `getentropy`-only for portability across old glibc. Recommend `getentropy` as the common Unix primitive with `getrandom` where available (or feature-detect). Confirm.
4. **Early-boot / blocking policy** for `getrandom` (block vs `GRND_NONBLOCK`→error). Recommend block, documented; confirm if fail-fast preferred.
5. **OS/2:** UNSUPPORTED stub (keeps API compiling, fail closed) vs full exclusion vs real facility. Recommend UNSUPPORTED stub unless OS/2 is fully excluded. Confirm.
6. **Windows BCrypt linkage:** ensure `bcrypt.lib` is linked in the w32 osl target (or rely on existing). Confirm; may need a lib addition in `MAKEFILE.MK`.
7. **Zeroing on failure:** full `nBytes` zeroing vs the written prefix. Recommend full `nBytes` (simple, strong guarantee); confirm.
8. **Export surface:** exactly `rtl_secure_random_getBytes` exported (helpers internal). Confirm; ensure `sal.map` addition and that the header is the only public surface.
9. **Test seam:** fake-primitive driver (recommended, backend-independent) vs internal function-pointer setter. Recommend the shared-driver-with-fake-primitive approach. Confirm.

These do not block starting implementation if the team is comfortable with the
recommendations; they must be resolved before code freeze for Commit 2.

---

## 8. Deliverables / commit boundaries

- Commit 2 (this plan's scope): public header, osl per-platform secure backends
  (+ shared driver), `sal.map` export, makefile registration per platform,
  backend-independent + injectable-failure tests. **No consumer migration.**
- Commit 3 (later): migrate security-sensitive consumers (#1–#6, and decide
  #7–#9) to `rtl_secure_random_getBytes`, with fail-closed error propagation
  (see `07-implementation-plan.md` §6 for the ZIP/Office export specifics).
- Docs updated (`07`, `08`) with this plan and its verification results.

No production changes until this plan is reviewed and Commit 2 authorized.
