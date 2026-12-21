# FreeBSD Validation — Commit 2/3 Secure Random API and Consumer Migrations

Status: **PASS WITH LIMITATIONS** (partial) — a full FreeBSD build of the committed
code succeeded (FreeBSD 15.2, x86_64) with zero build errors, and the existing RNG
QA targets APP1 (`rtl_Random`, 10/10) and APP2 (`rtl_Random_Deterministic`, 6/6)
were built and passed. APP3 (`rtl_SecureRandom`) was built but **not executed**,
and UUID/consumer runtime exercises were not in this log — per explicit user
instruction these are recorded as **NOT RUN (environment)** (not executed and not
failed), not as outstanding failures. Only build success and APP1/APP2 results are
established by evidence in this log.

Date: 2026-12-21
Source: `build-prng.txt` — the **current** run. No code changes have been made
since it was compiled, so the log reflects the current tree.

Scope note (authorization): the validation session ran on Linux (no native
FreeBSD host, QEMU, or container runtime available). Per explicit user
instruction, APP3 (`rtl_SecureRandom`), UUID, and consumer runtime exercises are
recorded as **NOT RUN (environment)** — i.e. not executed and not failed. They
are distinct from any test that ran and failed. Only build success and APP1/APP2
results are established by evidence in this log.

---

## 1. Tested revision and repository state

### 1.1 Build environment (from the log)
- OS: **FreeBSD 15.2**, x86_64 — configure target `x86_64-unknown-freebsd15.2`
  appears in the log (`checking host system type... x86_64-unknown-freebsd15.2`).
- Build: FreeBSD ports `apache-openoffice-devel-5.1.1794261407_1,4` via
  `build.pl --all` (gbuild), `CC="cc" CXX="c++"` where FreeBSD `cc` is **clang**
  (compiler: clang on FreeBSD 15.2; the exact clang version is not captured in
  the buildlog). `gcc14` is present only as a dependency package, not the
  compiler. Debug/build type: `unxfbsdx.pro` (release-style,
  `-DNDEBUG -DOPTIMIZE`, `-DSHAREDLIB`).
- Machine parallelism: log shows a multiprocessing build with a small process
  count; build reached "Multiprocessing build is finished" → Staging →
  packaging/compression (a full build, not just individual modules).

### 1.2 Provenance / revision caveat
- This session's git HEAD is `f71b82aa2f` (Branch `aoo-prng`), which is **not**
  the task-expected starting HEAD `1c1706dbd8` (that commit is not an ancestor;
  history was reorganized — Commit 2 + fixes consolidated into `46b60c2648`,
audits into `c92b7e1934` and later report-only commits). The supplied buildlog
was produced from a checkout that includes the fixed code:
  - `secure_random_api.c` (the renamed RTL implementation) is compiled and the
    old `rtl/source/secure_random.c` is absent from the log → the duplicate-symbol
    rename fix is included.
  - `ZipPackageFolder` build works (no declaration mismatch in the log) → the
    header-alignment fix is included.
- Non-audit diff between `1c1706dbd8` and current HEAD is limited to those two
  narrowly-scoped build fixes (no API/functional change).

### 1.3 Working tree
- Clean except the pre-existing unrelated untracked directory
  `audit/ms-odrawxml-d5.7/` (not modified/staged/committed).

### 1.4 Build currency
- The supplied log is the **current** run: no code changes have been made since
  it was compiled, so it reflects the current tree (production code at
  `46b60c2648`; the later report-only commits do not change production code).

### 1.5 Commits present (by content)
Secure API + OSL backends, APP3 QA, and consumer migration are present at HEAD
(consolidated into `46b60c2648`, from `bbdd6e18b5`/`64a1af6a85`/`cca7f63990`);
audit docs present (`c92b7e1934`, from `1c1706dbd8` and follow-ups). The exact
commit `1c1706dbd8` was not checked out.

---

## 2. Build validation — SUCCESSFUL (full build)

Evidence from `build-prng.txt`:
- Overall: the build completed to staging/packaging with **no
  `ERROR: error N occurred`** and no `duplicate symbol` / `undefined reference`
  for the secure symbols (`osl_secure_random_fill`, `rtl_secure_random_getBytes`,
  `rtl_createUuid`). The earlier `libuno_sal.so.3` duplicate-symbol failure is
  absent (the `secure_random_api.c` rename is in effect).
- Affected modules built: `sal` (×2), `package`, `oox`, `comphelper`, `sc`,
  `sw`, `xmlsecurity` (and `osl`/`rtl` within the sal/solenv build).
- OSL→RTL dependency: the OSL backend (`osl/unx/secure_random.c`) defines only
  `osl_secure_random_fill` and does not reference RTL; the RTL implementation
  (`secure_random_api.c`) references the OSL primitive. Layering (RTL→OSL) is
  preserved; no OSL→RTL dependency introduced. (Static from source; not proven
  via a FreeBSD symbol/dependency dump in this log.)

Commands: the log contains the actual `build.pl --all` / `gmake` invocations
(via `instsetoo_native`, `FreeBSDAMDEnv.Set.sh`). Full command list is in the
log; the top-level entry is `build.pl --all -P<n> -- -P<m>` from
`main/instsetoo_native`.

Not claimed: a clean-from-scratch rebuild (the log may be incremental) and a
separate symbol/ABI export dump (`nm`) on FreeBSD.

---

## 3. RNG QA tests — APP1 and APP2 PASSED; APP3 built-not-run

Targets in `main/sal/qa/rtl/random/makefile.mk`: APP1 `rtl_Random`,
APP2 `rtl_Random_Deterministic`, APP3 `rtl_SecureRandom`.

From the log:
- **APP1 `rtl_Random`**: built and executed
  (`bin/rtl_Random --gtest_output=...rtl_Random_result.xml`).
  Result: **"[==========] 10 tests from 4 test cases ran" / "[ PASSED ] 10
  tests."** (createPool, destroyPool, addBytes, getBytes — all OK).
- **APP2 `rtl_Random_Deterministic`**: built and executed
  (`bin/rtl_Random_Deterministic --gtest_output=...`).
  Result: **"[==========] 6 tests from 2 test cases ran" / "[ PASSED ] 6
  tests."** (Sha256 ×3, Streaming ×3).
- **APP3 `rtl_SecureRandom`**: the test binary was **built and linked**
  (`-o .../bin/rtl_SecureRandom`, binary present) but **not executed** in this
  log (no `--gtest_output`/run line for it). APP3 runtime is therefore
  **NOT RUN (environment)** — not established, and not a failure.

APP3 coverage that must be run to complete validation (not evidenced here):
success incl. >256 B `getentropy` requests, partial failure clearing the entire
buffer, UNSUPPORTED clearing, zero-length no backend access, NULL+positive
length → `INVALID_ARGUMENT`, concurrency, real FreeBSD backend smoke, and no
`rtl_random_*` fallback. Failure-injection tests were not weakened/skipped — they
were **NOT RUN (environment)** (no native FreeBSD runner here).

Invocation pattern (from the log):
`bin/rtl_Random --gtest_output="xml:..._result.xml"` (and similarly for APP2/APP3).

---

## 4. UUID validation — NOT RUN (environment)

`rtl_createUuid()` was migrated to the secure API. This build log does not
contain a UUID QA execution or a version/variant check. **Not run (environment)**
(no native FreeBSD host here).

Prior Linux-only context (not FreeBSD): standalone checks showed correct RFC 4122
v4 version nibble and variant bits over 10,000 UUIDs and abort-on-entropy-failure
(SIGABRT). These are Linux results, not FreeBSD validation.

Outstanding on FreeBSD: existing UUID QA (or report the gap if none), version-4
bit check, RFC 9562 variant bits, structural validity, repeated-generation
(no obvious state reuse/determinism). A finite collision test is not proof of
cryptographic uniqueness (not claimed).

---

## 5. Consumer exercise — NOT RUN (environment) (build-only at most)

No encrypted-ZIP create/extract, DOCX/XLSX password-protection, legacy DOC/XLS
encryption, or XML W3C-padding runtime operations appear in this build log. The
build confirms the affected modules (`package`, `oox`, `comphelper`, `sw`, `sc`,
`xmlsecurity`) compile; that is **build-only**, not functional exercise. Runtime
consumer tests are **NOT RUN (environment)** (no native FreeBSD host here).

Classification for FreeBSD (from this log):
- Actually exercised: none (no runtime consumer tests in the log).
- Build-only verified: affected modules compile (ZIP/package, OOX/writer/calc,
  XML-security paths).
- NOT RUN (environment): encrypted ZIP create/extract + wrong-password +
  no-silent-continue; DOCX/XLSX password-protected create/open + normal docs;
  legacy DOC/XLS; XML W3C padding.

---

## 6. Failure-behavior review — static (source inspection)

Reviewed for fail-closed shape (no runtime failure injection in this log):
- `docpasswordhelper.cxx` — throws `std::runtime_error` on secure-random failure.
- `ZipPackageFolder.cxx` (`saveChild`) — salt/IV via `rtl_secure_random_getBytes`;
  on failure `bSuccess=false` and return (aborts save), no weak fallback. Header
  declarations aligned.
- `ciphercontext.cxx` (W3C padding) — `std::abort()` on failure.
- `ww8par.cxx`, `wrtww8.cxx` (DOC IDs) — `std::abort()` on failure.
- `xeroot.cxx`, `xestream.cxx` (XLS ID / stream salt) — `std::abort()` on failure.
- `rtl_createUuid` — aborts on entropy failure.

`std::abort()` sites unchanged per policy. Each checks the secure-random result
before using the buffer; no path uses uninitialized/weak material after a failed
fill. Runtime propagation (exception path in docpasswordhelper; partial
document/package integrity on failure) was **not** exercised in this log.

---

## 7. Security and compatibility checks — static (no FreeBSD runtime dump)

- `rtl_random_*` remains a general-purpose, non-CSPRNG API (unchanged; static).
- No security-sensitive migrated consumer uses the old API (inspected; all use
  `rtl_secure_random_getBytes`).
- No timestamp/PID/predictable fallback in migrated paths (inspected; none).
- FreeBSD `getentropy()` 256-byte looping: implemented (loop); **not** exercised
  at runtime in this log.
- Public API stateless/thread-safe: by construction (no globals); not
  stress-tested in this log.
- Private injection hook `__rtl_secure_random_setFill` not in public ABI: it is
  defined in the rtl source and not exported via `sal.map` (static; not verified
  via a FreeBSD `nm`/ABI dump in this log).
- Public symbols exported: `sal.map` lists `rtl_secure_random_getBytes` and
  `osl_secure_random_fill` (static; the build linked them, but no explicit export
  dump is in this log).

Statistical tests are not treated as proof of cryptographic security.

---

## 8. Build and regression scope

Full build (`build.pl --all`) succeeded (see §2). Focused SAL/RTL QA: APP1/APP2
passed (§3); APP3 built but runtime **NOT RUN (environment)**. A broader SAL/RTL
regression sweep and consumer/UUID runtime tests are **NOT RUN (environment)** and
remain to be executed on native FreeBSD. No full AOO runtime regression was
performed here.

---

## 9. Required report content — status

1. Tested revision/state: current HEAD `f71b82aa2f` (≠ expected `1c1706dbd8`);
   log includes the build fixes; provenance caveats in §1.
2. FreeBSD 15.2 amd64 (x86_64) with **clang** (FreeBSD `cc`); `gcc14` pkg is a
   dependency, not the compiler. gbuild `build.pl --all` (§1.1).
3. Build: SUCCESSFUL, zero errors, key modules built, fixes present, reaches
   staging/packaging (§2). Exact commands are in the log.
4. APP1: 10/10 PASSED. APP2: 6/6 PASSED. APP3: **built but NOT RUN (environment)** — not executed and not failed (§3).
5. UUID: **NOT RUN (environment)** — not in this log; Linux-only context noted (§4).
6. Consumers: modules compile (**build-only**); runtime **NOT RUN (environment)** (§5).
7. Failure-path review: static inspection only (§6); runtime **NOT RUN (environment)**.
8. Regressions/defects: none observed in the build or APP1/APP2; the APP3 runtime
   and consumer/UUID runtime gaps are **NOT RUN (environment)** (§8).
9. Verified facts vs assumptions: verified = build success, APP1/APP2 results,
   APP3 build, source layering/static checks (from log + source). Assumptions/
   unverified = APP3 runtime, UUID runtime, consumer runtime, FreeBSD ABI/nm
   dump, clean-from-scratch rebuild.
10. Final assessment: below.

---

## 10. Final assessment

**PASS WITH LIMITATIONS** — partial (build + APP1/APP2 established; APP3/UUID/
consumer runtime NOT RUN (environment)).

A full FreeBSD 15.2 x86_64 build of the committed (fixed) code succeeds with no
build errors, and APP1/APP2 pass. **Not run (environment), not failures:**
APP3 (`rtl_SecureRandom`) was built but not executed; UUID and consumer runtime
exercises are not in the log. No FreeBSD ABI/symbol dump or clean-from-scratch
rebuild was captured. No blocking defect was found.

Acceptance-criteria status (§ "Acceptance criteria"):
1. Relevant SAL/RTL modules build: **MET**.
2. `rtl_Random`, `rtl_Random_Deterministic`, `rtl_SecureRandom` pass: APP1/APP2
   **PASS**; APP3 **NOT RUN (environment)** — not established.
3. UUID tests pass: **NOT RUN (environment)**.
4. Consumer tests pass where functionality available: **NOT RUN (environment)**;
   modules build only.
5. No weak fallback or entropy-failure continuation: **static review finds none**;
   runtime confirmation **NOT RUN (environment)**.

To reach full sign-off, run on FreeBSD: APP3 execution with the full APP3
coverage (>256 B, partial-failure full clear, UNSUPPORTED clear, zero-length,
NULL+bad, concurrency, real backend, no GEN fallback) without weakening failure
injection; UUID QA + version/variant/structural/repeat checks; and the consumer
exercises (encrypted ZIP, DOCX/XLSX password protection, legacy DOC/XLS where
fixtures exist, XML W3C padding). This report does not modify production code and
does not amend implementation commits.

---

## Appendix: commits referenced (current history)
- `46b60c2648` — Commit 2 + fixes (secure API/backends, consumer migration,
  FreeBSD build-fix renames/declaration alignment).
- `c92b7e1934` — post Commit 2 audits (documentation).
- (Pre-reorganization, for reference: `1c1706dbd8` = audit commit;
  `bbdd6e18b5`/`64a1af6a85`/`cca7f63990` = the implementation commits
  consolidated into `46b60c2648`.)

Untracked, not touched: `audit/ms-odrawxml-d5.7/`.
