# Target Platform Validation Matrix (Phase 5)

Revised per the 64-bit-primary guidance. Documents the portability/validation
targets for the GEN algorithm (xoshiro256\*\* proposed default, PCG64 DXSM
alternative) and the secure API. Primary = 64-bit; secondary = OS/2 and any
remaining 32-bit configurations. No significant i386 runtime effort unless a
specific supported build still requires it.

Decision gate (retained): **xoshiro256\*\* becomes the default only after the
primary-target builds pass and the benchmark is re-measured with corrected,
cross-platform data.** This document records the matrix and what has / has not
been run.

## 1. Target matrix

| Platform | Architecture | Compiler | Priority | Status in this environment |
|----------|--------------|----------|----------|----------------------------|
| Linux    | x86_64       | GCC      | Required | **Measured** (see §3) |
| Linux    | x86_64       | Clang    | Required | **Measured** (see §3) |
| FreeBSD  | amd64        | Clang    | Required | Not run (no FreeBSD toolchain/container here) |
| FreeBSD  | amd64        | GCC      | Secondary | Not run |
| Windows  | x64          | MSVC     | Required | Not run (no MSVC/wine here) |
| macOS    | arm64 / x86_64 | Clang  | Required | Not run (no macOS toolchain here) |
| OS/2     | existing supported | existing toolchain | Compatibility assessment | Not run; assess / likely documented exclusion for secure API |

Notes:
- FreeBSD and Linux are treated as **equivalent Unix-like validation targets for
  the generator**, but FreeBSD behavior must still be **actually run**, not
  assumed from shared C++ operations.
- 32-bit (i386) runtime validation is deprioritized; kept only if a specific
  supported build configuration needs it. The portable 128-bit path (PCG64
  alternative) is designed 32-bit-safe regardless, so it would not regress.

## 2. Validation methodology

- Same source and compiler flags where possible; `-O2` baseline (record any
  deviation, e.g. `-fno-strict-aliasing`, `-march`).
- Identical benchmark workload and checksums across targets so outputs are
  comparable and cross-platform reproducible.
- Metrics per target:
  - throughput (large request, ns/byte and MB/s),
  - initialization latency (seed cost; and full SAL-style pool init),
  - small-request overhead (fresh seed + small get, since several consumers
    create a pool per call),
  - correctness: identical output checksum for a fixed seed across
    compilers/platforms (deterministic stream).
- Correctness first (checksum equality), then performance.

## 3. Results obtained so far (Linux x86_64)

Environment: Linux x86_64 (WSL2, kernel 6.18), GCC 15.2.0 and Clang 21.1.8,
`-O2`. Harness: `/tmp/prng_bench/bench_final.c` (same source/flags for both),
`bench_init.c` (init + small request). Workload: fill n bytes with each
generator's 64-bit path, best-of-N reps, full-buffer checksum.

**Throughput, 16 MB (best of 3–5), seconds to fill:**

| Generator | GCC | Clang |
|-----------|-----|-------|
| xoshiro256\*\* | 0.0369–0.0392 (~2.2–2.3 ns/B) | 0.0130–0.0132 (~0.8 ns/B) |
| PCG64 DXSM (two-word 128) | 0.0674–0.0714 (~4.0–4.3 ns/B) | 0.0333 (~2.0 ns/B) |
| PCG32 | ~0.067 (from earlier) | ~0.031 (from earlier) |
| W–H seeding stage | ~0.221 (~13 ns/B) | ~0.096 (~6 ns/B) |

Checksums: **identical across GCC and Clang for every generator** (e.g.
xoshiro `e459617c6520cdaa`, PCG64 same, PCG32 same) — deterministic and
cross-compiler consistent at the algorithm level.

**Init / small-request (per fresh pool: seed + get):**

| Path | seed cost | n=16 | n=64 | n=256 |
|------|-----------|------|------|-------|
| xoshiro256\*\* | ~21 ns | ~107 ns | ~341 ns | ~1282 ns |
| PCG64 DXSM | ~6.8 ns | ~89 ns | ~336 ns | ~1315 ns |
| **Current SAL** (1023-double W–H pool fill + get) | — | **~38.2 µs** | **~39.6 µs** | **~40.0 µs** |

Key observations:
1. **Generator choice is second-order; pool init dominates small requests.**
   Current SAL ~38–40 µs per fresh pool vs ~90–1300 ns for the candidates —
   a ~400× gap on small requests, driven by the 1023-byte fill, not the PRNG.
   For the fresh-pool-per-call SEC consumers, reducing/removing that fill (or
   reusing pools) matters more than the generator.
2. **Compiler matters more than generator for the xoshiro-vs-PCG64 gap.** Clang
   is ~2–2.5× faster than GCC for both xoshiro and PCG64 here. So a cross-
   compiler comparison is essential; a single-compiler benchmark could mislead
   the ordering.
3. PCG64 seeds faster (~6.8 ns) than xoshiro (~21 ns, splitmix64×4), but both
   are negligible vs the pool-fill cost.

Caveats: single host, x86_64 Linux only; the earlier "Clang suspiciously fast"
issue is now understood as a real ~2× codegen difference (still needs
confirmation on native FreeBSD/macOS/Windows, not WSL2). These are not the
corrected cross-platform numbers required by the decision gate.

## 4. Not yet run (required before the decision gate)

- **FreeBSD amd64 Clang (required)** and GCC (secondary): build `bench_final.c`
  and `bench_init.c`, run identical workload/checksum, compare throughput/init.
- **Windows x64 MSVC (required)**: build (MSVC lacks `__int128`; the portable
  two-word path must compile; xoshiro is 64-bit-only so trivial), run, compare.
- **macOS arm64 and x86_64 Clang (required)**: build/run; note arm64 vs x86_64
  codegen differences.
- Re-measure Linux with a pinned workload (documented flags, read-all-buffer so
  no dead-code elimination) and multiple runs; treat the ~2× GCC/Clang gap as
  measured, not as an outlier to dismiss.
- Secure API: build a small per-platform probe (getrandom/getentropy/
  BCryptGenRandom/SecRandomCopyBytes) once the API surface is fixed; verify
  fail-closed behavior (unavailable → error, no weak fallback).

## 5. Secondary compatibility

- **OS/2:** compatibility assessment only for the GEN algorithm (should build as
  64-bit or existing target if supported; the generator is portable 64-bit). For
  the **secure API**, OS/2 needs a confirmed entropy facility or documented
  fail-closed exclusion (see `05-secure-randomness-platform-feasibility.md`).
- **Remaining 32-bit configs:** deprioritized for runtime validation. The
  algorithm is designed 32-bit-safe (xoshiro: 64-bit ops emulated; PCG64:
  two-word 128-bit path using 32-bit limbs, no `__int128`/UB). If a specific
  supported i386 build exists, compile-verify and, if cheap, run; otherwise
  compile-only + documented risk.

## 6. Decision gate checklist

xoshiro256\*\* → default only when all of:
- [ ] FreeBSD amd64 Clang (and GCC secondary) build/run passes; checksum matches Linux.
- [ ] Windows x64 MSVC build/run passes (portable path compiles; xoshiro trivial).
- [ ] macOS arm64 and x86_64 Clang build/run passes; checksum matches.
- [ ] Linux GCC/Clang re-measured with pinned flags; ordering stable and documented.
- [ ] Secure API per-platform probe passes; fail-closed verified (no weak fallback).
- [ ] Small-request/pool-init decision made (keep 1023 fill vs lazy/on-demand vs pool reuse) — affects the design more than the generator.

Until then, xoshiro256\*\* is the **proposed default**, not locked.

## 7. Reproduction

- `bench_final.c` — throughput + checksum for all generators (64-bit path).
- `bench_init.c` — seed cost, full SAL-style init (1023 W-H), small-request overhead.
- `test128.c` — verifies the portable 128-bit low multiply vs `__int128`.
- Run: `gcc -O2 bench_final.c -o bf && ./bf <bytes> <reps>` (and `clang -O2 ...`).
- Target-specific builds use the same source/flags where possible; record any
  flags or toolchain versions per platform.

---

## 8. Release validation status (explicit; build vs RNG tests vs full regression)

Per the release-completion instruction, each result is reported distinctly —
no inference from packaging or from one test to another. "Not run" is stated
where it was not run.

### Linux x86_64 (this WSL environment)
- **Full AOO build:** attempted (`build.log`); **did not complete** — failed late
  linking `libvclplug_gen.so` (`cannot find -lXinerama/-lXrandr`; X11 dev libs
  unavailable, no root to apt-install). Not a pass.
- **In-tree SAL/RTL build / full SAL/RTL regression:** **not run** — the gbuild
  environment/`build` tool is not present in this container and the full build
  does not complete (missing X libs). So the in-tree full SAL/RTL regression is
  **not established** here.
- **RNG-specific verification (standalone, against the committed code):**
  behavioral PASS; deterministic/SHA-256 KAT PASS; concurrency PASS
  (8×200k get/add); TSan PASS (no races); ASan/UBSan PASS (behavioral,
  deterministic/KAT); strict `-Wall -Wextra` clean under GCC and Clang.
  These are evidence for the implementation, **not** a full in-tree SAL/RTL
  regression.
- **RNG-specific in-tree QA (`rtl_Random`, `rtl_Random_Deterministic`) built and
  run on Linux:** not established in this container (gbuild env absent); they
  passed on FreeBSD (below).

### FreeBSD amd64 (from `build-prng.txt`)
- **Full AOO build + packaging:** **PASS** ("Multiprocessing build is finished" /
  "Successful packaging process!", no errors).
- **Existing `rtl_Random` (qa_rtl_random):** **PASS — 10 tests.**
- **New `rtl_Random_Deterministic`:** **PASS — 6 tests** (3 SHA-256 + 3
  Streaming), correct C-object linkage, no duplicate-symbol/missing-main errors.
- **Full SAL/RTL regression sweep:** **not yet explicitly reported** — do not
  infer it from successful packaging or the two RNG-specific targets. (Outstanding.)
- ASan/UBSan / TSan on FreeBSD: not reported (out of the reported set).

### OS/2
Out of scope for this release (not built/tested).

### Summary (distinct results)
| Result | Linux | FreeBSD amd64 |
|--------|-------|--------------|
| Full AOO build | Not completed (X libs) | Pass (packaging) |
| RNG-specific in-tree QA | not run here (env) | Pass (10/10, 6/6) |
| RNG-specific standalone tests | Pass (behavioral, det/KAT, conc, TSan, ASan) | — |
| Full SAL/RTL regression | Not run | Not explicitly reported |
| OS/2 | Out of scope | Out of scope |

The full SAL/RTL regression sweep remains **outstanding** on both platforms and
must be run/recorded separately; it is not implied by the above.
