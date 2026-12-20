# SAL Random Pool — Algorithm Evaluation (Phase 3)

Scope note: **statistical PRNG quality is evaluated separately from security.**
PCG64 DXSM, xoshiro256\*\*, PCG32 and Wichmann–Hill are all non-cryptographic.
None is acceptable as the sole source for SEC-class consumers (#1,#2,#3,#5,#6,
and token-like uses of #7) unless seeded from an adequate entropy source and
understood as a PRNG, not a CSPRNG. See `03-architecture-recommendation.md`.

## Candidates

| Candidate | State | Output | Notes |
|-----------|-------|--------|-------|
| PCG64 DXSM | 128-bit state + 128-bit increment (or 64-bit LCG state with DXSM selection) | 64-bit | PCG family; DXSM = multiplication variant, high quality, good statistical test results; 64-bit output |
| xoshiro256\*\* | 4×64-bit (256-bit) | 64-bit | Very fast, simple, big state; `\*\*` finalizer strong; passes BigCrush |
| PCG32 | 64-bit LCG state + 128-bit increment (or 32/64 variants) | 32-bit | Smallest/simplest PCG; 32-bit output; excellent portability |
| Wichmann–Hill (current) | 3×31-ish (Int16 state in SAL) | double | Current `__rtl_random_data`; small state, known limited period/quality; used to fill 1023-byte pool then MD5 chain |

Important: the current SAL does not output the Wichmann–Hill stream directly.
It uses `__rtl_random_data` to seed a 1023-byte pool and then runs an MD5
counter/chain (`random.c`). So the "existing baseline" is effectively
**Wichmann–Hill-seeded → MD5-based counter output**, not raw W–H. Algorithm
evaluation should compare the *proposed generator* feeding the same MD5 output
stage, or replacing the whole stage, and must preserve the public API.

## PCG64 DXSM specifics to verify

### 128-bit arithmetic without assuming `__int128`
- PCG64's LCG/advance uses 128-bit multiply/state. DXSM variant uses a 128-bit
  multiplier and optionally 128-bit state.
- Options:
  1. `__int128` (GCC/Clang) — fastest on 64-bit; **not** available on MSVC
     (MSVC has `_umul128`/`__umulh` intrinsics, no `__int128`) and not on all
     32-bit targets.
  2. Portable two-word (hi/lo `uint64_t`) 128-bit add/multiply — fully
     portable, slightly slower; implement `mul128`, `add128`, `ldexp/shift`
     primitives.
- AOO supports Windows (MSVC and MinGW), macOS (Clang), Linux (GCC/Clang),
  FreeBSD, OS/2. MSVC lacks `__int128`, so a portable two-word path (or
  compiler-intrinsic abstraction) is required for a single codebase. A 32-bit
  build also needs care (no native 64-bit multiply on some targets, though
  `uint64_t` ops are usually emulated via `__int64`/helper).
- Recommendation for evaluation: implement a **portable 128-bit helper** and
  optionally an `__int128` fast path behind `#if`, and benchmark both. Do not
  assume `__int128`.

### Initialization and stream separation
- PCG supports explicit `state` + `increment` (stream) selection; distinct
  streams via independent increments. Useful if a future design needs multiple
  independent streams per pool. Current SAL has one stream per pool and no
  stream API — any new API must not break existing single-stream behaviour.
- Seeding: PCG `pcg_setseq_128_srandom_r` mixes a seed via LCG; with only a
  time seed the *state* can still be predictable even though the algorithm is
  good. Seed quality is the dominant factor, not the PRNG choice.

### Arbitrary-length byte generation
- 64-bit output → bytes: trivial (LE/BE encoding). For a request of `n` bytes,
  emit 8-byte chunks; handle the tail. The existing `getBytes` writes raw bytes
  into a caller buffer, so this maps directly. Byte order should be fixed
  (document endianness) or made endian-independent (mask/shift) for
  reproducibility across platforms.

### Statistical quality and performance
- PCG64 DXSM: passes TestU01/BigCrush; strong; ~1–2 ns/64-bit on 64-bit;
  DXSM selection improves low-bit behavior vs LCG.
- xoshiro256\*\*: fastest of the set on 64-bit; strong; 256-bit state.
- PCG32: very fast and tiny; 32-bit output means two draws per 64-bit value;
  fine for byte output but more per-byte overhead than 64-bit generators.
- Wichmann–Hill baseline: small state but limited period structure; the MD5
  stage masks some weaknesses but the seed is the real weakness. Use as
  performance/behavior baseline only.

### State handling and concurrency
- All four are stateless-per-call if the caller owns state. SAL's pool owns the
  state, so concurrency depends on pool locking, not the generator. Any new
  design must define per-pool locking (see migration §).
- xoshiro256\*\*/PCG64 need no special alignment; PCG32 minimal.

## Comparison matrix (general-purpose only)

| Criterion | PCG64 DXSM | xoshiro256\*\* | PCG32 | W–H (current stage) |
|-----------|-----------|----------------|-------|---------------------|
| 64-bit output | yes | yes | no (32-bit) | n/a (bytes via MD5) |
| State size | 128 (+inc) | 256 | 64 (+inc) | small |
| Portability w/o `__int128` | needs two-word path | easy (64-bit ops) | easy | easy |
| Speed (64-bit, 64-bit target) | very fast | fastest | fast (2× per 64-bit) | baseline |
| Statistical strength | very strong | very strong | strong | baseline (masked by MD5) |
| Stream separation | native (increment) | via state jump/seed | native (increment) | none |
| Arbitrary byte output | easy | easy | easy | already implemented |
| Existing integration | replace generator + output stage | replace generator + output stage | replace + 32→64 | current |

## Decision inputs (not the decision)

- Consumers need: (a) general-purpose speed/quality (#10–#16), and (b) SEC
  material with real entropy (#1–#9). A single statistical PRNG cannot serve (b)
  without an entropy source and a CSPRNG design.
- PCG64 DXSM is the strongest general-purpose candidate with good stream
  support and 64-bit output, at the cost of portable 128-bit arithmetic.
- xoshiro256\*\* is the simplest/fastest to implement portably (64-bit ops
  only), no 128-bit dependency — attractive if we want minimal portability
  risk for the GEN path.
- PCG32 is the most portable/simplest but 32-bit output and weaker than the
  other two; a fallback if 128-bit proves too costly.
- The existing W–H+MD5 stage is the behavioral baseline and should be
  preserved for any compatibility-sensitive output (e.g., if any test or
  on-disk format depends on exact bytes — currently none found, but must be
  confirmed before changing).

## Validation plan (post-decision, not now)
- Deterministic internal seeding for tests; known-answer tests for the new
  generator; pool independence; concurrency stress; throughput/init benchmark
  vs W–H+MD5; statistical spot-check (e.g., small TestU01/BigCrush subset) on
  the GEN path only.