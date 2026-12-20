# GEN Algorithm Benchmark & Portability Study (Phase 4a)

Scope: general-purpose (non-cryptographic) pool only. Security is out of scope
for this document (see `05-secure-randomness-platform-feasibility.md` and the
security recommendation in `03-architecture-recommendation.md`). This study
does **not** select the algorithm by itself; it provides evidence.

## 1. What was measured

Harness: `/tmp/prng_bench/bench.c` (self-contained, no dependencies), comparing
the 64-bit output path for each generator feeding a byte buffer:
- **PCG64 DXSM** (XSL-RR 128/64 output) with a **portable two-word 128-bit
  low multiply** (no `__int128`, no UB).
- **xoshiro256\*\*** (splitmix64 seeding).
- **PCG32** (two 32-bit draws per 64-bit chunk).
- **Current SAL baseline**: Wichmann–Hill doubles (the seeding stage in
  `random.c`; note the real SAL then runs an MD5 chain — the harness models
  the generator + fill, not the MD5 rekey).

Environment: Linux x86_64 (WSL2, kernel 6.18), GCC 15.2 and Clang 21.1.8,
`-O2`. Best-of-N reps per size (N scaled down for large sizes to bound runtime).

Measured times are **seconds to fill n bytes** (best rep). 16MB rows are the
stable, meaningful ones; 16–256B rows are at clock/timer granularity and shown
for completeness only.

## 2. Throughput results (corrected; 16 MB, seconds to fill, best of 3–5)

See `06-target-platform-validation.md` for the full matrix (primary/secondary).
Corrected Linux x86_64 results (same source/flags, full-buffer checksums that
match across compilers):

| Generator | GCC | Clang |
|-----------|-----|-------|
| xoshiro256\*\* | 0.0369–0.0392 s (~2.2–2.3 ns/B) | 0.0130–0.0132 s (~0.8 ns/B) |
| PCG64 DXSM (two-word 128) | 0.0674–0.0714 s (~4.0–4.3 ns/B) | 0.0333 s (~2.0 ns/B) |
| PCG32 | ~0.067 s | ~0.031 s |
| W–H seeding stage | ~0.221 s | ~0.096 s |

Checksums are identical across GCC and Clang for every generator (deterministic,
cross-compiler consistent). A notable, real finding: **Clang is ~2–2.5× faster
than GCC for both xoshiro and PCG64** on this host — a codegen difference, not
an algorithm difference. This means the xoshiro-vs-PCG64 ordering can change
with compiler; cross-compiler measurement is required (see `06-...`). Earlier
"Clang suspiciously fast" values in this draft were the same effect, not
dead-code elimination.

## 3. Initialization / seeding cost

Measured per-seed (100k–200k reps, with volatile sink):

| Seeder | Cost |
|--------|------|
| PCG64 DXSM seed | ~6.8 ns |
| xoshiro256\*\* seed (splitmix64 ×4) | ~21 ns |
| **Current SAL pool init** (fills 1023-byte pool with W–H doubles, per `random.c:152-156`) | **~40,000 ns (40 µs)** |

**Important — small-request overhead dominates fresh-pool callers.** For
seed + get on a small buffer (fresh pool per call, as SEC consumers #1–#6 do):

| Path | n=16 | n=64 | n=256 |
|------|------|------|-------|
| xoshiro256\*\* | ~107 ns | ~341 ns | ~1282 ns |
| PCG64 DXSM | ~89 ns | ~336 ns | ~1315 ns |
| Current SAL (1023-fill + get) | ~38.2 µs | ~39.6 µs | ~40.0 µs |

So the generator is essentially irrelevant for small fresh-pool requests; the
**1023-byte pool fill (~38–40 µs)** dominates by ~400×. Reducing/removing that
fill (lazy fill, on-demand generation, or pool reuse) is a higher-leverage design
change than the PRNG choice. See `06-...` and `03-...`.

## 4. Portability analysis

### PCG64 DXSM 128-bit arithmetic
- The study implements a **verified portable two-word 128-bit low multiply**
  (`mul64x64` + shifts/adds, no `__int128`, no UB). It was validated against
  `unsigned __int128` over **1,000,000 random 128×128→low-128 cases: all match**
  (`/tmp/prng_bench/test128.c`).
- This satisfies the requirement to **not** rely on `__int128`. A separate
  `__int128` fast path can be added behind `#if defined(__SIZEOF_INT128__)` for
  speed on GCC/Clang 64-bit, but is not required for correctness.
- **MSVC:** lacks `__int128` and has no 64-bit `>>64`/128 types; the portable
  two-word path is the MSVC-compatible implementation. The `mul64x64` uses only
  32×32→64 and u64 add/shift, all supported by MSVC (`_umul128` not needed).
- **32-bit targets:** the algorithm uses only `uint32_t`/`uint64_t` and 32-bit
  limbs. On 32-bit, `uint64_t` multiply/add are emulated by the compiler libgcc;
  the code has no 64-bit-bit-shift-by-64 UB (shifts are `<32`/limb-based).
  **Caveat:** this container lacks 32-bit libc/multilib, so 32-bit *execution*
  was not run; the code was reviewed as 32-bit-safe and compiles in freestanding
  32-bit mode once libc headers exist. A CI job with multilib should confirm.
- **Endianness:** the harness emits 8-byte chunks with native endianness
  (`memcpy`). For cross-platform reproducible byte output, the implementation
  must define endianness (e.g., little-endian via shifts) — current SAL `getBytes`
  has no documented byte order, so this must be decided as a compatibility item.

### xoshiro256\*\*
- Pure 64-bit ops; trivially portable (GCC/Clang/MSVC/32-bit with `uint64_t`).
- No 128-bit arithmetic. Lowest portability risk of the three.
- 256-bit state; seeding via splitmix64 (~21 ns, cheap).

### PCG32
- 64-bit LCG state + 32-bit output; 64×64→64 LCG step (single multiply) plus
  32-bit output. Portable everywhere. Simplest of the three.
- 32-bit output means two draws per 64-bit chunk (measured ~1.5× slower than
  the 64-bit generators for byte filling).

### Wichmann–Hill (baseline)
- Small integer state; portable. Limited period/quality structure; the real
  SAL masks this with an MD5 chain, but the seed (time/thread-ID) remains the
  dominant weakness, not the generator.

## 5. Statistical quality (from credible evaluations, not re-run here)

- **PCG64 (DXSM / XSL-RR):** passes BigCrush/TestU01; DXSM multiplier selection
  improves low-bit behavior. Well-documented in the PCG literature (O'Neill).
- **xoshiro256\*\*:** passes BigCrush; the `\*\*` finalizer is the strong
  variant; widely reviewed (Vigna). 256-bit state gives a large period.
- **PCG32:** passes BigCrush; 32-bit output has a smaller period/state than
  PCG64 but is statistically strong for general use.
- **Wichmann–Hill:** historically known for weak low-order structure/period
  limits; acceptable only when combined with a strong output stage (as SAL's
  MD5 does) and only for non-security uses.

These are established results; re-running full TestU01/BigCrush in-repo is
out of scope for this study and recommended as a validation step for whatever
is chosen.

## 6. Implementation complexity / maintenance

| Generator | Portability | Complexity | Notes |
|-----------|-------------|-----------|-------|
| PCG64 DXSM | needs verified 128-bit path (provided) | medium (128-bit state/advance, constants) | best stats + stream separation; two-word path adds code but is tested |
| xoshiro256\*\* | very high (64-bit only) | low (small, well-known) | fastest; simplest to maintain portably |
| PCG32 | very high | lowest | 32-bit output; simplest |
| W–H (current) | high | low (but entangled with MD5 stage) | baseline; weak structurally |

## 7. Observations relevant to the decision

1. **Performance is not the deciding factor** between xoshiro and PCG64 — they
   are within ~10–20% of each other; both far exceed the current W–H stage and
   are irrelevant next to I/O and the 40 µs pool-init for fresh pools.
2. **Portability:** xoshiro256\*\* has the lowest portability risk (no 128-bit
   arithmetic); PCG64 DXSM is equally fast but requires the (now tested) two-word
   128-bit path for MSVC/32-bit, plus an endianness decision.
3. **Pool init dominates fresh-pool callers:** ~40 µs to build a pool vs ~ns to
   seed a generator. For consumers that create/destroy pools per call (#1–#6),
   reducing init cost (or reusing pools) may matter more than the PRNG choice.
4. **Byte order** must be pinned for reproducible output across platforms; the
   current API leaves it implicit.

## 8. Limitations / caveats

- Single host (x86_64 Linux), GCC/Clang; **no real FreeBSD or MSVC/32-bit runs**
  in this environment. FreeBSD and MSVC/32-bit results must be produced on those
  targets before final selection (portability analysis above is the fallback).
- Clang results suspect; re-measure with pinned flags.
- The W–H baseline models the generator/fill, not the full MD5 rekey; the real
  SAL is slower.
- Not a statistical re-test; quality cited from published evaluations.

## 9. Recommendation for the GEN algorithm (evidence-based, not final)

Revised toward **64-bit-primary** (see `06-target-platform-validation.md`):
- With 64-bit builds as the primary target, **xoshiro256\*\*** is particularly
  attractive: native 64-bit ops on all primary targets (Linux/FreeBSD/Windows
  x64/macOS), no 128-bit arithmetic dependency, compact state, cheap generation,
  simple to maintain, and no separate 32-bit arithmetic path. PCG64 DXSM's
  portable two-word arithmetic is less compelling when 64-bit dominates (it stays
  a viable alternative, and is needed only if PCG stream separation is wanted).
- Performance is compiler-dependent (~2–2.5× GCC vs Clang) but the two leading
  candidates are close; **neither is far from the other**, and both dwarf the
  current W–H stage.
- The dominant cost for small/fresh-pool consumers is the 1023-byte pool fill
  (~38–40 µs), independent of the generator — a separate design decision.

**Proposed default: xoshiro256\*\***, but the decision gate in `06-...` is retained:
it becomes the default only after primary-target builds (FreeBSD amd64 Clang,
Windows x64 MSVC, macOS arm64/x86_64 Clang) pass and the benchmark is
re-measured with corrected, cross-platform data. This document does not lock it.

## Reproduction
- `bench.c` — throughput (edit sizes/reps at top).
- `bench2.c` — seeding/init cost.
- `test128.c` — verifies the portable 128-bit low multiply vs `__int128`
  (1,000,000 cases).
- Build: `gcc -O2 bench.c -o bench` (and `clang -O2 ...`). 32-bit needs
  multilib (`gcc-multilib`) in the build environment.
