# Secure Randomness — Platform Feasibility & Fail-Closed API (Phase 4b)

Scope: the **security-oriented** random source (SEC-class consumers #1–#9 in
`01-consumer-requirements.md`). This is deliberately separate from the GEN PRNG
study (`04-algorithm-benchmark-portability.md`). A statistical PRNG — even PCG64
— is not a CSPRNG and does not satisfy this class when seeded from time/thread-ID.

Key finding carried over: `main/sal/osl` exposes **no** entropy API (no
`getrandom`, `/dev/urandom`, etc.). Each platform nonetheless has a native
facility; the question is how to expose it behind a fail-closed SAL API.

## 1. Design principle: fail closed

- If the platform cannot provide adequate randomness → **return an error**
  (and have callers fail). Do **not** silently fall back to W–H/PCG/xoshiro or
  to time-seeded state.
- The secure API must be distinguishable from the GEN API by name (see §6).
- Entropy acquisition must be independent of the GEN pools and thread-safe.

Proposed (naming TBD, but explicitly security-oriented): a function that fills a
buffer from a CSPRNG/OS entropy source and returns a status; or a secure pool
with create/get/destroy. Fail-closed means `create`/fill returns an error code
rather than a partially-seeded pool.

## 2. Platform entropy providers

| Platform | Native facility | API sketch | Notes |
|----------|-----------------|-----------|-------|
| Linux | `getrandom(2)` (glibc 2.25+), `/dev/urandom` | `getrandom(buf,len,0)`; fall back to opening `/dev/urandom` if `getrandom` unavailable/ENOSYS | Prefer `getrandom` (no fd, blocks until init done). `/dev/urandom` fallback widely available. Consider `getentropy` (glibc 2.25+/musl). |
| FreeBSD | `getentropy(2)` (12.0+), `/dev/urandom`, `arc4random*` | `getentropy(buf,len)` (max 256; loop for more) or `getrandom` (FreeBSD 12+ has `getrandom`? verify; `getentropy` is the portable one) | `getentropy` is the cleanest; for >256B loop or read `/dev/urandom`. `arc4random_buf` is CSPRNG but historical; prefer `getentropy`. |
| Windows | `BCryptGenRandom` (BCrypt primitive library), or `ProcessPrng`/`RtlGenRandom` | `BCryptGenRandom(NULL, buf, len, BCRYPT_USE_SYSTEM_PREFERRED_RNG)` | Modern, recommended. `RtlGenRandom` (`SystemFunction036`) is older but still available; `CryptGenRandom` legacy. Avoid deprecated APIs where possible. |
| macOS / iOS | `getentropy(2)` (10.12+), `SecRandomCopyBytes`, `/dev/urandom` | `getentropy(buf,len)` (max 256; loop) or `SecRandomCopyBytes(kSecRandomDefault, ...)` | `getentropy` is simplest; `SecRandomCopyBytes` for larger/legacy. |
| OS/2 | **Needs investigation** — no universally known modern getrandom-style API | Possibly `DosGenerateRandomBits`? / `/dev/urandom` emulation? | OS/2 is an unsupported/minor target for AOO today. Must confirm with an OS/2 expert; if no adequate facility, the secure API must fail closed on OS/2 (documented). |

Notes:
- `getentropy` is limited to 256 bytes per call on several platforms; for larger
  requests, loop and re-seed/combine, or read from `/dev/urandom` directly. The
  secure API should handle arbitrary lengths with a documented strategy.
- Blocking until the kernel's entropy pool is initialized is desirable
  (`getrandom` with flags=0 blocks early boot; `/dev/urandom` after init). Decide
  behavior for early-boot/embedded (fail closed vs block) — out of scope but note it.
- Fork/threads: OS CSPRNGs are thread-safe and fork-aware (kernel CSPRNG). No
  per-process state to manage for a direct OS-source API.

## 3. CSPRNG construction

Two viable shapes:
1. **Direct OS source** (preferred for simplicity and trust): read bytes from the
   OS CSPRNG and return them. No additional algorithm. This is the most
   defensible "security-oriented" implementation and avoids shipping a CSPRNG.
2. **OS-seeded CSPRNG** (e.g., a ChaCha20 or similar DRBG seeded from OS
   entropy) if a single in-process stream with stream separation is needed.
   More machinery, more review surface; only if the direct-source API can't meet
   requirements (e.g., need independent streams / fork-reseeding control).

Recommendation: start with **direct OS CSPRNG source** (option 1). It is the
smallest correct thing and least likely to be subtly wrong. Add a DRBG only if a
concrete requirement appears.

## 4. Compatibility plan (older platforms / edge cases)

- **Old OS/glibc without `getrandom`:** fall back to `/dev/urandom` (Linux),
  `getentropy` if available (FreeBSD/macOS), `BCryptGenRandom` (Windows,
  available since Vista-era), `SecRandomCopyBytes` (older macOS). Document the
  minimum version per platform for each facility.
- **Missing facility / open failure:** return the error code; caller fails
  (fail closed). Provide a clear error enum value (e.g., `rtl_Random_E_Entropy`
  or similar) distinct from `Argument`/`Memory`.
- **OS/2:** if no adequate facility is confirmed, document that the secure API
  returns an error on OS/2 (fail closed) rather than a weak fallback. Coordinate
  with OS/2 maintainers. OS/2 is not a current primary AOO build target, so this
  is a documented limitation.
- **Early boot / containers:** `getrandom(2)` blocks until the pool is seeded
  (unless `GRND_NONBLOCK`). Decide: block (default) vs `ENOSPC`/`EAGAIN` to
  caller. Recommend blocking with a documented timeout policy if any.
- **Length limits:** `getentropy` 256B/call; loop for larger, or use
  `/dev/urandom`/`BCryptGenRandom`/`getrandom` (which allow large lengths). The
  secure API must support arbitrary lengths used by consumers (16B–32B here, but
  `GenerateRandomByteSequence(nLength)` is arbitrary).

## 5. Integration options (architectural)

- **(a) Add an entropy/secure API to osl/SAL** and call it from the SEC
  consumers. Central, avoids duplicating platform code per caller. Cost: touches
  the osl layering (build across all 5 platforms).
- **(b) Route SEC consumers to an existing CSPRNG** (OpenSSL `RAND_bytes`/
  `EVP_RAND`, or NSS `PK11_GetRandom`) already present in the tree. Lower new
  code, but couples AOO crypto-library availability to the SAL path and may not
  be available/linkable in all configurations (e.g., minimal builds, non-AES
  builds).
- **(c) Per-caller platform shims.** More duplication, less coupling; not
  recommended.

Recommendation: **(a) a small osl/SAL secure-random API backed by the native
facilities above**, with **(b)** as a fallback consideration only if osl changes
are infeasible. Keep the GEN API separate. This aligns with the §03
recommendation ("add a distinct security-oriented capability backed by OS
entropy").

## 6. API naming (per the preliminary position)

Use an explicitly security-oriented name — not an ambiguous `random` name. E.g.
a distinct family such as `rtl_secure_*` (or `rtl_random_secure_*`), with a
clear return status that can signal entropy failure. Do not reuse the GEN
`rtl_random_*` symbols for secure output. Exact names/surface to be confirmed
with the architecture decision.

## 7. Consumer routing & fail-closed impact

- SEC consumers (#1 doc-password salt, #2/#3 zip salt/IV, #4 W3C padding,
  #5/#6 .doc/.xls doc IDs) must switch to the secure source and **must handle
  failure** (currently many assume success / abort in `uuid.cxx`). Fail-closed
  means these call sites need explicit error handling (throw/abort) — a behavior
  change requiring sign-off, especially where the API is C and callers may not
  expect failures.
- #7 UUID: currently a static pool with no explicit seed. Decide whether UUIDv4
  needs a security guarantee or only uniqueness (see §8). If security, route to
  the secure source; if only uniqueness, a well-seeded GEN pool may suffice.
- #8/#9 pipe names: classify by whether they protect access (security) or merely
  identify endpoints (uniqueness). Not automatically security-sensitive.

## 8. Test/validation plan (post-decision)

- Known-answer / smoke tests per platform for the secure API (non-zero length,
  error when source unavailable via fault injection).
- Assert no time/thread-only seeding path remains in SEC consumers (grep +
  review).
- Fail-closed test: simulate entropy unavailability → confirm error, not weak
  bytes.
- Concurrency: parallel fills produce distinct, valid bytes; thread-safety of
  any pooled secure state (or stateless direct-source design avoids this).
- Build matrix: Linux, FreeBSD, Windows (MSVC/MinGW), macOS, OS/2 (or documented
  exclusion).

## 9. Open items

- Confirm OS/2 facility or document fail-closed exclusion (needs OS/2 expert).
- Confirm minimum OS versions per facility for the compatibility matrix.
- Decide direct-OS-source vs OS-seeded DRBG (recommend direct source).
- Decide error enum and fail-closed call-site handling policy (sign-off).
- UUID/pipe classification (§7/§03) to finalize routing.

## Caveats
- Some API availability versions (getrandom on FreeBSD, getentropy minimums,
  BCryptGenRandom availability) should be verified against the exact OS versions
  AOO still supports; the table reflects commonly available facilities and must
  be confirmed per support matrix.
- No OS/2 or Windows/FreeBSD runtime testing was possible in this environment;
  platform feasibility is from documented APIs and must be validated on-target.
