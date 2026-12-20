# SAL Random API Contracts (Phase 5 — implementation contracts)

Drafted for review. This document pins the implementation contracts for Commit 1
(GEN streaming pool) and Commit 2 (secure API) so these are **not** left to the
coding agent to decide while editing `random.c`. It complements
`07-implementation-plan.md` (decisions, sequencing, error propagation) and
`01`–`06` (inventory, evaluation, benchmarks, platform feasibility).

No production changes until this contract is reviewed and Commit 1 authorized.

Key owner decisions reflected here:
- `addBytes` mixing = **SHA-256-based state replacement** (diffusion), not a
  custom xoshiro mixer; SHA-256 is for **mixing only**, not to make xoshiro
  cryptographic; **not** used for ordinary `getBytes` (that stays xoshiro256\*\*).
- GEN thread-safety = per-pool mutex; independent pools; no global mutable PRNG
  state; no global lock around ordinary generation; destruction requires no
  in-flight operation.
- Secure API = separate, additive, direct platform CSPRNG, fail-closed, arbitrary
  length, no GEN fallback, no success with partial output, clear partial buffer
  on failure where safe.

**Open dependency finding (must be resolved before the mix is final):** SAL/rtl
has **no SHA-256** (its digest API is MD2/MD5/SHA-1/SHA-1-HMAC only — see §1.4)
and rtl does not link OpenSSL. See §1.4 for options and a recommendation.

---

## 1. `addBytes()` mixing construction (Commit 1)

### 1.1 Scope
Applies to the streaming xoshiro256\*\* pool (strategy B). `addBytes` is a
mixing operation only; it does not produce output. Ordinary output uses
xoshiro256\*\* directly (no hash per `getBytes`).

### 1.2 Construction (exact)
Given pool state `S` = four `u64` words `s0,s1,s2,s3` (256 bits), a per-pool
mixing counter `m` (64-bit, incremented per `addBytes` call), and input buffer
`p` of length `n` (bytes):

1. Serialize the current state and counter into a canonical byte buffer:
   - `s0,s1,s2,s3` each little-endian `u64` (8 bytes, fixed order), then
   - `m` little-endian `u64` (8 bytes), then
   - `n` as a fixed-width width (e.g. 8-byte little-endian length, to avoid
     ambiguity), then
   - the `n` input bytes verbatim.
   (Use a fixed, documented serialization; little-endian and explicit length
   field so the hash input is unambiguous across callers/platforms.)
2. Increment the per-pool mixing counter `m` (after or before hashing — pick one
   and document; recommended: increment first so the counter differs per call
   even if the same state/input are re-mixed).
3. Compute `h = SHA-256( canonical_buffer )` (32 bytes = 256 bits).
4. Replace the xoshiro state with `h`: `s0 = h[0..7]`, `s1 = h[8..15]`,
   `s2 = h[16..23]`, `s3 = h[24..31]` (little-endian word extraction, matching
   the serialization convention).
5. **Non-zero guarantee:** if the resulting 256-bit state is all zero (SHA-256
   output all-zero — negligible but must be handled), re-run the hash with the
   counter incremented once more (or flip a defined bit) until non-zero. xoshiro256
   requires a non-zero state; define this deterministically.
6. The pool is now in the new state; the next `getBytes` starts from it (no
   extra output consumed by the mixing step).

Properties:
- **Immediate:** the mixed state is in effect before the next `getBytes`.
- **Deterministic:** same (state, counter, input) → same new state. (The counter
  is per-pool state, so determinism is per-pool-sequence; a pool's output after
  a given sequence of addBytes/getBytes is reproducible if the whole sequence is.
  There is no "seed alone reproduces output" promise unless a deterministic
  test-seeding interface exists.)
- **Diffusion:** SHA-256 provides cryptographic diffusion; caller data is not
  XORed directly into state.
- **Not a security claim:** this mixing does not make xoshiro a CSPRNG; it is a
  well-defined state update. The secure path (§3) is separate and is the CSPRNG.

### 1.3 Counter and state details
- Per-pool `m` starts at 0 (or a fixed seed) on `createPool` and increments on
  every `addBytes`. It is part of the pool state (protected by the per-pool
  mutex, §2).
- If `addBytes` is called with `n == 0` and non-null `p`: the owner's current
  contract allows it (mixes nothing). Decision: **still hash?** Recommended:
  with `n==0` there is no input; to preserve "mixes nothing → no effective
  change" semantics while keeping the counter deterministic, either (a) return
  `E_None` without changing state (pure no-op), or (b) hash state+counter+empty
  input. Pick (a) no-op for `n==0` to keep "adds nothing" intuitive, OR (b) if
  a counter bump is desired. **Recommend (a) no-op, `E_None`, state unchanged** —
  but this must be a single documented choice and covered by a test. (Flagged in §6.)
- `p == NULL` with `n > 0` → `E_Random_E_Argument`. **Current code also
  returns `E_Argument` when `p == NULL` even if `n == 0`** (it tests
  `pBuffer == NULL` independent of length — verified in `random.c`:
  `if ((pImpl == NULL) || (pBuffer == NULL)) return E_Argument;`). Preserve
  that: null buffer is always `E_Argument`, including n==0. A **non-null**
  buffer with `n == 0` is the valid "mixes nothing" case; recommended handling
  is a no-op (`E_None`, state unchanged) — see the n==0 decision in §6 item 3.

### 1.4 SHA-256 dependency — RESOLVED: Option A (owner-approved)

**Verified:** SAL/rtl's digest API (`main/sal/inc/rtl/digest.h`) supports only
MD2, MD5, SHA-1, HMAC-MD5, HMAC-SHA1 — no SHA-256 — and `main/sal` has no
SHA-256. The only SHA-256 sources in the tree are prebuilt third-party build
artifacts (curl/python/rasqal `.o`/`.so`/tarballs under `unxlngx6.pro/.../misc/build`
and `.libs`), not clean source-level implementations rtl could depend on
dependency-licensably. **Option A selected:** implement a self-contained
FIPS 180-4 SHA-256 inside `main/sal/rtl/source` (`sha256.c`/private
`sha256.h`), private to rtl, no new public digest API, no OpenSSL/higher-level
dependency, no circular dependency. (Files added: `main/sal/rtl/source/sha256.c`,
`sha256.h`, and `sha256.obj` added to `main/sal/rtl/source/makefile.mk`.)

Implementation requirements (owner): follow FIPS 180-4 exactly; include
copyright/licensing notices; fixed-width integers, no UB; known-answer tests
from standard vectors; incremental and boundary-length tests; keep the
interface private to sal/rtl. (Verified: KAT for `""`, `"abc"`, the 56-byte
multi-block vector, and incremental==one-shot for lengths 0..299 with mixed
chunk sizes all pass, under ASan/UBSan.)

### 1.5 Performance note
`addBytes` is expected to be a cold path (consumers seed once or rarely); the
SHA-256 cost per `addBytes` is acceptable and must be benchmarked but is not a
hot-path concern. Ordinary `getBytes` must **not** hash (xoshiro256\*\* directly)
to preserve the streaming performance objective.

---

## 2. GEN locking and pool-lifetime contract (Commit 1)

### 2.1 Contract (owner-resolved)
- Each `rtlRandomPool` has **independent state**; pools do not share PRNG state.
- **Different pools:** concurrent operations are fully independent (no shared
  mutable state; no process-global PRNG state).
- **Same pool:** concurrent `getBytes` and `addBytes` are **serialized** (mutual
  exclusion per pool). The pool is not safe for concurrent unsynchronized use;
  the implementation provides the serialization.
- **Destroy:** `rtl_random_destroyPool` requires that no operation on that pool
  is still in progress (caller responsibility; if the implementation tracks
  in-flight ops it must ensure safety — recommend the documented contract that
  the caller must not destroy while another thread uses the pool, and optionally
  an in-flight counter to make misuse detectable/defined). Keep it simple: a
  per-pool mutex protects get/add; destroy should either take the mutex (and
  document that concurrent destroy+use is a race) or use a refcount. **Recommend:
  per-pool mutex for get/add; document destroy as "no concurrent use", with an
  optional in-flight counter to block/flag misuse.**
- **No process-global mutable PRNG state.** The existing static pools in
  consumers are each independent objects; the library must not introduce global
  PRNG state. (A process-global *seed entropy source* is fine if immutable/read-
  only, but no global mutable generator state.)
- **No global lock around ordinary generation.** The mutex is per-pool; distinct
  pools proceed concurrently without contending on a global lock.

### 2.2 Implementation notes
- Per-pool mutex (e.g., `osl::Mutex` or a platform primitive stored in the pool
  handle) acquired around `getBytes` and around `addBytes`. Lock ordering:
  single lock, no nested locks (avoid deadlock); destroy must not deadlock with
  a concurrent get/add per the lifetime contract.
- The state, mixing counter, and any scratch are all inside the pool (private
  opaque struct), protected by the mutex. `getBytes` may release the lock only
  if it can guarantee atomicity for the requested length — simpler: hold the
  lock for the whole call (correctness first; optimize later if measurement
  justifies). Given `getBytes` can be large, note the tradeoff: holding the lock
  for the entire call serializes large requests; an alternative is chunked
  generation with a defined boundary, but that changes the "all-or-nothing"
  semantics of the buffer. **Recommend holding the lock for the whole call for
  v1** (simple, correct), and document that a single large `getBytes` blocks
  same-pool operations; re-evaluate under measurement.
- Existing static-pool consumers (Commit 4) benefit: this per-pool serialization
  gives a defined behavior for concurrent use of a static pool, but Commit 4
  still addresses the design (per-thread vs global) separately. This contract
  makes the static pools *safe* under concurrent get/add (via the per-pool lock)
  without requiring the Commit-4 redesign — note the relationship and avoid
  duplicating locking in consumers.

### 2.3 Error/atomicity
- `getBytes` fills the output buffer; on any internal failure (none expected in
  v1 beyond argument errors) the contract is all-or-nothing for the buffer:
  either the full `nBytes` are written or the buffer is not partially adopted
  (for GEN, failures are essentially only argument errors; no allocation in the
  steady-state path if preallocated). Define: argument errors return
  `E_Random_E_Argument` and do not modify the buffer.
- `addBytes` with invalid args returns `E_Random_E_Argument` and does not change
  state.

---

## 3. Secure API declaration and error semantics (Commit 2)

### 3.1 Declaration (owner-proposed, finalized)
New header (e.g. `rtl/secure_random.h`) and export (additive):

```c
#if defined(_WIN32) || defined(__CYGWIN__)
#  ifdef RTL_DLL_EXPORT
#    define RTL_SECURE_API __declspec(dllexport)
#  else
#    define RTL_SECURE_API __declspec(dllimport)
#  endif
#else
#  define RTL_SECURE_API
#endif

typedef enum {
    RTL_SECURE_RANDOM_ERROR_NONE = 0,
    RTL_SECURE_RANDOM_ERROR_INVALID_ARGUMENT,
    RTL_SECURE_RANDOM_ERROR_SYSTEM_FAILURE,
    RTL_SECURE_RANDOM_ERROR_UNSUPPORTED
} rtlSecureRandomError;   /* distinct type (owner-approved), not rtlRandomError */

RTL_SECURE_API rtlSecureRandomError SAL_CALL
rtl_secure_random_getBytes(void *pBuffer, sal_Size nBytes)
    SAL_THROW_EXTERN_C;
```

This distinct type (owner-approved) avoids confusion with the existing
`rtlRandomError` and makes the security API's contract explicit.

### 3.2 Semantics (owner-resolved)
- **Direct platform CSPRNG**; no dependency on, and **no fallback to**, the GEN
  pool or any PRNG.
- **Arbitrary length:** support `nBytes` of any size; split internally across
  backend calls when a backend call has a limit (e.g. `getentropy` 256 B/call)
  and continue until `nBytes` are filled or an error occurs.
- **Explicit error on failure**; never return success with partially initialized
  output.
- **On failure: clear (zero) the partially written output buffer** before
  returning, where safely possible. Contract: on any non-`NONE` return, the
  buffer is zeroed (preferred: zero the full requested length) so residual key
  material does not remain.
- **Document** that successful calls return cryptographically suitable random
  bytes (suitable for keys/IVs/salts/tokens), seeded from the OS CSPRNG.
- **Settled semantics (owner):**
  - `addBytes`-equivalent: secure `nBytes == 0` → successful no-op; **null
    buffer accepted when `nBytes == 0`** (no-op).
  - Secure **null buffer with nonzero length** → `INVALID_ARGUMENT`.
  - Lock/destroy/seeding: GEN per-pool lock held for the entire operation; GEN
    destroy requires the caller to guarantee no in-flight operations; GEN
    deterministic seeding is an **internal test-only hook, never public**.
- GEN `addBytes` settled: `addBytes(NULL, 0)` → `E_Argument` (preserves existing
  behavior); `addBytes(valid, 0)` → successful no-op (no state/counter change).
- Do not fall back to GEN/W–H/PCG/time/zeros on secure failure.

### 3.3 Platform backend behavior (per `05`)
- Linux: `getrandom(2)` (flags 0); if unavailable/`ENOSYS`, `/dev/urandom`
  (or `getentropy`). Loop for large lengths; handle early-boot (block per
  policy; if fail-fast policy, `GRND_NONBLOCK` → `SYSTEM_FAILURE`).
- FreeBSD: `getentropy(2)` (loop >256 B) or `/dev/urandom`.
- Windows: `BCryptGenRandom(NULL, buf, len, BCRYPT_USE_SYSTEM_PREFERRED_RNG)`;
  map failures → `SYSTEM_FAILURE`; `UNSUPPORTED` if the API/provider is
  unavailable on the target.
- macOS: `getentropy(2)` (loop >256 B) or `SecRandomCopyBytes`; map failures.
- OS/2: if a facility is confirmed, use it; otherwise `UNSUPPORTED` (fail
  closed) and document the exclusion. **No weak fallback.**
- Backend mapping: "platform facility missing/not compiled" → `UNSUPPORTED`;
  "runtime failure (errno/GetLastError/return code)" → `SYSTEM_FAILURE`;
  bad args → `INVALID_ARGUMENT`.

### 3.4 Partial-output clearing (detail)
Implementation: track how many bytes were written before failure; zero that
range (or the full `nBytes`) before returning the error. Prefer zeroing the full
requested length on any failure for a simple, strong guarantee ("on error the
buffer is zeroed"). Note zeroing a buffer the caller may not expect modified on
error is acceptable and documented; it prevents residual key material.

---

## 4. ABI / export implications

- GEN (Commit 1): no signature/ABI change; opaque handle; internal struct may
  change (added mutex, counter, xoshiro state instead of digest+buffer). Existing
  exports unchanged. Behavior/output bytes change (documented; no in-tree golden
  tests — verified in `07`/`01`).
- Secure API (Commit 2): **additive** new symbol(s) exported via
  `main/sal/util/sal.map` (and the build manifest for the platform). New header.
  No existing symbol altered. `UNSUPPORTED`/fail-closed behavior must compile on
  all platforms (the function exists; it returns errors where no backend), so
  builds don't break on OS/2 etc. unless the team chooses to exclude the symbol
  there (documented).
- The secure enum/typedef: decide distinct vs extended (§3.1) — affects the
  header/ABI surface but is additive if a new type is used.
- Thread-safety annotations/documentation: add to headers (contract, not ABI).
- If SHA-256 is added to rtl (§1.4 Option A/B), it's internal (Option A) or
  additive API (Option B); either must be build-clean on all primary targets.

---

## 5. Tests (Commit 1 mixing/concurrency/args; Commit 2 secure/fail-closed)

### 5.1 Mixing (GEN addBytes)
- **Determinism:** same initial state + same sequence of addBytes/getBytes →
  same output (requires a deterministic seeding hook for tests, internal/test
  only; or seed pools identically via a test-only setter). Without such a hook,
  test mixing *relative* properties instead.
- **AddBytes changes output:** get bytes, addBytes(X), get more → differs from
  continuing without the addBytes (and from a fresh pool's corresponding output
  where applicable).
- **Diffusion/non-XOR:** verify that a single added bit/byte changes a large
  fraction of subsequent output (avalanche), i.e., not a linear/XOR relation.
- **State non-zero:** after many addBytes, state never all-zero (internal
  invariant; expose via test hook or behavior).
- **n==0:** behavior matches the chosen contract (§1.3) and does not corrupt
  state/output.
- **Arbitrary lengths:** getBytes of 1..N (incl. tails not multiple of 8) correct
  and consistent with a reference implementation of the same construction
  (known-answer test if a deterministic hook is added).
- **Counter/increment:** repeated addBytes with same input but successive calls
  yields different state/output (counter included) — confirms counter is used.

### 5.2 Concurrency (GEN)
- Different pools: parallel get/add on many pools → correct, no cross-talk
  (outputs match per-pool sequential reference where determinism is available).
- Same pool: parallel get/add → serialized; no corruption/crash; results equal
  some sequential interleaving (with a deterministic hook, equals the serialized
  result; without, assert no corruption and length correctness).
- Lifetime: destroy-while-in-use is documented as misuse; if an in-flight counter
  is implemented, test that it detects/blocks per design (or at least that the
  documented contract is clear). Do not test use-after-free as desired behavior.
- No global mutable state: run many pools concurrently and verify independence
  (e.g., two pools never produce identical streams when seeded differently).

### 5.3 Invalid arguments (GEN and secure)
- GEN: null pool / null buffer (with n>0) → `E_Random_E_Argument`, no state change;
  n==0 null-buffer behavior per current code (verify).
- Secure: null buffer with n>0 → `INVALID_ARGUMENT`; n==0 → defined (`NONE` or
  `INVALID_ARGUMENT` — pick and test); no partial output on error.

### 5.4 Secure backend failures (injected)
- **Fault injection:** wrap/simulate the backend to fail (e.g., return error /
  simulate `getrandom` failure, `/dev/urandom` unreadable, BCrypt failure) →
  assert `SYSTEM_FAILURE` (or mapped code), buffer **zeroed**, no GEN fallback
  (instrument to confirm GEN not called), no success-with-partial.
- `UNSUPPORTED`: simulate platform without backend → returns `UNSUPPORTED`, no
  weak output.
- Arbitrary lengths and >256 B splitting: correctness and no partial on error.
- Threaded: concurrent secure fills → distinct valid bytes; on injected failure
  during concurrency, failing calls error and succeed calls valid (no cross-
  contamination).
- Success-path: documented CSPRNG suitability (no testable "unpredictability"
  assertion beyond distribution/smoke; rely on OS backend).

### 5.5 Init-latency regression (Commit 1)
- Benchmark/guard: `createPool` + small `getBytes` is ns-scale (not µs); fails
  CI if it regresses to the old ~38–40 µs (generous threshold). Confirms the
  1023-fill removal.

---

## 6. Finalized decisions (owner, 2026-12-19) and remaining build-verification

Settled by the owner and reflected above:
- SHA-256: **Option A** — self-contained FIPS 180-4 SHA-256 inside `sal/rtl`,
  private (no public digest API, no OpenSSL/higher-level dep, no circular dep).
  Files: `main/sal/rtl/source/sha256.c`, `sha256.h`, `sha256.obj` in the rtl
  makefile. KAT + incremental/boundary tests pass (ASan/UBSan clean).
- Secure error enum: distinct `rtlSecureRandomError` (four members as specified).
- `addBytes(NULL, 0)` → `E_Argument` (preserve existing); `addBytes(valid, 0)`
  → successful no-op (no state/counter change).
- Secure API: `nBytes == 0` → successful no-op, null buffer accepted; null
  buffer with nonzero length → `INVALID_ARGUMENT`.
- GEN lock: hold per-pool mutex for the entire operation.
- GEN destroy: caller must guarantee no in-flight operations.
- Deterministic seeding: internal test-only hook (`__rtl_random_setTestSeed`),
  never public.
- Secure failures: fail closed; zero output buffer where safely possible.

Remaining (build-system / Commit 2) items, not design:
- The test-only hook `__rtl_random_setTestSeed` is a **local** (non-exported)
  symbol (sal.map `local:` block). The deterministic QA test must reach it:
  either link the static lib where local symbols resolve, or the hook is
  declared in the private `random_test_hook.h` included by the test. Verify the
  actual QA link behavior in the real build; if a shared-lib export is required
  for the test, that is a build/plumbing decision to confirm before Commit 1
  sign-off (the hook remains non-public either way).
- Commit 2 (secure API + backends + fail-closed) is separate and not part of
  Commit 1.

---

## 7. Files (implementation reference for Commit 1)

- `main/sal/rtl/source/random.c` — rewritten: streaming xoshiro256\*\* state,
  per-pool `oslMutex`, mixing counter, SHA-256-based `__rtl_random_mixPool`,
  `__rtl_random_readPool`, `createPool/getBytes/addBytes/destroyPool`,
  `__rtl_next_entropy_u64`, `__rtl_make_seed`, private `__rtl_random_setTestSeed`.
- `main/sal/rtl/source/sha256.c` / `sha256.h` — **new**: private FIPS 180-4
  SHA-256 (verified: KAT + incremental boundaries 0–299 pass, ASan/UBSan clean).
- `main/sal/rtl/source/random_test_hook.h` — **new**: private declaration of
  `__rtl_random_setTestSeed` (with `extern "C"` guard), internal test-only.
- `main/sal/rtl/source/makefile.mk` — add `sha256.obj` to SLOBJ/OBJFILES.
- `main/sal/qa/rtl/random/rtl_random_stream.cxx` — **new**: public-API behavioral
  tests (independence, arbitrary lengths/tails, addBytes changes output,
  addBytes(0) no-op, null/arg errors, distribution smoke).
- `main/sal/qa/rtl/random/rtl_random_stream_deterministic.cxx` — **new**:
  deterministic/KAT test; compiles `random.c` + `sha256.c` directly (private
  hook/SHA-256 without exporting), links `$(SALLIB)` for osl/rtl-alloc (archive
  lazy-pull avoids duplicate `rtl_random_*`).
- `main/sal/qa/rtl/random/makefile.mk` — add `APP2` target
  (`rtl_Random_Deterministic`) for the deterministic test.
- `main/sal/util/sal.map` — **no change** (hook and SHA-256 stay private/local;
  GEN public symbols unchanged).

Measured on this host (x86_64 Linux, gcc/clang -O2, standalone with stubs for
osl/rtl-alloc; real-build numbers may differ):
- `createPool`+`destroyPool` ≈ 2.6 µs (was ~38 µs with the 1023 fill + MD5);
  no 1023-byte buffer, no per-get MD5 rekey.
- Streaming `getBytes` throughput is xoshiro256\*\* (see `04`).
- `addBytes` cost = one SHA-256 (cold path; acceptable, not hot).

## 8. Integration checklist (to run in the real build environment before Commit 1)

Per the owner's gate, the implementation is preserved as-is pending these
in-tree integration checks (none of which require changing the implementation
unless a check fails):

1. **Build `sal/rtl` via gbuild** (the real infrastructure, not the standalone
   harness). Confirm `sha256.obj` compiles and links into both the static and
   shared rtl outputs.
2. **Run the existing `qa_rtl_random`** (`rtl_random.cxx`) — confirm no
   regressions (parameter errors, no-overflow, distribution).
3. **Run `rtl_Random_Deterministic`** (new APP2 target) — SHA-256 KAT,
   incremental boundaries, deterministic seeding, mixing, seed-0 non-degenerate.
4. **Verify `sha256.c/.h` inclusion in all platform build configs** — the
   `sha256.obj` addition is in the rtl `SLOBJ`/`OBJFILES` lists; confirm it
   builds for Linux/GCC/Clang, FreeBSD/Clang/GCC, Windows/MSVC, macOS/Clang,
   and assess OS/2 (SHA-256 is portable C, but confirm the build includes it
   everywhere rtl builds, or the mix simply isn't used there).
5. **Exported symbols / test-hook privacy** — confirm `rtl_random_createPool/
   destroyPool/addBytes/getBytes` are the only `rtl_random_*` exports and that
   `__rtl_random_setTestSeed` and `rtl_sha256_*` are **not** exported (they are
   local/private; `sal.map` `local: *` covers the hook; SHA-256 is internal to
   rtl). Confirm the deterministic test's inclusion of `random.c`/`sha256.c`
   does not cause duplicate `rtl_random_*` symbols with `$(SALLIB)` — if it
   does, link APP2 against the rtl objects (not the exporting sal lib) instead.
6. **ThreadSanitizer** run (if available) on concurrent `getBytes()`/`addBytes()`
   on the same and different pools — expect no reports (per-pool mutex;
   cross-pool independent).
7. **Full SAL/RTL test suite** regression run.

### Build-plumbing note for APP2 (deterministic test)
`rtl_random_stream_deterministic.cxx` is compiled as C++ and **links** the C
objects `sha256.o`/`random.o` (APP2OBJS) — it does not include the `.c` files
(ca8bbd3486) — and includes the private headers by relative path (ba2858a4fc).
Its `APP2STDLIBS` includes `$(SALLIB)`. In the FreeBSD build this linked cleanly
(no duplicate `rtl_random_*`, no `undefined main`) and the test passed 6/6; if a
future build does report duplicate symbols, link APP2 without `$(SALLIB)` (or
against only the rtl objects) — resolve on the actual linker result, not
preemptively. This is build plumbing, not an implementation defect.

## 9. Linux verification results (run before FreeBSD, 2026-12-19)

Executed on Linux (WSL, gcc + clang) against the committed code, with stubbed
osl/rtl-alloc (real deps in the AOO build):

- **Behavioral (public API):** ALL PASS — pool independence, lengths 0–299
  (incl. tails), `addBytes` changes subsequent output, `addBytes(valid,0)` no-op,
  `addBytes(NULL,0)`/`(valid,NULL,0)`/`getBytes(NULL,..)` → `E_Argument`.
- **Deterministic/KAT:** ALL PASS — SHA-256 FIPS vectors (`""`, `"abc"`,
  56-byte multi-block), incremental==one-shot for lengths 0–299, determinism via
  the private hook (5 rounds), `addBytes` changes output, seed-0 non-degenerate.
- **Concurrency:** PASS — 8 threads × 200k `getBytes`/`addBytes` on one pool,
  0 failures; init(create+get16+destroy) ≈ 1.3 µs; `getBytes` 16 MB ≈ 210 MB/s
  (GCC) / 294 MB/s (Clang).
- **ThreadSanitizer:** PASS — no races/reports on concurrent same-pool
  `getBytes`/`addBytes` (per-pool mutex working); different pools independent.
- **ASan/UBSan:** behavioral, deterministic/KAT, and concurrency pass with no
  memory errors/UB. (A quick harness leaked pools on some paths — harness
  artifact; the real QA test destroys pools.)
- **Strict build:** `random.c`/`sha256.c` compile with `-Wall -Wextra` and zero
  warnings under GCC **and** Clang (FreeBSD uses Clang).
- **In-tree QA tests compile/run** under Clang: `rtl_random_stream.cxx` (public API)
  as-is; `rtl_random_stream_deterministic.cxx` after three fixes — ca8bbd3486
  (link C impl objects instead of including `.c`, avoiding a
  `SAL_THROW_EXTERN_C`/exception-spec mismatch), ba2858a4fc (include the private
  headers via relative path `../../../rtl/source/...`, since they are not on the
  QA build's include path; the FreeBSD build failed with
  `fatal error: 'random_test_hook.h' file not found` before that), and
  eff6eed894 (**add `main()`** — the APP2 link previously had `undefined symbol:
  main` and the binary segfaulted, `dmake Error code 139`; the existing
  `rtl_random.cxx` defines its own `main`, and this now matches). With the fix,
  the deterministic test compiles, links, and passes all assertions under Clang.

Not run here (owner on FreeBSD): gbuild checks 1–7, FreeBSD amd64, and OS/2
(out of scope). TSan/ASan clean is evidence, not a FreeBSD guarantee.

## 10. FreeBSD verification results (build-prng.txt, 2026-12-19)

The FreeBSD ports build (`apache-openoffice-devel-5.1.179`, `-DFREEBSD -DCLANG`)
**completed successfully** ("Multiprocessing build is finished" ... "Successful
packaging process!", no errors). Relevant results:

- `rtl_Random` (existing APP1 / `qa_rtl_random`): **`[ PASSED ] 10 tests.`**
- `rtl_Random_Deterministic` (new APP2): built by linking
  `rtl_random_stream_deterministic.o` + `sha256.o` + `random.o` (the C-objects
  model — no duplicate symbols, no `undefined main`), ran, and
  **`[ PASSED ] 6 tests.`** (3 Sha256 KAT/boundary + 3 Streaming: deterministic
  seeding, mixing differs, seed-0 non-degenerate).
- The two earlier FreeBSD failures were fixed and do not recur:
  - `fatal error: 'random_test_hook.h' file not found` → fixed by ba2858a4fc
    (relative includes).
  - `undefined symbol: main` / `Error code 139` (segfault) → fixed by eff6eed894
    (added `main()` to the deterministic test).

Remaining/limited: OS/2 not done (out of scope). ThreadSanitizer on FreeBSD and
a full SAL/RTL regression sweep were not separately evidenced in this log (the
build itself passed); those can be run on demand. The deterministic APP2 still
links `$(SALLIB)` plus `sha256.o`/`random.o`; this build showed no duplicate
`rtl_random_*` symbols, so no linkage change was needed.

When the seven integration checks pass, the eventual Commit 1 (implementation
+ tests together) should be accompanied by a report recording:
1. The actual gbuild targets built (rtl static+shared; `qa_rtl_random`,
   `rtl_Random_Deterministic`).
2. Existing and new QA results (including any ASan/TSan runs).
3. Platform coverage, explicitly including FreeBSD amd64 (and the other primary
   targets), and OS/2 assessment.
4. Export and test-hook visibility checks (only the four `rtl_random_*` public;
   hook/SHA-256 not exported; APP2 duplicate-symbol resolution outcome).
5. Any unavailable checks, clearly identified as unavailable rather than passed.

The commit stays held until the seven checks in §8 pass; the implementation is
preserved as-is (no unrelated changes; no further edits unless an integration
check exposes a concrete defect).

## 11. Commit report structure (when the gate passes)

When the seven integration checks pass, the eventual Commit 1 (implementation
+ tests together) should be accompanied by a report recording:
1. The actual gbuild targets built (rtl static+shared; `qa_rtl_random`,
   `rtl_Random_Deterministic`).
2. Existing and new QA results (including any ASan/TSan runs).
3. Platform coverage, explicitly including FreeBSD amd64 (and the other primary
   targets), and OS/2 assessment.
4. Export and test-hook visibility checks (only the four `rtl_random_*` public;
   hook/SHA-256 not exported; APP2 duplicate-symbol resolution outcome).
5. Any unavailable checks, clearly identified as unavailable rather than passed.

The commit stays held until the seven checks in §8 pass; the implementation is
preserved as-is (no unrelated changes; no further edits unless an integration
check exposes a concrete defect).

### Verified by inspection (no build needed)
- `sha256.obj` present in rtl `SLOBJ` (static) and `OBJFILES` (shared) lists.
- `__rtl_random_setTestSeed` and `rtl_sha256_*` not in the `sal.map` global
  export list (only the four `rtl_random_*` public symbols are) → hook/private.
- Public `rtl_random_*` signatures and opaque `rtlRandomPool` unchanged.
- Both `random.c`/`sha256.c` compile with `-Wall -Wextra` standalone.

---

## 12. Commit 2/3 implementation and validation results (2026-12-20)

Implemented and committed (46b60c2648, Commit 2 + fixes: API/backends, QA
test, and consumer migration), following the 09 plan:

- **API/backends:** `rtl_secure_random_getBytes` (rtl) over `osl_secure_random_fill`
  (osl/unx|osl|w32|os2). Linux `getrandom(2)` (EINTR/partial loop, blocking, no
  weaker fallback); FreeBSD/macOS `getentropy(2)` looped for 256 B/call (macOS
  `SecRandomCopyBytes` fallback); Windows `BCryptGenRandom`+`bcrypt.lib`; OS/2
  `UNSUPPORTED`. Fail-closed: on any error the entire buffer is cleared with a
  non-optimizable volatile clear and the error is returned; no GEN/weak fallback.
  Private injectable seam `__rtl_secure_random_setFill` (not exported). Registered
  in osl/rtl makefiles and `sal.map`.
- **Consumer migration (Commit 3):** docpasswordhelper (throws on failure),
  ZIP salt/IV (`ZipPackageFolder` aborts save on failure; removed the time-seeded
  pool in `ZipPackage.cxx`), XML W3C padding, WW8 .doc IDs (ww8par/wrtww8),
  Excel .xls doc ID + stream salt (xeroot/xestream), UUIDv4 (`rtl_createUuid`,
  stateless, removed the static pool + mutex). All use fail-closed handling
  (abort/throw/set-failure); no weak fallback; unused `rtl/random.h`/
  `osl/time.h` includes removed.

### Linux validation (standalone, against committed code)
- Secure API test (standalone + in-tree `rtl_secure_random.cxx` logic): PASS —
  zero-length no-op without backend access, NULL+bad → INVALID_ARGUMENT, success
  incl. 257/1000/65536 (>256 split), partial failure clears the ENTIRE buffer,
  UNSUPPORTED clears, concurrency (8×5000), real 1 MB `getrandom` request.
- ASan/UBSan clean (no memory errors/UB). `-Wall -Wextra` clean (GCC+Clang) for
  the osl/rtl implementations.
- `rtl_createUuid` (stateless secure, `uuid.cxx`): **executed** — 10,000
  UUIDs all had correct RFC 4122 v4 version nibble (`byte6 & 0xF0 == 0x40`)
  and variant bits (`byte8 & 0xC0 == 0x80`), none all-zero (Linux getrandom
  backend, standalone harness). On injected entropy unavailability
  (`osl_SecureRandom_E_Unsupported`, backend writes nothing), `rtl_createUuid`
  **aborts (SIGABRT)** — verified in a forked child — i.e. it never returns
  uninitialized/weak material. The version/variant override (`uuid.cxx:108-109`)
  guarantees v4/variant regardless of CSPRNG output.

### Not run / environment-limited
- Full in-tree module builds (comphelper/package/xmlsecurity/sw/sc) and the gbuild
  QA targets: the container lacks the gbuild `build` tool/`SourceConfig.pm` and
  X libs for a full build; not run here (to be run on FreeBSD/CI).
- Windows/macOS native build+tests: not performed (no native results claimed);
  per the plan they are CI targets when secure randomness is validated there.

### Remaining limitations
- Windows/macOS native validation and a full SAL/RTL regression sweep are not
  established in this environment; run them on the respective native CI/build.
