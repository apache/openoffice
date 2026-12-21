# FreeBSD Validation — Commit 2/3 Secure Random API and Consumer Migrations

Status: **INCOMPLETE** — native FreeBSD build and QA execution could not be
performed from the available environment (this session runs on Linux/WSL2, not
FreeBSD). No FreeBSD build/test results are claimed below.

Date: 2026-12-21

---

## 1. Tested revision and repository state

This section records what was inspected and the provenance problems found.

### Environment (actual)
- Host OS: **Linux** (WSL2), kernel `6.18.58.1-microsoft-standard-WSL2`,
  x86_64. `uname -s` = `Linux`.
- `freebsd-version`: not available (not FreeBSD).
- No docker/podman, no qemu-system/bhyve VM, no `/usr/ports` AOO build workdir
  on this host. `pfgbsd/` is a FreeBSD **source** tree, not a runnable userland
  or kernel; FreeBSD ELF binaries cannot execute on the Linux kernel.
- Conclusion: **native FreeBSD execution was not available**, so native FreeBSD
  builds and QA runs could not be performed here.

### Repository / HEAD mismatch
- Repository remote: `git@github.com:pgiffuni/openoffice.git` (origin),
  `https://gitbox.apache.org/repos/asf/openoffice.git` (upstream).
- Branch: `aoo-prng`.
- Current HEAD: `c92b7e1934` (`audit: post Commit 2 - record implementation/validation and build-fix history`).
- The task specified **expected starting HEAD `1c1706dbd8`**. That commit is
  present in the repo but is **not an ancestor** of the current HEAD; the history
  was reorganized (Commit 2 + fixes consolidated into `46b60c2648`, audits into
  `c92b7e1934`) in prior work.
- Non-audit diff between `1c1706dbd8` and current HEAD is limited to two
  narrowly-scoped build fixes (no functional API change):
  - `main/sal/rtl/source/secure_random.c` → `secure_random_api.c` (rename to
    resolve a FreeBSD `libuno_sal.so.3` duplicate symbol), plus the accompanying
    `rtl/source/makefile.mk` and QA `makefile.mk`/test-hook updates.
  - `main/package/inc/ZipPackageFolder.hxx`: aligned `saveChild`/`saveContents`
    declarations after dropping the removed `rtlRandomPool` parameter (oox build
    fix).

  The functional secure API and consumer-migration content is equivalent to
  `1c1706dbd8`; the tree differs by those build fixes and audit hash updates.

### Working tree
- Clean except the pre-existing, unrelated untracked directory
  `audit/ms-odrawxml-d5.7/` (not modified, staged, or committed).

### Confirmed commits present (by content)
The commits listed in the task were consolidated; the corresponding content is
present at HEAD:
- Secure API + OSL backends — present (`46b60c2648`, from `bbdd6e18b5`).
- Secure API QA tests (APP3) — present (`46b60c2648`, from `64a1af6a85`).
- Consumer migration — present (`46b60c2648`, from `cca7f63990`).
- Audit documentation — present (`c92b7e1934`, from `1c1706dbd8` and follow-ups).

**Provenance caveat:** the exact commit `1c1706dbd8` was not tested; current HEAD
was inspected instead. Because this environment cannot build/test on FreeBSD, no
claim is made that "the committed code builds on native FreeBSD" for either
revision.

---

## 2. Build validation — NOT RUN

Native FreeBSD build of SAL/OSL/RTL and affected consumers: **not performed**
(no FreeBSD toolchain/environment here). No build commands were executed on
FreeBSD, and no results are reported.

What was verified instead (Linux, prior work, for context only — **not** FreeBSD
validation):
- The osl/unx and rtl secure-random implementations compile cleanly on Linux
  (`-Wall -Wextra`, GCC and Clang).
- The secure API and the renamed `secure_random_api.c` build and behave correctly
  in standalone Linux harnesses (success, >256 B, partial-failure full clear,
  UNSUPPORTED clear, abort on entropy failure).

These Linux results do **not** substitute for native FreeBSD builds and are not
reported as FreeBSD build validation.

Missing / outstanding for a real FreeBSD build:
- FreeBSD version/architecture and compiler (unknown here).
- The established build procedure invocation (the referenced `build-prng.txt` is
  no longer present at `/home/pedro/projects/`; a prior log at that path was used
  historically but is unavailable now).

---

## 3. RNG QA tests — NOT RUN

Targets confirmed present in `main/sal/qa/rtl/random/makefile.mk`:
- APP1: `rtl_Random`
- APP2: `rtl_Random_Deterministic`
- APP3: `rtl_SecureRandom`

Execution on native FreeBSD: **not performed**. No pass/fail counts, logs, or
skips are reported. In particular, the required APP3 coverage (success,
>256-byte `getentropy` requests, partial-failure full clear, UNSUPPORTED clear,
zero-length no backend access, NULL+positive length `INVALID_ARGUMENT`,
concurrency, real FreeBSD backend smoke, no `rtl_random_*` fallback) was **not**
executed on FreeBSD.

Failure-injection tests were not weakened or skipped (they were not run at all).

---

## 4. UUID validation — NOT RUN (on FreeBSD)

`rtl_createUuid()` was migrated to the secure API. No FreeBSD UUID QA was run.

Context from Linux (prior work, not FreeBSD): standalone checks showed correct
RFC 4122 v4 version nibble and variant bits over 10,000 generated UUIDs and
abort-on-entropy-failure (SIGABRT). These are Linux results only.

Outstanding on FreeBSD:
- Existing UUID QA tests (run or report the gap if none exists).
- Version/variant bit check, structural validity, and repeated-generation
  (no obvious state reuse/determinism) on the FreeBSD backend.
- A finite collision test is not proof of cryptographic uniqueness (not claimed).

---

## 5. Consumer exercise — NOT RUN (on FreeBSD)

No ZIP-encryption, OOXML password-protection, legacy DOC/XLS encryption, or
XML-security W3C-padding operations were executed on FreeBSD.

Classification (all "Not tested" for FreeBSD):
- Encrypted ZIP create/extract with correct password, incorrect-password
  failure, and no silent save-continuation on secure-random failure — not tested.
- Password-protected DOCX / XLSX create/open, and normal documents open/save —
  not tested.
- Encrypted DOC / XLS create/open (where fixtures/build support) — not tested.
- XML-security W3C padding path — not tested.

Every item is "Not tested due to unavailable native FreeBSD execution," not
"build-only verified" and not "actually exercised." No coverage was invented.

---

## 6. Failure-behavior review — code inspected, not exercised

The migrated consumer paths were inspected for fail-closed shape (static review;
no runtime failure injection on FreeBSD):

- `docpasswordhelper.cxx` — throws `std::runtime_error` on secure-random failure.
- `ZipPackageFolder.cxx` (`saveChild`) — generates salt/IV via
  `rtl_secure_random_getBytes`; on failure sets `bSuccess=false` and returns,
  aborting the save (no weak fallback). Header declarations aligned.
- `ciphercontext.cxx` (W3C padding) — `std::abort()` on failure.
- `ww8par.cxx`, `wrtww8.cxx` (DOC IDs) — `std::abort()` on failure.
- `xeroot.cxx`, `xestream.cxx` (XLS ID / stream salt) — `std::abort()` on
  failure.
- `rtl_createUuid` — aborts on entropy failure (verified on Linux via injected
  UNSUPPORTED; SIGABRT).

`std::abort()` call sites (XML padding, WW8, Excel, UUID) were left unchanged per
policy. Control flow: each checks the secure-random result before using the
buffer; there is no path to use uninitialized/weak material after a failed fill.
Runtime propagation for exception-based paths (docpasswordhelper) and partial
document/package integrity on failure were **not** exercised on FreeBSD.

---

## 7. Security and compatibility checks — static only (no FreeBSD build)

- `rtl_random_*` remains a general-purpose, non-CSPRNG API: unchanged (static).
- No security-sensitive migrated consumer uses the old API: inspected (all six
  consumer groups use `rtl_secure_random_getBytes`).
- No timestamp/PID/predictable fallback in migrated paths: inspected (none;
  fail-closed only).
- FreeBSD `getentropy()` 256-byte limit handling: implemented (loop); **not**
  exercised on FreeBSD.
- Public API stateless/thread-safe: by construction (no globals); **not**
  stress-tested on FreeBSD.
- Private injection hook `__rtl_secure_random_setFill` not in public ABI: it is
  defined in the rtl source and not exported via `sal.map` (static check; not
  verified via a FreeBSD `nm`/ABI dump).
- Public symbols exported as intended: `sal.map` lists
  `rtl_secure_random_getBytes` and `osl_secure_random_fill` (static); export
  verified on Linux, not on FreeBSD.

Successful statistical tests are not treated as proof of cryptographic security.

---

## 8. Build and regression scope — NOT RUN

Focused SAL/RTL builds and the broader SAL/RTL regression suite were not run on
FreeBSD. No full AOO build was attempted (not practical/available here). No
regression results are reported.

---

## 9. Required report content — status

1. Tested revision/state: recorded above (current HEAD `c92b7e1934`; expected
   `1c1706dbd8` not an ancestor; non-audit diff limited to two build fixes).
2. FreeBSD/arch/compiler/build config: **unknown — not a FreeBSD host**.
3. Build commands/results: **none (not run)**.
4. APP1/APP2/APP3 results: **none (not run)**.
5. UUID results: **none on FreeBSD** (Linux-only context noted).
6. Consumer results: all "Not tested" on FreeBSD.
7. Failure-path review: static inspection done; runtime not exercised.
8. Regressions/defects/limitations: no FreeBSD regressions observed (none
   observed because not run). Limitations: environment is Linux, not FreeBSD.
9. Verified facts vs assumptions: verified facts are limited to source
   inspection and prior Linux builds/tests; all FreeBSD-specific items are
   assumptions/unverified.
10. Final assessment: see below.

---

## 10. Final assessment

**INCOMPLETE.**

Native FreeBSD build and QA execution could not be performed because this
session runs on Linux/WSL2 with no FreeBSD toolchain, VM, or build environment,
and the referenced `build-prng.txt` is no longer present. In addition, the
current HEAD (`c92b7e1934`) is not the task-expected `1c1706dbd8` (history was
reorganized; the non-audit difference is two narrowly-scoped build fixes).

No FreeBSD build, APP1/APP2/APP3 run, UUID FreeBSD test, or consumer exercise
was performed, and none is claimed. Linux-only builds/tests from prior work are
not FreeBSD validation.

To complete validation, run on native FreeBSD (or provide a FreeBSD build/test
environment) with the established AOO build procedure:
1. Confirm provenance (branch/HEAD/tree) — note the expected vs current HEAD
   difference.
2. Build SAL/OSL/RTL and affected consumers; check exports (`nm`/`sal.map`) and
   that OSL does not depend on RTL.
3. Run APP1/APP2/APP3 with full APP3 coverage (including >256 B, partial-failure
   clear, UNSUPPORTED clear, zero-length, NULL+bad, concurrency, real backend,
   no GEN fallback) without weakening failure injection.
4. Run UUID QA plus version/variant/structural/repeat checks.
5. Exercise ZIP encryption, DOCX/XLSX password protection, legacy DOC/XLS where
   fixtures exist, and XML W3C padding; classify tested vs build-only vs not
   tested.
6. Run focused SAL/RTL tests, then broader regression if practical.

This report does not modify production code and does not amend implementation
commits. No code defect was confirmed (nothing was exercised on FreeBSD to
confirm or refute one).

---

## Appendix: commits referenced (current history)
- `46b60c2648` — Commit 2 + fixes (secure API/backends, consumer migration,
  FreeBSD build-fix renames/declaration alignment).
- `c92b7e1934` — post Commit 2 audits (documentation).
- (Pre-reorganization, for reference: `1c1706dbd8` = audit commit; `bbdd6e18b5`,
  `64a1af6a85`, `cca7f63990` = the three implementation commits that were
  consolidated into `46b60c2648`.)

Untracked, not touched: `audit/ms-odrawxml-d5.7/`.
