# SAL Random Pool — Architecture Recommendation and Migration Assessment

Phase 3 deliverable, updated with Phase 4 (benchmark/portability + platform
feasibility) evidence. No API changes, no production changes. Recommends an
architecture and migration path, to be confirmed before implementation.

## Evidence summary (Phase 4)

- **GEN throughput (16 MB, GCC/Clang, x86_64 Linux):** xoshiro256\*\* ≈ PCG64 DXSM
  fastest (within ~10–20%), PCG32 ~1.5× slower, current W–H seeding stage ~5×
  slower (and that excludes the MD5 rekey). Full data, caveats, and the
  portability analysis (including a **verified portable two-word 128-bit multiply**
  validated over 1,000,000 cases against `__int128`) are in
  `04-algorithm-benchmark-portability.md`.
- **Pool init dominates fresh-pool callers:** the current `rtl_random_createPool`
  fills a 1023-byte pool (~40 µs) — and SEC consumers #1–#6 create a fresh pool
  per call. Generator seeding is nanosecond-scale by comparison.
- **Portability:** xoshiro256\*\* is the lowest-risk (64-bit only, no 128-bit).
  PCG64 DXSM needs the now-tested two-word path for MSVC/32-bit (no `__int128`
  on MSVC) plus an endianness decision. 32-bit/FreeBSD/MSVC runtime not run in
  this container (no multilib/CI); design reviewed 32-bit-safe.
- **Secure API:** `main/sal/osl` has no entropy API, but every target platform
  has a native CSPRNG (`getrandom`/`getentropy`, `BCryptGenRandom`,
  `SecRandomCopyBytes`, OS/2 TBD). Fail-closed design is feasible; OS/2 needs
  confirmation or documented exclusion. See `05-secure-randomness-platform-feasibility.md`.

## 1. The core problem is entropy, not the PRNG

Replacing Wichmann–Hill with PCG64 DXSM / xoshiro256\*\* / PCG32 improves the
statistical generator but does **not** fix predictability when the pool is
seeded from `osl_getSystemTime` + thread ID. The SEC-class consumers
(doc passwords' salts, zip salts/IVs, .doc/.xls doc IDs that feed cipher keys)
derive key material from a time-seeded pool. A stronger non-cryptographic PRNG
does not make those values unguessable. Therefore:

- **Separate the two concerns**: (a) general-purpose PRNG quality/speed, and
  (b) security-sensitive randomness requiring a CSPRNG seeded with OS entropy.

## 2. Recommended architecture

**Retain the existing public SAL API (`rtl_random_*`) for general-purpose use,
and add a distinct security-oriented capability backed by OS entropy.**
Concretely, a minimal, non-breaking design:

1. **General-purpose pool** — keep `rtl_random_createPool/getBytes/addBytes/
   destroyPool`. Replace the internal generator (candidate: PCG64 DXSM or
   xoshiro256\*\*, see §3) with a strong statistical PRNG, seeded from a better
   mix than time/thread-ID alone (e.g. include the OS entropy source if
   available, plus a process-wide fallback). Preserve signatures, error codes,
   and single-stream semantics. This serves #10–#16 and can serve #4/#7/#8/#9
   where they need only uniqueness (with caveats below).

2. **Security-oriented source** — add a clearly-named, CSPRNG-backed path
   (e.g. `rtl_secure_*` or a dedicated `rtl_random_securePool`) that:
   - seeds from a real OS entropy source (`getrandom(2)`/`/dev/urandom` on
     Linux/FreeBSD, `BCryptGenRandom`/`ProcessPrng` on Windows, Darwin
     `SecRandomCopyBytes`/`getentropy`, OS/2 equivalent) or, failing that,
     refuses/`abort` rather than silently producing predictable bytes;
   - uses a CSPRNG (OS-provided, or a CSPRNG constructed from it — NOT a plain
     PCG/xoshiro);
   - is thread-safe and independent of the general-purpose pools.

3. **Routing** — change only the SEC-class call sites (#1,#2,#3,#4,#5,#6, and
   token-like uses of #7/#8) to the secure source. Keep GEN-class call sites on
   the existing API unchanged where their requirements are met.

This is a "one API, two internal capabilities plus a new secure API" shape —
the smallest change that stops misrepresenting a PRNG as secure, without
forcing OS entropy into every general-purpose caller (per the stated preference).

### Why not just one better PRNG
Because the failure mode is seeding/entropy, and because "stronger PRNG" does
not provide the security guarantee callers of #1/#2/#5/#6 implicitly need. A
CSPRNG sourced from the OS is the appropriate primitive for key/IV/salt bytes.

### Why not force OS entropy everywhere
The stated position is not to make OS entropy mandatory for every consumer.
General-purpose consumers (Calc `RAND()`, XML ids, bookmark names) do not need
it and paying for it/adding a dependency may be undesirable. A separate secure
path keeps that option open while fixing the actual risk.

## 3. Algorithm choice for the general-purpose path (evidence from Phase 4)

Benchmarks (`04-algorithm-benchmark-portability.md`) show:
- xoshiro256\*\* and PCG64 DXSM are comparably fast and both far exceed the
  current W–H stage; PCG32 is ~1.5× slower (32-bit output); the W–H stage is
  ~5× slower (excluding its MD5 rekey).
- **Pool init (~40 µs for the 1023-byte fill) dominates for the many fresh-pool
  callers** and is independent of the generator choice — a separate design
  concern (see §5).
- A verified portable two-word 128-bit low multiply for PCG64 DXSM passes
  1,000,000 differential tests vs `__int128`; MSVC lacks `__int128`, so that
  two-word path is the portable implementation (an `__int128` fast path optional).

Evidence-based narrowing:
- **Lowest portability/simplicity risk:** **xoshiro256\*\*** (64-bit only, fastest,
  no 128-bit arithmetic, trivial to maintain). 
- **If PCG stream separation / the PCG profile is wanted:** **PCG64 DXSM** with the
  verified two-word path (+ optional `__int128` fast path), accepting more
  implementation surface and an endianness decision.
- **PCG32:** conservative fallback if 32-bit simplicity/portability dominates and
  32-bit output is acceptable.

**Proposed default: xoshiro256\*\* for the GEN path** (64-bit-primary): native 64-bit
ops on all primary targets, no 128-bit dependency, compact state, simple
maintenance. Pending (a) primary-target builds — FreeBSD amd64 Clang, Windows x64
MSVC, macOS arm64/x86_64 Clang — and corrected cross-platform benchmarks per the
decision gate in `06-target-platform-validation.md`; PCG64 DXSM with the two-word
path remains the alternative. This can be revisited if stream separation or a
specific PCG property proves necessary. Final selection is made with the
architecture decision, not on this document alone.

## 4. `addBytes` contract (for any redesign)

Current `addBytes` mixes input into the pool immediately (XOR + rehash), and
`getBytes` rekeys per call and folds in a counter. If the GEN path is replaced:
- preserve "mix immediately" semantics (or explicitly redefine and update
  callers) — currently all seeding callers pass time, so semantics change is
  low-risk but should be documented;
- preserve `rtlRandomError` return values and NULL-argument behavior
  (`rtl_Random_E_Argument`) covered by `sal/qa/rtl/random/rtl_random.cxx`;
- decide whether `getBytes` must remain non-reproducible from seed alone
  (currently it is not, due to per-call rekeying). If reproducibility for
  tests is wanted, that is an API/behavior change requiring explicit sign-off.

## 5. Migration assessment

### (a) Consumers that can keep the existing SAL API unchanged (GEN)
- #10 bookmark names, #11 docnum IDs, #12 XML `id`, #13 Calc addin, #14 Calc
  `RAND()`, #15 BinaryURP correlation id — move to the improved GEN pool
  (or keep calling the same API; only the internal generator changes).
- #16 tests — unchanged API; optionally add deterministic seeding later.

Caveat: these currently use static, **unguarded** pools in several cases. Moving
to the GEN path does not fix their concurrency; see (b).

### (b) Consumers needing synchronization fixes (static, unguarded pools)
- #9 `dp_misc` static pool (no lock) — add locking or per-thread state.
- #10 `bookmrk` static pool — no lock.
- #11 `docnum` static pools — no lock.
- #12 `Metadatable` static pool — no lock (retry loop plus shared pool).
- #13 `analysis` static pool, seeds once — no lock.
- #14 `interpr1` static pool, seeds once — no lock.
- #7 `uuid` — already guarded by global mutex (no change needed).
These need a thread-safety decision: global lock (simple, may contend) vs
per-thread pools with periodic reseed (better scalability, more state). This is
independent of the PRNG choice and should be handled in the same change.

### (c) Security-sensitive consumers needing a different source (not just a
stronger PRNG)
- #1 `docpasswordhelper` salt → secure source.
- #2/#3 zip salt/IV → secure source (per entry, unique).
- #4 W3C padding → secure source (low impact, but consistent).
- #5/#6 .doc/.xls doc IDs (fed into cipher keys) → secure source.
- #7 UUIDv4 → ideally secure/OS-backed if UUIDs may be tokens; at minimum
  ensure the static pool is seeded from adequate entropy (currently no explicit
  seed and no OS entropy). If only uniqueness is needed, a well-seeded GEN pool
  may suffice — needs a requirement decision per deployment.
- #8/#9 pipe names → unpredictable; route to secure or a well-seeded source;
  #9 also needs locking.

For each SEC consumer, the change is: call the new secure API instead of (or
re-seeded from) the general pool. The `addBytes`-with-time pattern should be
removed from these paths; if OS entropy is unavailable, fail closed (throw/abort)
rather than emit predictable bytes — this is a policy decision requiring
confirmation, because some call sites currently assume they cannot fail.

### Summary table

| Class | Consumers | Action |
|-------|-----------|--------|
| GEN, keep API | #10–#16 (except sync issues) | internal generator swap; sync fixes for static pools |
| GEN, sync needed | #9–#14 | add locking / per-thread pools (independent of PRNG) |
| SEC, new source needed | #1,#2,#3,#4,#5,#6 | route to secure CSPRNG source; remove time-only seeding; fail-closed policy |
| SEC/uniqueness, decide | #7,#8,#9 | requirement per use; secure source or well-seeded pool + locking |

## 6. Minimal architectural change (summary)

1. Keep `rtl_random_*` public API for GEN; swap internal generator to
   **xoshiro256\*\*** (proposed default; PCG64 DXSM with two-word path as
   alternative) — pending target-platform confirmation.
2. Add a distinct, explicitly security-oriented API (e.g. `rtl_secure_*`) backed
   by the native OS CSPRNG (`getrandom`/`getentropy`, `BCryptGenRandom`,
   `SecRandomCopyBytes`, OS/2 TBD), **fail-closed** (error, no weak fallback).
   Prefer direct OS source over an in-process DRBG.
3. Route SEC consumers (#1–#6) to the secure API; remove time-only seeding;
   adopt fail-closed call-site handling (sign-off needed; some C callers assume
   success — `uuid.cxx` already aborts).
4. Fix static-pool synchronization for #9–#14 (keep #7's existing lock),
   independent of algorithm selection.
5. Add deterministic seeding and KAT/concurrency/throughput tests; preserve
   error codes and NULL handling; pin byte order for reproducible output.

### Resolved preliminary positions (per the steering), with residual open items

| Decision | Status | Basis / residual |
|----------|--------|-----------------|
| GEN algorithm | **Proposed: xoshiro256\*\***, final pending target confirmation | benchmark §3; verify FreeBSD/MSVC/32-bit + Clang re-measure |
| UUID | **Open** — investigate v4 unpredictability requirement + callers; not auto-classified SEC | §01 #7; only route to secure source if used as a secret/token; otherwise uniqueness-only |
| Pipe identifiers | **Classify by use**: access-protecting vs endpoint-identifying (#8 bootstrap pipe, #9 deploy pipe) | not auto-SEC; endpoint-only → uniqueness + locking; access-protecting → unpredictable |
| Secure API failure | **Fail closed** (adopted) | §05; needs call-site error-handling sign-off |
| API naming | **Explicitly security-oriented name** (e.g. `rtl_secure_*`), not ambiguous `random` (adopted direction) | exact surface TBD |
| Static pool locking | **Fix independently** of algorithm (adopted) | §5(b) |

Residual genuinely-open items (do not block GEN selection): final GEN pick after
target builds; UUID security-vs-uniqueness requirement; pipe-name classification;
fail-closed call-site policy and error enum; direct-OS-source vs DRBG (recommend
direct source); OS/2 facility or documented exclusion; central osl entropy helper
vs per-caller.
---

## 7. Security limitations of the current release (explicit)

The implemented general-purpose RNG (streaming xoshiro256\*\* with SHA-256-based
`rtl_random_addBytes` mixing) is **not** a cryptographically secure
pseudorandom-number generator (CSPRNG), and this release does **not** resolve the
security findings from the original consumer inventory. Specifically:

1. **xoshiro256\*\* is not cryptographically secure.** It is a fast,
   statistically strong general-purpose PRNG, but its state is recoverable from
   enough output and it is not intended for security-sensitive use.
2. **SHA-256 mixing in `rtl_random_addBytes()` does not turn the generator into
   a CSPRNG.** It provides diffusion/state mixing for `addBytes`; it does not
   make the generator unpredictable against an attacker who can observe or
   influence state/output.
3. **The API must not be relied upon for password generation, encryption keys,
   IVs, salts, or other security-sensitive material.** `rtl_random_*` output
   must not be used to derive such secrets.
4. **Security-sensitive consumers are now migrated to the secure API** (Commit 3).
   The consumers classified security-sensitive in `01-consumer-requirements.md`
   (doc-password salts, zip salts/IVs, .doc/.xls doc IDs and stream salts, W3C
   padding, UUIDv4) now use `rtl_secure_random_getBytes` with fail-closed
   handling rather than the general-purpose pool. (Token-like/pipe uses #8/#9 and
   any not listed remain a separate consideration.) This migration addresses the
   prior "known limitation" for those consumers, subject to native Windows/macOS
   validation (not performed here).
5. **A future secure-random API and consumer migration** — the API and the
   #1–#7 migration are now implemented (Commit 2/3); native Windows/macOS
   validation and any remaining consumers (e.g. #8/#9 pipe names, if deemed
   security-sensitive) remain for a future pass. See `09-commit2-secure-plan.md`
   (now implemented) and the migration commit.

This release adds the secure OS-entropy API and migrates the security-sensitive
consumers #1–#7. It introduces OS entropy dependencies (by design for the secure
path) and does not claim to resolve every possible security finding; token-like
pipe uses (#8/#9) and any unlisted consumers remain for a future pass. The
general-purpose `rtl_random_*` API remains a non-cryptographic PRNG and must
still not be relied on for security-sensitive material (points 1–3).
