# SAL Random Pool — Implementation Plan (Phase 5)

Prepared for review. **No production changes until this plan is reviewed and
implementation is authorized commit-by-commit.** This plan supersedes the
proposed 5-commit sketch with concrete files/functions, the 1023-byte-pool
investigation, API/ABI analysis, seed/lifecycle design, secure-backend design,
consumer migration, UUID/pipe decisions, tests, build commands, and rollback
boundaries.

Key inputs: `01`-`06`. The most important design finding carried in here:
**pool initialization (~38–40 µs) dominates small/fresh-pool consumers and is
more impactful than the xoshiro-vs-PCG64 choice** (see §3).

---

## 1. Findings carried into the plan

1. **Current pool init is expensive relative to the PRNG.** `rtl_random_createPool`
   → `__rtl_random_initPool` (`random.c:117-160`) fills a 1023-byte pool with
   ~1023 Wichmann–Hill doubles via `__rtl_random_seedPool` (`random.c:152-156`).
   Measured ~38–40 µs per fresh pool; candidates are ~90–1300 ns for seed+small
   get. Many consumers (SEC #1–#6) create/destroy a pool per call, so this
   dominates.
2. **No golden-byte / exact-output test dependency.** `main/sal/qa/rtl/random/
   rtl_random.cxx` checks parameter errors, no internal overwrite, and byte
   distribution (deviation < average) — not exact sequences. So changing the
   generator or pool strategy will change byte values but should not break
   assertions. (Still: verify no out-of-tree/on-disk format depends on exact
   bytes before committing — see §7.)
3. **`addBytes` mixes immediately** into the pool/digest (`__rtl_random_seedPool`
   XORs input into `m_pData` and rehashes). It is not buffered. Its semantics
   (mix immediately; affect next `getBytes`) must be preserved or explicitly
   redefined.
4. **`getBytes` requires `m_nData > 0` / a filled pool.** On a fresh pool,
   `readPool` resets `m_nIndex` when `m_nIndex >= m_nData` and reads
   `m_pData`/`m_pDigest`; if the pool was never filled, output is not
   unpredictable. The 1023-fill guarantees readiness. Any lazy design must
   guarantee the first `getBytes` is well-seeded (or return an error).
5. **Secure path must be independent**: direct OS CSPRNG, no dependency on, and
   no fallback to, the GEN pool (§5).

---

## 0. Resolved decisions (owner, 2026-12-19)

| Decision | Position |
|----------|----------|
| Pool strategy | **B — streaming PRNG** (eliminate the 1023-byte buffer and MD5 rekey), with the qualification below |
| GEN algorithm | **xoshiro256\*\***, proposed, pending primary-platform builds |
| `rtl_random_addBytes` contract | Mixed into generator state **immediately**; deterministic for a given state+input; requires a **diffusion step** (not bare XOR); synchronized with generation on the same pool; tests verify that adding bytes changes subsequent output. **No seed-only reproducibility** unless a deliberate deterministic test-seeding interface is added. |
| UUID | **Classify individual uses**; retain UUIDv4 semantics; do not change globally until consumers classified. GEN may suffice for uniqueness; route only callers that need unpredictability to the secure API. |
| Pipe names | **Classify by access-control implications**, individually: `bootstrap.cxx` (exposed vs access credential), `dp_misc.cxx` (does knowing it permit unauthorized access), BinaryURP correlation ID (general-purpose uniqueness, not a secret). If a pipe name is the only barrier to a privileged local service → security-sensitive. |
| Secure API | **Fail closed**: explicit error on failure; never fall back to GEN; every migrated caller checks the result; failure aborts the operation, never predictable/partial material; preserve existing error conventions where possible. |
| GEN fallback for secure API | **Never** |
| Static-pool locking | Separate commit (Commit 4) |
| Public GEN API | Preserve (signatures + opaque handles) |
| Commit sequencing | **Keep the secure API and its consumer migration close together** — a secure API with unmigrated callers does not resolve the vulnerability |

**Pool strategy B qualification (owner):** streaming state replaces the 1023-byte
pool; `addBytes` retains documented mixing semantics (immediate, deterministic,
diffusion-based, synchronized with generation, tested to change output); no
seed-only reproducibility promise.

Revised commit sequence (secure API and its migration adjacent):
- **Commit 1 — GEN internals: xoshiro256\*\* + streaming pool (strategy B).**
- **Commit 2 — Secure randomness API** (new, additive; native OS CSPRNG;
  fail-closed; independent of GEN; no GEN fallback).
- **Commit 3 — Migrate SEC consumers #1–#6** to the secure API with **mandatory
  error propagation** (§6, especially ZIP and Office export).
- **Commit 4 — Static-pool synchronization** for #9–#14 (keep #7 lock);
  independent of 1–3.
- **Commit 5 — Tests + documentation.**

(2 and 3 are intentionally adjacent; 1 and 4 remain independent. If a reviewer
prefers 2+3 as one reviewable unit they may be combined — the substantive
constraint is that migration must not lag the API.)

---

## 2. Commit sequence (detail)

Each commit independently reviewable/rollbackable:

- **Commit 1 — GEN internals: xoshiro256\*\* + streaming pool (strategy B).**
  Replace the W–H→MD5/1023-byte pool with a streaming xoshiro256\*\* state;
  cheap create (~2.6 µs measured vs ~38 µs; no 1023 fill, no per-get MD5
  rekey); implement documented `addBytes` mixing (SHA-256 diffusion, §3.3);
  per-pool `oslMutex` serialization (§2); private FIPS-180-4 SHA-256 inside
  `sal/rtl` (Option A, §1.4). New/changed files:
  `sal/rtl/source/random.c`, `sal/rtl/source/sha256.{c,h}`,
  `sal/rtl/source/random_test_hook.h`, `sal/rtl/source/makefile.mk`
  (`sha256.obj`), `sal/qa/rtl/random/rtl_random_stream.cxx` (behavioral),
  `sal/qa/rtl/random/rtl_random_stream_deterministic.cxx` (deterministic/KAT,
  compiles random.c+sha256.c), `sal/qa/rtl/random/makefile.mk` (`APP2` target).
  See `08-random-api-contracts.md` §7 for the full list and measured numbers.
- **Commit 2 — Secure randomness API** (new, additive; native OS CSPRNG;
  fail-closed; stateless fill; independent of GEN; no fallback). See §5.
- **Commit 3 — Migrate SEC consumers #1–#6** to the secure API; remove
  time-only seeding; **mandatory error propagation** (§6). Adjacent to Commit 2.
- **Commit 4 — Static-pool synchronization** for #9–#14 (keep #7 lock);
  independent of commits 1–3. See §8.
- **Commit 5 — Tests + documentation** (API contract, concurrency, failure
  handling, benchmarks, init-latency regression guard).

Rationale: generator swap and pool redesign are the same internal `random.c`
change and must be tested together (Commit 1). Merging 2 and 3 into one review
unit is acceptable if preferred; the constraint is that migration must not lag
the API.

All commits are internal to `libsal`/rtl plus call-site edits; the public
`rtl_random_*` signatures are unchanged (§4). Commit 2 **adds** a new API
(additive; no ABI break for existing symbols).

---

## 3. The 1023-byte pool: can it be eliminated/reduced? (requested investigation)

### 3.1 What the pool actually is
`RandomPool_Impl` (`random.c:73-81`):
- `m_hDigest` (MD5), `m_pDigest[16]`, `m_pData[1024]`, `m_nData` (valid bytes
  in `m_pData`), `m_nIndex` (read cursor), `m_nCount` (get counter).
- `initPool` seeds the digest from time/thread/W–H, then **fills `m_pData` to
  1023** by seeding with W–H doubles (`random.c:152-156`).
- `seedPool` mixes new bytes into `m_pData` (rotating with `m_nIndex`) and
  rehashes the digest — this is `addBytes`.
- `readPool` produces output from `m_pDigest`, mixing `m_pData` as a *reseeding
  source* when the read cursor catches `m_nData`, and folds in `m_nCount`
  per call (rekeying).

So `m_pData` is a **reseed/entropy buffer** that `readPool` mixes into the
digest when exhausted, and `m_nData` tracks how much valid `m_pData` exists.
The 1023 fill is an up-front entropy load so the first reads are well-mixed.

### 3.2 Can it be eliminated?
Three viable designs; the plan recommends (B), with (A) as the minimal step:

**(A) Keep a pool but fill lazily / smaller.** Reduce `RTL_RANDOM_SIZE_POOL`
e.g. 1023 → 64/256, or fill on first `getBytes` instead of in `createPool`.
- Pro: minimal semantic risk; keeps the digest/buffer architecture.
- Con: still a fixed buffer and still some init work on first use; if per-call
  create/destroy is the pattern, per-first-use cost remains but is paid once
  per pool (same as now if moved to first get). For per-call pools this does
  not help unless the pool is reused or the buffer is tiny.
- Risk: must re-verify the `m_nData`/cursor invariant (readPool's
  `m_nIndex >= m_nData` reset) at the smaller size; a too-small buffer changes
  reseed frequency (more digest rekeys per byte) — performance/behavior.

**(B) Replace the digest+buffer pool with a streaming PRNG (recommended).**
Implement `rtl_random_*` over an in-memory xoshiro256\*\* state (or PCG64 DXSM)
with:
- `createPool`: seed the state cheaply (~ns) from the current entropy mix
  (thread ID + time + optionally a process/global seed), **no 1023 fill**.
- `getBytes`: advance the PRNG and emit bytes directly (64-bit words → bytes,
  handle tail). No `m_pData` buffer, no per-call MD5 rekey, no `m_nCount`.
- `addBytes`: mix immediately into the PRNG state via a **diffusion step**
  (not bare XOR), deterministic for a given state+input, synchronized with
  generation (§3.3, §6).
- Pro: eliminates the 1023 fill and MD5 rekey; large speedup for small requests
  and large requests; simpler state; matches the GEN algorithm choice.
- Con: **changes output bytes** (already acceptable per §1.2) and changes the
  exact `addBytes` mixing construction — must be specified and tested to preserve
  the observable contract: "bytes returned after addBytes depend on the added
  bytes and prior output; addBytes affects subsequent output immediately; no
  requirement that a given seed reproduce a specific historical sequence."
  If any consumer/test requires the *old* mixing construction, (B) needs that
  constraint stated; none found in-tree.

**(C) Hybrid**: keep an MD5 chain for the "back end" but stop pre-filling;
generate the chain input from the PRNG on demand and lazily top up `m_pData`.
- More complex than (B) for little gain; not recommended.

### 3.3 `addBytes` semantics under (B) — resolved contract

Owner-resolved contract for `rtl_random_addBytes` on the streaming pool:
- **Mixes into the generator state immediately** — its effect is visible in the
  next `getBytes`; not buffered/deferred.
- **Deterministic for a given state and input** (same state + same bytes →
  same mixed state / subsequent output).
- **Requires a diffusion step** — must **not** simply XOR input into state
  without diffusion. (The current design XORs into `m_pData` plus an MD5 rehash;
  the replacement must provide equivalent/stronger mixing — e.g., feed the bytes
  through a mixer/hash into the state or a reseed step, then advance.)
- **Synchronized with generation on the same pool** — define the locking/thread
  contract (§6/§8); a pool is not simultaneously mixed and read by concurrent
  threads unless the implementation synchronizes it.
- **Tests verify that adding bytes changes subsequent output** (and differs from
  a fresh pool's output for the same prior output, best-effort).
- **No seed-only reproducibility promise** unless a deliberate deterministic
  test-seeding interface is added (separate, internal/test-only).

Preserve/define observable behaviors: null pool/buffer → `E_Argument`;
`n==0` with non-null buffer → `E_None` (mixes nothing); after `addBytes`,
subsequent output reflects the mix. Historical byte sequences are **not**
reproducible and will change (acceptable per §1.2).

### 3.4 Recommendation on the pool (resolved: B)

Adopt **(B)** in Commit 1: drop the 1023-byte MD5 pool and per-call MD5 rekey;
seed xoshiro256\*\* cheaply at create and stream bytes, with the diffusion-based
`addBytes` mix (§3.3). This directly addresses the 40 µs finding and simplifies
lifecycle. If a reviewer rejects (B), fall back to **(A)** (small/lazy buffer),
explicitly accepting that per-call pools still pay a smaller init. The plan
requires an init-latency benchmark proving the new create/get is not µs-scale
(target ns-scale).

---

## 4. Public API and ABI implications

- **Commits 1 & 4 (internal):** `rtl_random_createPool/getBytes/addBytes/
  destroyPool` signatures and error enum unchanged → **no ABI/API break**.
  `rtlRandomPool` remains an opaque `void*`. Existing exported symbol list
  (`main/sal/util/sal.map`) unchanged. Behavior/output bytes change (documented;
  no in-tree golden tests). The pool's internal layout is private (opaque), so
  changing `RandomPool_Impl` is ABI-safe *for consumers* as long as the C
  symbols/signatures are identical; note that any code that `malloc`s/`sizeof`'s
  the pool would break, but the API exposes it as `void*` and no in-tree consumer
  does (verify — §7).
- **Commit 2 (secure API, additive):** new exported symbols, e.g. a
  security-oriented family (name TBD, e.g. `rtl_secure_*`). Additive exports do
  not break existing ABI; they add to `sal.map`. Error handling: a distinct
  failure status for entropy unavailability (fail-closed). New header
  (`rtl/secure_random.h` or similar) with `SAL_THROW_EXTERN_C` conventions
  matching existing rtl API. Thread-safety: document thread-safe for concurrent
  calls (direct OS source is stateless/thread-safe; if a pooled secure state is
  used, it must be locked or thread-local).
- **No changes** to existing function signatures/behavior contracts for GEN
  beyond documented output change and the (specified) `addBytes` mix definition.
- **Symbol visibility:** new secure symbols must be added to the sal.map export
  list and built on all platforms; on platforms lacking a secure backend, the
  API must compile but return an entropy error at runtime (fail-closed), not
  fail to build — unless OS/2 is excluded from the secure build (documented).

---

## 5. Secure randomness API and platform backends (Commit 2)

Design: a small set of functions (names/surface TBD) that fill a caller buffer
from the platform CSPRNG and return a status; **fail-closed** (entropy
unavailable → error; never fall back to GEN/W–H/PCG). Obtain bytes **directly
from the OS CSPRNG**; no dependency on, and no fallback to, the GEN generator.

Backends (per `05-...`):
- Linux: `getrandom(2)` (flags 0), fallback `/dev/urandom` (or `getentropy`).
- FreeBSD: `getentropy(2)` (loop for >256 B) or `/dev/urandom`.
- Windows: `BCryptGenRandom(NULL, buf, len, BCRYPT_USE_SYSTEM_PREFERRED_RNG)`.
- macOS: `getentropy(2)` (loop >256 B) or `SecRandomCopyBytes`.
- OS/2: confirm a facility; if none, **fail closed** (return entropy error) and
  document the exclusion. Do not ship a weak fallback.

Length handling: `getentropy` caps at 256 B/call on some platforms — loop and
re-seed/combine, or use `getrandom`/`BCryptGenRandom`/direct `/dev/urandom`
for large lengths (consumers need arbitrary `nLength`, e.g. doc password salt
generator takes arbitrary length). Define behavior for very large lengths and
for early boot (block vs error; recommend blocking with documented policy, or
`GRND_NONBLOCK`→error if the policy is fail-fast).

Thread-safety: kernel CSPRNG calls are thread-safe; the API should be
stateless-per-call (simplest) or provide a locked/thread-local secure pool if a
stream API is offered. Recommend stateless fill function(s) for commit 2.

Failure semantics: distinct error code (e.g. `rtl_Random_E_Entropy` or a new
enum value) so callers can distinguish entropy failure from argument/memory
errors. Provide a `create`-style entry that fails (returns error/null) rather
than a partially-seeded object.

Testing: per-platform probe; fault injection to force unavailability → assert
error (not weak bytes); parallel calls produce distinct valid bytes; arbitrary
lengths (16/32/64/…); >256 B path; fork/thread sanity.

---

## 6. Error-propagation requirements (Commit 3, mandatory)

Fail-closed is only meaningful if every migrated caller **checks** the result and
**aborts** the sensitive operation on failure. The following are the concrete
requirements and the specific paths that currently violate them.

### 6.1 General rules
- Every call to the secure API's fill/create must have its return/status checked.
  There must be **no** path that proceeds with uninitialized or partially filled
  output because a status was ignored.
- On failure: **abort** the security-sensitive operation (throw an appropriate
  exception in C++ paths; abort/error out in the C export paths where the API
  cannot propagate). Never emit predictable, zero, stale, or partial key/IV/salt/
  doc-ID material.
- Preserve existing error conventions where possible (e.g., throw
  `uno::RuntimeException`/a specific exception in C++ filters; the C API uses
  `rtlRandomError`). Add a distinct entropy error code so callers/tests can
  distinguish "entropy unavailable" from other failures.
- Do not fall back to GEN, W–H, PCG/xoshiro, time, or zeros on failure.

### 6.2 Concrete paths that currently ignore failures (verified)

These declare an **uninitialized** stack buffer, call `getBytes` **ignoring the
return**, and proceed (some even destroy the pool before any check). With the
secure API they must be rewritten to check and abort:

| File:lines | Current code | Risk if failure ignored | Required change |
|-----------|--------------|-------------------------|-----------------|
| `package/.../ZipPackageFolder.cxx:462-464` | `aSalt(16)`, `aVector(block)`; `rtl_random_getBytes(rRandomPool,...)` ×2, **return ignored** | salt/IV left zero/partial → weak/reused IV; manifest written with bad IV | Check both fills; on failure abort the save (throw). Prefer generating salt/IV directly via the secure API rather than the injected GEN pool. |
| `sw/.../ww8par.cxx:4960-4963` | `pDocId[16]` uninit; get ignored; pool destroyed | `pDocId` uninitialized → fed to `MSCodec_Std97::InitKey(password, pDocId)` → unpredictable/undefined key component | Get doc ID via secure API into a **initialized** buffer; check; abort export on failure. |
| `sw/.../wrtww8.cxx:3196-3199` | `pDocId[16]` uninit; get ignored; pool destroyed | same — uninit doc ID into `rCodec.InitKey` | Same as ww8par; check + abort. |
| `sc/.../xeroot.cxx:263-266` | `pnDocId[16]` uninit; get ignored; pool destroyed | uninit doc ID into `aCodec.InitKey` | Same; check + abort. |
| `sc/.../xestream.cxx:589` | `mpnSalt` (pointer buffer); get ignored; pool destroyed | salt uninit → `CreateSaltDigest`/`VerifyKey` on bad salt | Secure-fill `mpnSalt` (or its target); check; abort on failure. |
| `comphelper/.../docpasswordhelper.cxx:277-280` | fresh pool; `addBytes(time)`; get ignored; destroy | currently time-seeded (weak); with new API must check and abort | Replace with secure fill of `nLength`; check; throw on failure. |
| `xmlsecurity/.../ciphercontext.cxx:210-213` | fresh pool; time seed; get ignored; destroy | padding weak (low impact) but must still check | Secure fill padding; check; abort on failure. |

### 6.3 ZIP path specifics
`ZipPackage.cxx:1246-1259` currently creates a GEN pool seeded with time and
passes it into `ZipPackageFolder::saveContents`, which uses it for per-entry
salt/IV (§6.2). Migration options:
- **(preferred)** Generate each entry's salt/IV directly with the secure API in
  `ZipPackageFolder` and **remove the injected GEN pool parameter** (or keep it
  only if still needed for GEN uses). Check every fill; abort the whole save on
  any failure so no partially-encrypted package is published.
- Ensure the temp-output/rename logic does not expose a package written with a
  failed fill; on error, discard the temp output and return failure.
- If the injected-pool signature is retained for any GEN use, document that it
  must not be used for salt/IV after Commit 3.

### 6.4 Legacy Office export paths (.doc/.xls) specifics
`ww8par.cxx`, `wrtww8.cxx` (legacy .doc export with password → `MSCodec_Std97`
doc ID as key input) and `xeroot.cxx`, `xestream.cxx` (.xls doc ID/salt) all
follow the uninit-buffer + ignored-return pattern (§6.2). Migration must:
- Use the secure API to fill the doc ID (and salt), into **initialized**
  buffers, checking status; on failure, abort the export (do not produce a
  password-protected/encrypted file with a weak or undefined key component).
- Confirm the 16-byte doc-ID layout/format is preserved (only the source changes),
  and that no test expects a specific doc-ID value (none found; verify).
- These are export paths that can fail; ensure the failure surfaces to the user
  (exception/status), not a silently weak file.

### 6.5 Tests for error propagation
- Fault injection: force the secure backend to fail (e.g., wrap/ simulate
  unavailable entropy) for each migrated consumer and assert the operation
  **fails** and produces **no** output file/partial key material (for exports:
  no output file, or a clean error; for zip: no published package).
- Assert zero/unchanged fallback: on failure, no bytes from GEN/time/zeros are
  used. (Where feasible, instrument to confirm the secure path was attempted
  and GEN was not used as a substitute.)
- Existing round-trip/format tests still pass on the success path.

---

## 7. Seed mixing and pool lifecycle design (GEN, Commit 1)

- **createPool:** cheap state setup. Seed the chosen PRNG from a documented mix:
  current inputs (thread ID, system time) plus, ideally, a process-wide random
  seed generated once (and, if available, OS entropy for the GEN seed too —
  optional; GEN does not require a CSPRNG but a better seed is cheap). Ensure
  two pools created at nearly the same time/time-of-day are not
  trivially related: incorporate a per-process counter/atomic and the thread ID
  and time with sub-second resolution/nanos, and ideally a process-global seed
  drawn once at first use. (The current seed is weak; improving the GEN seed is
  in scope for Commit 1 even though GEN is non-security.)
- **Lifecycle:** no fixed pool buffer; state is the PRNG context (xoshiro
  4×u64 or PCG64 2×u128). `destroyPool` frees it. Lazy vs eager: create is
  cheap (just seed state); first get may optionally do extra mixing if desired
  (not required). No 1023 buffer, no per-get MD5 rekey.
- **`addBytes`:** immediate mix into PRNG state (specify construction; §3.3).
  Must not allocate per call beyond the input; must work for n==0 and large n.
- **Concurrency:** the API has no documented thread safety. Commit 1 should
  preserve current behavior (a pool used concurrently is technically
  racy today). The locking fix is Commit 4 for static/shared pools; for the GEN
  API, decide and document whether a pool is single-thread (documented) and
  whether `getBytes`/`addBytes` on the same pool concurrently must be supported.
  Recommend documenting single-pool-single-thread (or adding an internal lock)
  and aligning with Commit 4.

---

## 8. Consumer migration mapping (Commit 3) and UUID/pipe decisions (Commit 3/5)

Migration mapping (SEC-class → secure API; remove time-only `addBytes`):

| # | Consumer | File:lines | Change |
|---|----------|-----------|--------|
| 1 | Doc password salt | `comphelper/.../docpasswordhelper.cxx:271-283` (`GenerateRandomByteSequence`) | Use secure fill for `nLength` bytes; drop `createPool`+`addBytes(time)`; handle error (throw). |
| 2 | Zip save seed | `package/.../ZipPackage.cxx:1246-1259` | Stop seeding pool with time; either generate salt/IV via secure API directly in `ZipPackageFolder` (commit 3) or remove this pool. Prefer: generate per-entry salt/IV with secure API (see #3). |
| 3 | Zip salt/IV | `package/.../ZipPackageFolder.cxx:462-472` | Replace `rtl_random_getBytes(rRandomPool,...)` for salt/IV with secure fill; handle error. (The injected `rRandomPool` mechanism may be removed or repurposed.) |
| 4 | W3C padding | `xmlsecurity/.../ciphercontext.cxx:208-214` | Secure fill for padding bytes; handle error. |
| 5 | .doc doc ID | `sw/.../ww8par.cxx:4954-4970`, `wrtww8.cxx:3193-3201` | Secure fill 16B doc ID; drop time-seeded pool; handle error (currently ignored). |
| 6 | .xls doc ID + salt | `sc/.../xeroot.cxx:260-266`, `xestream.cxx:587-590` | Secure fill doc ID/salt; drop time-seeded pool; handle error. |

Notes/risks for Commit 3:
- Several call sites **ignore** the return of `getBytes`/destroy and assume
  success; migrating to fail-closed requires adding error handling (throw/abort)
  — a behavior change needing sign-off. `uuid.cxx` aborts on failure
  (verified: SIGABRT when the backend reports UNSUPPORTED and writes nothing).
- The zip path passes a single injected pool down the recursion; replacing with
  per-call secure fills changes the structure (salt/IV per entry generated
  directly). Confirm the injected-pool parameter can be removed or kept for
  GEN-only uses; commit 3 should specify the final signature.
- Doc IDs feed `MSCodec_Std97::InitKey(password, docId)` — must be unpredictable
  (secure). Confirm no compatibility requirement that doc IDs be reproducible
  or follow a specific format (they are stored in the file; changing the byte
  source is fine as long as the 16-byte layout/format is preserved).

UUID (#7) and pipe names (#8/#9) decisions:
- **UUID (#7)** `sal/rtl/source/uuid.cxx:99-124`: currently a static global pool
  guarded by a global mutex, no explicit seed. **Decision needed:** does
  `rtl_createUuid` need a security guarantee or only uniqueness? Recommendation:
  if UUIDs may be used as secrets/tokens, route to the secure source (or ensure
  the GEN pool is seeded from adequate entropy and keep the mutex); if only
  uniqueness, a well-seeded GEN pool is acceptable. Keep the existing mutex
  (or make the secure path stateless/thread-safe). Do not auto-classify as SEC.
- **Pipe names (#8 `bootstrap.cxx`, #9 `dp_misc.cxx`):** classify by whether they
  **protect access** (security) or merely **identify endpoints** (uniqueness).
  #8 is the local `-accept` pipe name (part of the IPC/security boundary —
  lean unpredictable). #9 `generateRandomPipeId` — determine use (endpoint
  identification vs access control). If endpoint-only, uniqueness + the
  Commit-4 locking fix suffices; if access-protecting, use the secure source.
  Do not auto-classify either as SEC. Record the decision per function.

These decisions are recorded as **decision items to confirm** (see §9) rather
than silently assumed, consistent with the earlier caution about not
auto-classifying UUID/pipe names.

---

## 9. Static-pool synchronization (Commit 4)

Consumers with unguarded static pools (from `01`): #9 `dp_misc`, #10 `bookmrk`,
#11 `docnum` (two), #12 `Metadatable`, #13 `analysis`, #14 `interpr1`. #7 `uuid`
is already mutex-guarded. #15/#16 use per-call/fresh pools (no shared static).

Options: (a) global mutex around pool use (simple, may contend); (b) per-thread
pools with periodic reseed (scalable, more state, thread-local storage); (c)
make the static pools function-local statics initialized once (C++11 magic
statics are thread-safe for initialization) but still need locking for
concurrent *use* (initialization safety ≠ use safety). Recommend evaluating
(b) for hot paths (`RAND()`, XML id) and (a) for low-contention paths; the plan
treats the exact mechanism as a sub-decision within Commit 4, independent of
commits 1–3. Commit 4 must also re-check that switching to the new GEN pool
(Commit 1) doesn't change locking requirements (the new pool's state is still
mutable, so same concurrency rules apply).

---

## 10. Test coverage and build commands

Tests (Commit 5, plus some in Commit 1/3):
- **GEN:** parameter/error behavior (null pool/buffer → `E_Argument`; n==0);
  output distribution (existing deviation test, scaled); no internal overwrite
  (existing `getBytes_002` style); determinism given identical seed (if a
  deterministic seeding hook is added — recommended for tests, internal only);
  `addBytes` mix semantics (output after addBytes ≠ output before/a fresh pool
  as appropriate); pool independence (two pools differ); large-request
  correctness (tail bytes); **new fast-init assertion** (create + 16B get is
  µs-scale / no 1023 fill — e.g., a benchmark/regression guard or timing test
  with generous bound).
- **Secure:** per-platform smoke (16/32/64/256/>256 B); distinct outputs across
  calls/threads; **fail-closed** (inject unavailable backend → error, not weak
  bytes); no dependency on GEN (e.g., secure output differs from GEN and does
  not use it); arbitrary lengths.
- **Migration (#1–#6):** unit/integration that salts/IVs/doc IDs are non-constant
  across calls and (where feasible) not time-predictable; existing format tests
  still pass (doc/xls/zip round-trips). Confirm no golden-byte assertions.
- **Concurrency (Commit 4):** stress static-pool consumers (XML id, bookmark
  names, RAND) under threads; assert uniqueness/no crashes.

Build commands (repo standard; confirm per environment):
- Rebuild `sal`/rtl and the affected components; run the SAL random QA:
  e.g. build the `qa_rtl_random` target (per `makefile.mk`) and run it.
- Full validation via the AOO build system in the real environments (per `06`
  decision gate) for primary targets; run component tests for `comphelper`
  (doc password), `package` (zip), `xmlsecurity`, `sw`/`.doc` export, `sc`/`.xls`
  export. (Exact target names vary by build config; plan lists the modules and
  QA targets rather than guessing make targets.)
- Benchmarks: reuse `audit/prng`-harness methodology; add an init-latency
  benchmark for the new create/get and compare to ~40 µs baseline.

---

## 11. Rollback boundaries and dependencies

- **Commits 1 & 4 (internal GEN/sync):** rollback = revert `random.c`/pool
  changes and the static-lock edits; consumers unchanged (API stable). Low risk
  to callers; output bytes change (acceptable; no in-tree golden tests — verify
  §2/§9). Independent of Commit 2/3.
- **Commit 2 (additive secure API):** rollback = remove new symbols/header and
  sal.map entries; nothing depends on it until Commit 3. Fully reversible and
  non-breaking.
- **Commit 3 (migration):** the riskiest for behavior/error handling; rollback =
  revert call sites to GEN + time seeding (restores old, weaker but functional
  behavior). Depends on Commit 2 (secure API exists). Coordinate the zip
  injected-pool signature change here or in a preparatory commit.
- **Commit 4 (locking):** rollback = revert locking; independent.
- **Commit 5 (tests/docs):** no runtime behavior; can land with/without others,
  but ideally after 1–4 so tests cover the final behavior.
- Dependencies: 1 and 4 independent; 2 independent (additive); 3 depends on 2
  and is intentionally adjacent (secure API + migration kept together); 5 depends
  on 1–4 for meaningful coverage. Recommend landing 1, 2, 4 first (independent),
  then 3 (with 2), then 5 — or 2+3 as one review unit. Each commit must pass its
  own tests and, per the decision gate, the relevant primary-target builds before
  being declared merged.

---

## 12. Open decision items (remaining; most are now resolved per §0)

1. ~~Pool strategy~~ **RESOLVED: B (streaming PRNG)** with the qualification in §0
   (diffusion-based `addBytes`, no seed-only reproducibility). Remaining design
   detail: the exact diffusion/mix construction and the locking/thread-safety
   contract for `addBytes`↔`getBytes` (see item 9).
2. **GEN algorithm final:** xoshiro256\*\* proposed; confirm after primary-target
   builds/benchmarks (decision gate in `06`). PCG64 DXSM fallback.
3. **GEN seeding strength:** how strong a non-security seed (process-global
   cheap seed? OS entropy for GEN init?) — recommend process-global cheap seed
   + per-pool time/thread/counter; confirm acceptable.
4. **Secure API surface/name and error enum** (e.g. `rtl_secure_*`,
   `rtl_Random_E_Entropy`); stateless fill vs pooled secure stream; exact
   fail-closed exception/error type per language binding.
5. **UUID (#7):** classify individual uses (identifier vs token); for any
   caller needing unpredictability, route to secure API; otherwise keep
   well-seeded GEN + mutex. (Not a global change.)
6. **Pipe names (#8/#9):** classify each by access-control implications
   (`bootstrap.cxx`, `dp_misc.cxx`); BinaryURP correlation ID = general-purpose
   uniqueness. If a pipe name is the only barrier to a privileged local service,
   treat as security-sensitive → secure API. Record per function.
7. ~~Fail-closed call-site policy~~ **RESOLVED: fail closed; every caller checks;
   failure aborts; never fall back to GEN.** Residual: choose the specific
   exception/error type per binding (C++ throw vs C abort) per §6.1.
8. **Zip injected-pool parameter:** remove vs repurpose in the migration
   (§6.3 recommends generating salt/IV directly and removing it for the SEC
   path). Confirm no remaining GEN use requires it.
9. **Thread-safety contract for the GEN API** (single-thread pool vs locked) —
   aligns with Commit 4; needed to finalize the `addBytes` synchronization
   guarantee.
10. **32-bit/OS/2 scope:** confirm deprioritized (compile-only) vs any required
    config; OS/2 secure backend fail-closed exclusion.
11. **Commit 1 test-barrier:** define the init-latency regression bound (ns-scale
     target; generous CI threshold) so the 1023-fill removal is guarded.

---

## 13. Commit 1 authorization and HOLD status (owner, 2026-12-19)

Commit 1 is authorized **subject to** these conditions:

1. **xoshiro256\*\*** remains the proposed generator, subject to primary-platform
   builds/benchmarks (decision gate in `06`); PCG64 DXSM fallback if validation
   or a specific requirement favors it.
2. **Streaming state (strategy B)** replaces the 1023-byte pool and MD5 rekey;
   create is cheap (~2.6 µs measured standalone vs ~38 µs; no 1023 fill, no
   per-get MD5 rekey).
3. **`rtl_random_addBytes()` retains documented mixing semantics** — immediate,
   deterministic for a given state+input, **diffusion-based (SHA-256, not bare
   XOR)**, synchronized with generation on the same pool; tests verify adding
   bytes changes subsequent output. No seed-only reproducibility promise
   (unless a deliberate deterministic test-seeding interface is added — the
   internal `__rtl_random_setTestSeed` hook, never public).
4. **Public API signatures and opaque pool handles unchanged**; no ABI break.
5. **Tests:** existing `qa_rtl_random` + new behavioral (`rtl_random_stream`) and
   deterministic/KAT (`rtl_Random_Deterministic`) tests; pool independence,
   state mixing, arbitrary-length output (incl. tail), concurrency (per-pool
   mutex), initialization with an init-latency regression guard.
6. **No security-sensitive consumer migration is included in this commit.**

**Implementation status:** the code is implemented and **standalone-verified**
(compiles `-Wall -Wextra`; functional/determinism/concurrency/SHA-256 KAT tests
pass under ASan+UBSan; ~2.6 µs create vs ~38 µs; no 1023 fill). **The commit is
HELD** pending the in-tree integration checks below, per the owner's gate. Do not
commit until they pass.

**In-tree integration checks required before committing** (see also
`08-random-api-contracts.md` §8):
1. Build `sal/rtl` via gbuild (confirm `sha256.obj` in static+shared).
2. Run existing `qa_rtl_random` — no regressions.
3. Run `rtl_Random_Deterministic` (APP2).
4. Verify `sha256.c/.h` included in all platform build configs (and OS/2
   assessment).
5. Confirm exported symbols: only the four `rtl_random_*` public; hook/SHA-256
   not exported; resolve APP2 duplicate-symbol linkage **from the actual
   linker result** (do not preemptively change the deterministic test).
6. ThreadSanitizer on concurrent get/add (same and different pools) if available.
7. Full SAL/RTL suite regression.

The implementation is preserved as-is; no unrelated changes while waiting for
the AOO build environment. Address any integration failures, then commit the
complete change (implementation + tests together) with a report recording:
(1) gbuild targets built, (2) existing + new QA results, (3) platform coverage
incl. FreeBSD amd64, (4) export/test-hook visibility, (5) any unavailable checks
clearly identified. If a check is unavailable, report it as unavailable, not
passed. See `08` §9 for the commit-report template.
