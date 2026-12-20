# SAL Random Pool — Consumer Requirements Matrix

Phase 2 deliverable. Based on the Phase 1 inventory of all real consumers of
`rtl_random_createPool` / `rtl_random_getBytes` / `rtl_random_addBytes` /
`rtl_random_destroyPool` (all in `main/`; the `.kilo/worktrees/*` hits are a
mirror, not consumers).

Legend for classification:
- **SEC** = security-sensitive (key/IV/salt/doc-ID-derived material). Needs
  cryptographically strong, unpredictable bytes. A statistical PRNG — even a
  good one — does NOT satisfy this if its seed is predictable.
- **GEN** = general-purpose (uniqueness, distribution, simulation). Statistical
  quality and throughput matter; predictability is acceptable.

Contract facts established from `main/sal/rtl/source/random.c`:
- `addBytes` immediately mixes seed material into the pool state
  (`__rtl_random_seedPool` XORs new bytes into `m_pData` and rehashes the
  digest), i.e. it is a "mix immediately" reseed/mix, not a deferred buffer.
- `getBytes` rekeys the MD5 digest per call and mixes a monotonically
  incrementing `m_nCount` (`random.c:258-265`), so output depends on call order
  and count. There is no stream/state separation concept; one pool = one stream.
- Pools are opaque `void*`; the API exposes no thread-safety contract. Several
  consumers hold static pools from `static` initializers with no lock.

## Matrix

### Security-sensitive (SEC)

| # | Consumer | File:lines | Bytes | Purpose | Call chain / derivation | Needs | Concurrency |
|---|----------|-----------|-------|---------|------------------------|-------|-------------|
| 1 | Doc password helper (`GenerateRandomByteSequence`) | `comphelper/source/misc/docpasswordhelper.cxx:271-283` (caller :83) | 16 | PBKDF2 salt for modify-password (`GenerateNewModifyPasswordInfo`) | salt → `GeneratePBKDF2Hash(password, salt, 1024, 16)`; salt stored in the doc's password info | Unpredictable salt (password-storage salt). A guessable salt lets an attacker pre-compute/confirm hashes; strength depends on the password. **SEC** | fresh pool per call (no shared state) |
| 2 | Zip package save (seed) | `package/source/package/zippackage/ZipPackage.cxx:1246-1259` | 8 seed | Seeds a pool used to generate per-entry salt+IV | seed → pool → salt(16)+IV(block size) → AES/encryption key for zip entries | Unpredictable **and unique** salt+IV per entry. IV reuse or predictable salt weakens the cipher. **SEC** | per-save pool, shared recursively by `ZipPackageFolder` |
| 3 | Zip salt/IV generation | `package/.../ZipPackageFolder.cxx:462-472` | 16 + block | entry salt + IV | passed to stream as `setSalt/setInitialisationVector`, written to manifest | Unique per entry (reuse = catastrophic for CTR/CBC IVs); unpredictable. **SEC** | shared within one save |
| 4 | W3C cipher padding | `xmlsecurity/.../nss/ciphercontext.cxx:208-214` | padding−1 | W3C padding randomisation | padding bytes only (last byte = pad length) | Randomness (not key); predictability of padding is low-impact but should still be unpredictable. **SEC-soft** | fresh pool per call |
| 5 | .doc export doc ID | `sw/source/filter/ww8/ww8par.cxx:4954-4970` and `wrtww8.cxx:3193-3201` | 16 | document ID | `MSCodec_Std97::InitKey(password, docId)` — **doc ID is a direct key input** (see `filter/inc/filter/msfilter/mscodec.hxx:219-221`) | Unpredictable doc ID; a time-seeded ID is an attacker-known key component for encrypted .doc export. **SEC** | fresh pool per export |
| 6 | .xls export doc ID + stream salt | `sc/source/filter/excel/xeroot.cxx:260-266` and `xestream.cxx:587-590` | 16 + 16 | doc ID and stream salt | doc ID → key; salt → stream encryption | Unpredictable doc ID and salt. **SEC** | fresh pool per export |
| 7 | `rtl_createUuid` (UUIDv4) | `sal/rtl/source/uuid.cxx:99-124` | 16 | RFC 4122 v4 UUID | static global pool, no explicit seed (relies on `initPool` entropy); version/variant bits forced (:120-123) | Unpredictable (leaks nothing) but must be **collision-resistant** for uniqueness; unpredictability matters if UUIDs are used as secrets/tokens. **SEC for tokens / GEN-uniqueness otherwise** | **guarded** by global mutex (:103) ✅ |
| 8 | Uno bootstrap pipe name | `cppuhelper/source/bootstrap.cxx:548-561` | 16 | local `-accept` pipe name | fresh pool, no explicit seed | Local IPC name; low direct impact, but a pipe name can be a security boundary (accepts connections). Unpredictable preferred. **SEC-soft** | per-boot |
| 9 | Deployment pipe ID | `desktop/.../dp_misc.cxx:433-449` | 32 (hex) | `generateRandomPipeId` | static pool, no explicit seed | IPC pipe name; uniqueness matters. **SEC-soft / GEN-uniqueness** | static global, **no lock** ⚠️ |

### General-purpose (GEN)

| # | Consumer | File:lines | Bytes | Purpose | Needs | Concurrency |
|---|----------|-----------|-------|---------|-------|------------|
| 10 | Bookmark names | `sw/.../crsr/bookmrk.cxx:184-199` | 4 (cached once) | unique bookmark suffix | uniqueness (retry-free, counter-extended) | static, **no lock** ⚠️ |
| 11 | Number-range / ID | `sw/.../doc/docnum.cxx:2429,2831` | 4 | IDs | uniqueness | static, **no lock** ⚠️ |
| 12 | XML `id` | `sfx2/.../Metadatable.cxx:398-416` | 4 | XML id (retry-on-collision loop) | uniqueness (loop) | static, **no lock** ⚠️ |
| 13 | Calc `RAND()` addin seed | `scaddins/.../analysis.cxx:810-834` | 16 seed | seeds KISS for `RAND()` | distribution (uniform in [min,max)), performance | static, seeds once |
| 14 | Calc `RAND()`/`RND` seed | `sc/.../interpr1.cxx:1829-1846` | 4+16 | seeds CNG/XS/KISS | distribution, performance | static, seeds once |
| 15 | BinaryURP correlation id | `binaryurp/source/bridge.cxx:84-86` | `sizeof n` | message correlation | uniqueness | fresh per call |
| 16 | Tests | `writerfilter/qa/.../testQName.cxx`, `framework/test/threadtest.cxx` | assoc | test ids | determinism desirable for reproducible tests | per-call |

## `addBytes` contract investigation

- Callers that seed: #1,#2,#4,#5,#6,#8,#9 (and #13/#14 in some paths) pass
  `osl_getSystemTime` (and, for zip, only time). **None pass OS entropy.**
- The current implementation mixes `addBytes` input into the MD5 chain
  immediately (XOR into `m_pData` + rehash), so a caller-supplied seed does
  affect state before the next `getBytes`. There is no requirement documented
  that `addBytes` be deferred, buffered, or callable concurrently.
- Because `getBytes` rekeys per call and folds in `m_nCount`, output is
  **not reproducible from a seed alone** across call sequences — relevant if
  any caller (Calc `RAND()` tests) expects repeatability. Current Calc seeding
  happens once per process, so within-process sequences are deterministic given
  the same seed; across processes they are not.

## Cross-cutting requirements per class

- **Encryption keys / password bytes (#1, #5, #6):** need a CSPRNG seeded with
  adequate OS entropy. Current time-only seed is insufficient. Note that even a
  CSPRNG must be seeded from a real entropy source; the SAL pool today has no
  access to one (see §Entropy availability).
- **Encryption salts / IVs (#2, #3, #4, #6):** need unpredictable **and
  unique** values per use. Uniqueness is at least as important as
  unpredictability for IVs. Salt/IV must not be reused across documents/files.
- **UUIDs / pipe IDs (#7, #8, #9):** need collision resistance (uniqueness);
  unpredictability only if used as secrets/tokens. Pipe names should be
  unguessable to avoid squatting/collision with other instances.
- **Doc IDs / XML IDs (#5, #6, #11, #12):** uniqueness is the hard requirement;
  predictability matters only where the value feeds key material (#5/#6) or is
  otherwise exposed.
- **Calc random (#13, #14):** distribution quality, performance, and
  (ideally) reproducible seeding for tests. Not security.
- **Correlation IDs (#15):** uniqueness/thread-safety.
- **Tests (#16):** deterministic seeding is desirable; current test usage just
  consumes bytes.

## Entropy availability finding

- `main/sal/osl/` exposes **no** entropy/random API: grep for
  `osl_getRandomBytes`, `getrandom`, `/dev/urandom`, `/dev/random` in
  `main/sal/` returns nothing. The pool is fully self-contained
  (thread ID + system time + Wichmann–Hill LCG).
- AOO's own crypto (OpenSSL 3.x under `main/openssl`, NSS in
  `main/xmlsecurity/.../nss`) has its own RNG, but the SAL pool does not
  delegate to it and there is no shared entropy helper.

Implication: making the *security* path correct requires either (a) adding an
entropy source to osl/SAL (read `/dev/urandom`, `getrandom(2)`, `BCryptGenRandom`,
`SecRandomAllocateBytes`, OS/2 equivalent), or (b) routing the specific
security consumers to an existing CSPRNG (OpenSSL/NSS) at the call site. This
is an architectural decision, not a PRNG swap.