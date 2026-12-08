<!--
 Licensed to the Apache Software Foundation (ASF) under one
 or more contributor license agreements.  See the NOTICE file
 distributed with this work for additional information
 regarding copyright ownership.  The ASF licenses this file
 to you under the Apache License, Version 2.0 (the
 "License"); you may not use this file except in compliance
 with the License.  You may obtain a copy of the License at

   http://www.apache.org/licenses/LICENSE-2.0

 Unless required by applicable law or agreed to in writing,
 software distributed under the License is distributed on an
 "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY
 KIND, either express or implied.  See the License for the
 specific language governing permissions and limitations
 under the License.
-->

# Phase 5 — Compiler/Interpreter Boundary Analysis

## Argument Distinction Review

### Current Implementation Behavior

| Call Syntax | nParamCount | Compiler RPN | Stack at Runtime | Interpreter (Pre-Fix) | Interpreter (Post-Fix) |
|---|---|---|---|---|---|
| `CEILING(4.2)` | 1 | Push 4.2, Func(byte=1) | [4.2] | **FAIL**: MustHaveParamCount(2,3) → ParameterExpected | **OK**: MustHaveParamCount(1,3) → default signif=1.0 → returns 5 |
| `CEILING(4.2;)` | - | Refused by the compiler (Err:511); no RPN generated | - | not reached | not reached |
| `CEILING(4.2;2)` | 2 | Push 4.2, Push 2, Func(byte=2) | [4.2, 2] | **OK**: Pops 2 as signif, 4.2 as value → returns 6 | **OK**: Same |
| `CEILING(4.2;A1)` (A1 empty) | 2 | Push 4.2, Push Ref A1, Func(byte=2) | [4.2, svEmptyCell] | **OK**: svEmptyCell → 0.0 signif, returns 0 | **OK**: Same |
| `CEILING(4.2;"")` | 2 | Push 4.2, Push String "", Func(byte=2) | [4.2, svString] | **OK**: String → ConvertStringToValue("") → error | **OK**: Same |

### Key Findings

**1. Omitted Argument (1 arg)** — **FIXED** (Interpreter)

- Compiler: Generates `Func(byte=1)`
- Interpreter: Now accepts 1 arg, applies sign-dependent default ✓

**2. Trailing Empty Argument (`CEILING(4.2;)`)** — **REFUSED BY THE COMPILER** (not a gap)

- Compiler: refuses the formula with Err:511
- ODF 1.4 §6.17.1 describes an empty Significance only as two consecutive semicolons (`;;`), as in `CEILING(-4.2;;1)`; the compiler already inserts a missing-argument token for `;;`
- The spec does not require the trailing form to work, so this is not a compiler gap for CEILING/FLOOR

**3. Empty Cell Reference (`CEILING(4.2;A1)` where A1 empty)** — **WORKS**

- Compiler: Pushes reference token, `Func(byte=2)`
- Runtime: `svEmptyCell` → `GetDouble()` returns 0.0 ✓
- Pre-fix and post-fix behavior identical

**4. Empty String (`CEILING(4.2;"")`)** — **WORKS**

- Compiler: Pushes string token `""`, `Func(byte=2)`
- Runtime: `svString` → `ConvertStringToValue("")` → error (cannot convert) ✓
- Per ODF, empty string as significance is invalid input

### ODF 1.4 §6.17.1 Requirement

> "If Significance is omitted or an empty parameter (two consecutive ;; semicolons) it is assumed to be -1 if N is negative and +1 if N is non-negative"

| Case | ODF Requirement | Current Status |
|---|---|---|
| Omitted (`CEILING(4.2)`) | Default +1 | **FIXED** ✓ (Interpreter) |
| Empty (`;;`, as in `CEILING(-4.2;;1)`) | Default -1 for negative N, +1 otherwise | **WORKS** ✓ (Interpreter; the compiler already inserts the missing-argument token) |
| Trailing empty (`CEILING(4.2;)`) | Not specified | Err:511 (refused by the compiler) |
| Empty Cell Ref | Value of cell (0 if empty) | **WORKS** ✓ |
| Empty String | Error (invalid conversion) | **WORKS** ✓ |

### Compiler Behavior for Empty Arguments

The compiler inserts a missing-argument token for an empty parameter between two semicolons (`;;`) and refuses a trailing empty parameter (`CEILING(4.2;)`, `FLOOR(-4.2;)`) with Err:511. The spec does not require the trailing form to work, so no compiler change is needed for CEILING/FLOOR.

### Fix (Interpreter Only)

#### Commit 1: Interpreter Fix (DONE)

- Accept 1-3 arguments (`MustHaveParamCount(1,3)`)
- Detect `svMissing` for significance
- Apply sign-dependent default when Significance is omitted or empty (`;;`)
- **File:** `main/sc/source/core/tool/interpr2.cxx`

#### Commit 2: Compiler Enhancement (not needed)

No compiler change is needed for CEILING/FLOOR (see above).

### Empty Argument Edge Cases (run on 2026-12-07)

| Test Case | Result |
|---|---|
| `CEILING(-4.2;;1)` | -5 |
| `CEILING(-4.2;;0)` | -4 |
| `CEILING(4.2;;1)` | 5 |
| `FLOOR(-4.2;;1)` | -4 |
| `FLOOR(-4.2;;0)` | -5 |
| `CEILING(4.2;)`, `FLOOR(-4.2;)` | Err:511 (refused by the compiler) |

### Impact Assessment

| Scenario | User Impact | Priority | Fix Location |
|---|---|---|---|
| `CEILING(4.2)` — 1 arg (most common) | Now works per ODF | **HIGH — FIXED** | Interpreter |
| `CEILING(-4.2;;1)` — empty Significance | Works per ODF | NONE | N/A |
| `CEILING(4.2;)` — trailing empty | Refused with Err:511; not required by the spec | NONE | N/A |
| `CEILING(4.2;A1)` empty cell | Works correctly | NONE | N/A |
| `CEILING(4.2;"")` empty string | Error correctly | NONE | N/A |

---

## Build Blocker Diagnosis

### GCC 15.2 C++ ABI Issue

Runtime verification of the CEILING/FLOOR change was run on 2026-12-07 on a Linux arm64 build; it is covered by the `CEILING.*` and `FLOOR.*` rows of `test/odf-validate/calcval-cases14.tsv` and by `test/odf-validate/ceiling_rt.py`. The notes below are the original diagnosis.

```bash
cd main  # run from the repo root
. ./LinuxX86-64Env.Set.sh
make sc 2>&1 | grep -i "error\|undefined" | head -20
```

**Expected failure:** `libsot.so` linkage — C++ ABI incompatibility between GCC 15.2 and AOO 510-era C++ standard library expectations.

**Diagnosis approach:**

1. Check if failure exists at baseline commit `6a2f742073`
2. Identify missing symbol(s) with `nm -D libsot.so | grep <symbol>`
3. Check GCC 15.2 `_GLIBCXX_ASSERTIONS` / `_GLIBCXX_DEBUG` defaults
4. Consider `-D_GLIBCXX_ASSERTIONS=0` or `-fabi-version=` flags

**Do NOT:** Modify unrelated C++ code to work around ABI issue.

---

## Runtime Verification Plan (When Build Available)

Run on 2026-12-07 on a Linux arm64 build for CEILING/FLOOR; see `CEILING.*` and `FLOOR.*` in `test/odf-validate/calcval-cases14.tsv` and `test/odf-validate/ceiling_rt.py`.

```bash
# 1. Build sc module
cd main  # run from the repo root
. ./LinuxX86-64Env.Set.sh
make sc

# 2. Run verification harness
cd ..
python3 audit/openformula-medium-1.4/run_verification.py \
    --calcval test/odf-validate/calcval.py \
    --output audit/openformula-medium-1.4/verification-results.tsv

# 3. Expected results (32 cases):
# V.CEIL.001-010: 10 cases — omitted, empty, explicit signif, zero, mode
# V.FLOOR.001-010: 10 cases — same
# V.MROUND.001-012: 12 cases — halfway behavior, edge cases
```

**Expected failure:** `libsot.so` linkage — C++ ABI incompatibility between GCC 15.2 and AOO 510-era C++ standard library expectations.

**Diagnosis approach:**

1. Check if failure exists at baseline commit `6a2f742073`
2. Identify missing symbol(s) with `nm -D libsot.so | grep <symbol>`
3. Check GCC 15.2 `_GLIBCXX_ASSERTIONS` / `_GLIBCXX_DEBUG` defaults
4. Consider `-D_GLIBCXX_ASSERTIONS=0` or `-fabi-version=` flags

**Do NOT:** Modify unrelated C++ code to work around ABI issue.

---

## Runtime Verification Plan (When Build Available), repeated

Run on 2026-12-07 on a Linux arm64 build for CEILING/FLOOR; see `CEILING.*` and `FLOOR.*` in `test/odf-validate/calcval-cases14.tsv` and `test/odf-validate/ceiling_rt.py`.

```bash
# 1. Build sc module
cd main  # run from the repo root
. ./LinuxX86-64Env.Set.sh
make sc

# 2. Run verification harness
cd ..
python3 audit/openformula-medium-1.4/run_verification.py \
    --calcval test/odf-validate/calcval.py \
    --output audit/openformula-medium-1.4/verification-results.tsv

# 3. Expected results (32 cases):
# V.CEIL.001-010: 10 cases — omitted, empty, explicit signif, zero, mode
# V.FLOOR.001-010: 10 cases — same
# V.MROUND.001-012: 12 cases — halfway behavior, edge cases
```
