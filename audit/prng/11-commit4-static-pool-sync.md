# Commit 4 — Static-pool synchronization (#9–#14)

Status: **implementation complete; logic validated with ThreadSanitizer (clean for
the synchronized patterns, races reproduced for the unsynchronized baselines).
Full in-tree AOO module compile/link/test not run here (no PCH/build environment in
this Linux session) — see §7.**

Date: 2026-12-21
Branch: `aoo-prng`
Base: `05bfdb366a` (HEAD before this commit)

This is the plan's **Commit 4 — Static-pool synchronization** for
`07-implementation-plan.md` §9, independent of Commits 1–3.

---

## 1. Baseline and path verification

- Branch `aoo-prng`; working tree clean except the pre-existing unrelated
  untracked `audit/ms-odrawxml-d5.7/` (not touched).
- **The audited paths in the task were missing at the stated locations.** Verified
  against the current checkout; the real paths (all under `main/`) are:

  | ID | Task path (given) | Actual path (verified) |
  |---|---|---|
  | #9 | `desktop/source/deployment/dp_misc.cxx` | `main/desktop/source/deployment/misc/dp_misc.cxx` |
  | #10 | `sw/source/core/crsr/bookmrk.cxx` | `main/sw/source/core/crsr/bookmrk.cxx` |
  | #11 | `sw/source/core/doc/docnum.cxx` | `main/sw/source/core/doc/docnum.cxx` |
  | #12 | `sfx2/source/doc/Metadatable.cxx` | `main/sfx2/source/doc/Metadatable.cxx` |
  | #13 | `scaddins/source/analysis/analysis.cxx` | `main/scaddins/source/analysis/analysis.cxx` |
  | #14 | `sc/source/core/tool/interpr1.cxx` | `main/sc/source/core/tool/interpr1.cxx` |

- Audited line numbers were **correct** for the static pool in each file:
  #9 `dp_misc.cxx:436` (`s_hPool`), #10 `bookmrk.cxx:186` (`aPool`), #11
  `docnum.cxx:2429` and `:2831` (two separate `s_RandomPool` statics), #12
  `Metadatable.cxx:402` (`s_Pool`), #13 `analysis.cxx:814` (`aPool`), #14
  `interpr1.cxx:1838` (the **local** `rtlRandomPool aPool` inside the lazy seed —
  not a static pool; the shared state is `nScRandomQ`/`nScCarry`/`ScCNG`/`ScXS`/
  `SqSeeded`).
- `rtl_createUuid()` (#7) is now **stateless** (Commit 3 removed its static pool
  + mutex; it calls `rtl_secure_random_getBytes` directly). Its old mutex is gone;
  #7 needs no change here.

---

## 2. Findings table (per pool)

Key fact: `rtl_random_getBytes`/`addBytes` already synchronize the **pool's own
state** with a per-pool `oslMutex` (`main/sal/rtl/source/random.c`, `m_hMutex`).
So Commit 4 adds synchronization of the **static handle and its lifetime** and, where
there is additional shared mutable state (the derived PRNG state / lazy-init flag),
that state. It does **not** add a lock around the pool's internal generation for
the simple immutable cases, and does serialize only where a single shared stream
genuinely requires it.

| ID | Static state / init | Lazy init? | Replace/destroy? | Multi-caller/thread? | Sync already indirect? | Precise race fixed |
|----|----|----|----|----|----|----|
| #9 `dp_misc` | `static rtlRandomPool s_hPool` | function-local static (C++11 thread-safe) | no | yes (`generateRandomPipeId` from unopkg/dp_component) | pool internal mutex | handle publication made explicit/once (`call_once`); no gen serialization |
| #10 `bookmrk` | `aPool` + `sUniquePostfix` + `nCount` | ad-hoc `nCount==SENTINEL` guard | no | yes (`GenerateNewName`) | pool internal mutex **only**; postfix/counter **not** guarded | the `nCount==SENTINEL` lazy guard raced (two threads regenerate postfix, race on nCount) → mutex now guards postfix+nCount+lazy init |
| #11 `docnum` (×2 sites) | two separate `static rtlRandomPool s_RandomPool` | function-local static | no | yes | pool internal mutex | handle publication explicit/once per site (two independent pools) |
| #12 `Metadatable` | `static rtlRandomPool s_Pool` in `create_id` | function-local static | no | yes (map is caller-owned) | pool internal mutex | handle publication explicit/once; fail-closed on null pool |
| #13 `analysis` | `nScRandomSeed[]` + `SqSeeded` + `aPool` | `SqSeeded` flag | no | yes (`getRandbetween`) | pool internal mutex **only**; KISS seed/stream **not** guarded | `SqSeeded`/seed/stream data race → mutex serializes the single shared KISS stream + one-time seed |
| #14 `interpr1` | file-scope `nScRandomQ[4194304]`/`nScCarry`/`b32MWC` static `j`; func-local `ScCNG`/`ScXS`/`SqSeeded`; ephemeral pool | `SqSeeded` flag | ephemeral pool per seed | yes (`ScRandom`) | none for the KISS state | `SqSeeded`/stream state data race → mutex serializes the single shared KISS stream + one-time seed |

---

## 3. Implementation

Pattern: for the simple immutable single-pool cases (#9, #11, #12) the handle is
created exactly once under a function-local `std::call_once` and the pool is used
**without** an outer lock around `rtl_random_getBytes` (the pool has its own
mutex) — no unnecessary serialization. For #10 and #13/#14, where there is
additional shared mutable state (derived PRNG state and/or the lazy-init flag) that
the pool does **not** protect, a function-local `osl::Mutex` + `osl::MutexGuard`
guards that shared state for the duration of the PRNG operation (required: it is a
single shared stream / shared counters). All use the fail-closed null-pool check.

Files changed (all under `main/`):

- `desktop/source/deployment/misc/dp_misc.cxx` — #9: `std::call_once` for
  `s_hPool`; null-pool throws. Added `<mutex>`.
- `sw/source/core/crsr/bookmrk.cxx` — #10: `osl::Mutex` + `std::call_once` for
  `aPool`, mutex around the `sUniquePostfix`/`nCount` lazy init and increment;
  null-pool throws. Added `<mutex>`, `<osl/mutex.hxx>`.
- `sw/source/core/doc/docnum.cxx` — #11 (both sites): `std::call_once` per
  `s_RandomPool`, null-pool throws. Added `<mutex>`.
- `sfx2/source/doc/Metadatable.cxx` — #12: `std::call_once` for `s_Pool`,
  null-pool throws. Added `<mutex>`.
- `scaddins/source/analysis/analysis.cxx` — #13: `osl::Mutex` + `std::call_once`
  for `aPool`; mutex around seeding and the KISS stream; null-pool throws.
  Added `<mutex>`, `<osl/mutex.hxx>`.
- `sc/source/core/tool/interpr1.cxx` — #14: `osl::Mutex` around seeding and the
  KISS stream (guard scoped to the PRNG, released before returning); null-pool
  throws. Added `<osl/mutex.hxx>`.

No public API/ABI change; no GEN/secure-RNG algorithm change; no weak fallback;
#7 UUID untouched. `rtl_random_getBytes` output semantics unchanged (same pool,
same sequence given the same seed/order; only now serialized where shared state
required it).

---

## 4. Concurrency and regression tests

The real AOO modules are not unit-testable in isolation here without the full
build/PCH, so the synchronization logic was validated with a standalone harness
that compiles the **actual `main/sal/rtl/source/random.c` + `sha256.c`** (the real
pool implementation) and replicates each Commit-4 pattern verbatim (shared mutable
state, lazy init, call_once, mutex guard) under **ThreadSanitizer**:

- Synchronized patterns (#9, #11, #12, #13, #14 and #10): **clean** under TSan
  (e.g. 8 threads × 30000/50000 iterations; #10 `nCount` incremented with no lost
  updates).
- Unsynchronized baselines (deliberately unguarded #10 and #13): **TSan reports
  data races** on the shared flags/state — proving the harness detects the exact
  bug class Commit 4 fixes, and that the fixes resolve it.

Not run here (environment-limited): in-tree AOO module builds and the project's
own QA targets for these components (no gbuild/PCH/build environment in this
Linux session); Windows/macOS native runs.

---

## 5. Portability

- Uses only C++11 (`std::once_flag`/`std::call_once`) and AOO's `osl::Mutex`/
  `osl::MutexGuard` — both available on all AOO target platforms (Unix, Windows,
  macOS). OS/2: `osl::Mutex` is provided; `std::once_flag` is C++11 (OS/2 build
  uses C++11 per the existing tree). No new platform-specific code.
- `interpr1.cxx` `#14` and `analysis.cxx` `#13` serialize a single stream — same
  semantics as before, just thread-safe; no platform-specific behavior change.

---

## 6. Deviations / notes

- #14's audited line 1838 is an **ephemeral local pool**, not a static one; the
  actual unsynchronized shared state is the file-scope `nScRandomQ`/`nScCarry`/
  `b32MWC` `j` and the function-local `ScCNG`/`ScXS`/`SqSeeded`. The fix guards
  those (the ephemeral pool is created/destroyed under the same lock).
- #13/#14 hold the stream mutex for the whole PRNG operation. This is required
  (single shared stream must be serialized for correctness), unlike #9/#11/#12
  where generation is not serialized.
- `RuntimeException` is used unqualified, consistent with `dp_misc.cxx`; it is
  provided by each module's precompiled header in the real build (not resolvable in
  this stubbed standalone check, which is why full TU compile was not possible here).

---

## 7. Not run / environment-limited

- Full in-tree builds of `desktop`/`sw`/`sfx2`/`scaddins`/`sc` and their QA tests:
  not run (this Linux session lacks the gbuild/PCH/build configuration; the solver
  tree present is not a configured build for these TUs). Modified regions were
  syntax-checked with a stub precompiled header (no errors in the edited lines).
- Windows/macOS native build+tests: not performed.

## 8. Commit

Implementation + this report are committed together as the Commit 4 commit
("sal: Commit 4 - synchronize static random pools #9-#14"). See `git log` for the
commit hash (a report must not embed its own commit hash).
