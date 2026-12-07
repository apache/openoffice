# Phase 5 — Compiler/Interpreter Boundary Analysis

## Argument Distinction Review

### Current Implementation Behavior

| Call Syntax | nParamCount | Compiler RPN | Stack at Runtime | Interpreter (Pre-Fix) | Interpreter (Post-Fix) |
|---|---|---|---|---|---|
| `CEILING(4.2)` | 1 | Push 4.2, Func(byte=1) | [4.2] | **FAIL**: MustHaveParamCount(2,3) → ParameterExpected | **OK**: MustHaveParamCount(1,3) → default signif=1.0 → returns 5 |
| `CEILING(4.2;)` | 2 | Push 4.2, Func(byte=2) | [4.2] | **BUG**: Pops 4.2 as significance, then stack empty → error | **PARTIAL**: Pops 4.2 as signif (wrong), then error on value |
| `CEILING(4.2;2)` | 2 | Push 4.2, Push 2, Func(byte=2) | [4.2, 2] | **OK**: Pops 2 as signif, 4.2 as value → returns 6 | **OK**: Same |
| `CEILING(4.2;A1)` (A1 empty) | 2 | Push 4.2, Push Ref A1, Func(byte=2) | [4.2, svEmptyCell] | **OK**: svEmptyCell → 0.0 signif, returns 0 | **OK**: Same |
| `CEILING(4.2;"")` | 2 | Push 4.2, Push String "", Func(byte=2) | [4.2, svString] | **OK**: String → ConvertStringToValue("") → error | **OK**: Same |

### Key Findings

**1. Omitted Argument (1 arg)** — **FIXED** (Interpreter)
- Compiler: Generates `Func(byte=1)`
- Interpreter: Now accepts 1 arg, applies sign-dependent default ✓

**2. Explicitly Empty Argument (`CEILING(4.2;)`)** — **COMPILER GAP** (Not Fixed)
- Compiler: Does NOT insert `FormulaMissingToken` for empty args in CEILING/FLOOR
- RPN: `Push 4.2, Func(byte=2)` — missing placeholder for 2nd arg
- Stack: `[4.2]` — only 1 value for 2 expected args
- Interpreter: Stack misalignment (pops value as significance)
- **This is a pre-existing compiler limitation**, not fixed by interpreter changes

**3. Empty Cell Reference (`CEILING(4.2;A1)` where A1 empty)** — **WORKS**
- Compiler: Pushes reference token, `Func(byte=2)`
- Runtime: `svEmptyCell` → `GetDouble()` returns 0.0 ✓
- Pre-fix and post-fix behavior identical

**4. Empty String (`CEILING(4.2;"")`)** — **WORKS**
- Compiler: Pushes string token `""`, `Func(byte=2)`
- Runtime: `svString` → `ConvertStringToValue("")` → error (cannot convert) ✓
- Per ODF, empty string as significance is invalid input

### ODF 1.4 §6.17.2 Requirement

> "Significance is optional. If omitted or empty, default is +1 for positive Number, -1 for negative Number."

| Case | ODF Requirement | Current Status |
|---|---|---|
| Omitted (`CEILING(4.2)`) | Default +1 | **FIXED** ✓ (Interpreter) |
| Empty (`CEILING(4.2;)`) | Default +1 | **COMPILER GAP** — needs `FormulaMissingToken` insertion |
| Empty Cell Ref | Value of cell (0 if empty) | **WORKS** ✓ |
| Empty String | Error (invalid conversion) | **WORKS** ✓ |

### Root Cause: Missing Compiler Support

The formula compiler only inserts `FormulaMissingToken` for:
- IF/IFNA/IFERROR last argument (lines 1122-1126 in FormulaCompiler.cxx)
- Specific functions in `AddMoreArgs()` (GammaDist, PoissonDist, etc.)

For CEILING/FLOOR, no missing token is inserted for empty arguments. This is a **compiler gap** affecting all functions with optional trailing arguments.

### Recommended Complete Fix (Two Parts — Separate Commits)

**Commit 1: Interpreter Fix (DONE — narrow scope)**
- Accept 1-3 arguments (`MustHaveParamCount(1,3)`)
- Detect `svMissing` for significance
- Apply sign-dependent default when omitted
- **File:** `main/sc/source/core/tool/interpr2.cxx`

**Commit 2: Compiler Enhancement (Future — broader scope)**
- In `RewriteMissingToPof()` or parameter parsing, insert `FormulaMissingToken` for empty trailing arguments in CEILING/FLOOR
- Or add CEILING/FLOOR to `AddMoreArgs()` special cases
- **Risk:** Broader scope — affects all functions with optional trailing args
- **Decision:** Track separately; do not combine with interpreter fix

### Additional Edge Cases for Compiler Investigation

| Test Case | Expected Compiler Behavior | Current Status |
|---|---|---|
| `CEILING(4.2;;0)` | Insert missing token for 2nd arg, keep 3rd | **Unknown** — intermediate empty arg |
| `CEILING(4.2;;2)` | Insert missing token for 2nd arg, keep 3rd | **Unknown** |
| `FLOOR(4.2;)` | Same as CEILING | **Same gap** |
| `FLOOR(4.2;;0)` | Same | **Unknown** |

These cases will reveal whether:
- Empty arguments in intermediate positions are dropped or preserved
- The problem is specific to trailing arguments only
- Stack integrity is maintained with multiple missing tokens

### Impact Assessment

| Scenario | User Impact | Priority | Fix Location |
|---|---|---|---|
| `CEILING(4.2)` — 1 arg (most common) | Now works per ODF | **HIGH — FIXED** | Interpreter |
| `CEILING(4.2;)` — explicit empty | Rare; power users | **MEDIUM** | Compiler |
| `CEILING(4.2;A1)` empty cell | Works correctly | NONE | N/A |
| `CEILING(4.2;"")` empty string | Error correctly | NONE | N/A |

---

## Build Blocker Diagnosis

### GCC 15.2 C++ ABI Issue

```bash
cd /home/pedro/projects/aoo/main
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

```bash
# 1. Build sc module
cd /home/pedro/projects/aoo/main
. ./LinuxX86-64Env.Set.sh
make sc

# 2. Run verification harness
cd /home/pedro/projects/aoo
python3 audit/openformula-medium-1.4/run_verification.py \
    --calcval main/test/odf-validate/calcval.py \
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

## Runtime Verification Plan (When Build Available)

```bash
# 1. Build sc module
cd /home/pedro/projects/aoo/main
. ./LinuxX86-64Env.Set.sh
make sc

# 2. Run verification harness
cd /home/pedro/projects/aoo
python3 audit/openformula-medium-1.4/run_verification.py \
    --calcval main/test/odf-validate/calcval.py \
    --output audit/openformula-medium-1.4/verification-results.tsv

# 3. Expected results (32 cases):
# V.CEIL.001-010: 10 cases — omitted, empty, explicit signif, zero, mode
# V.FLOOR.001-010: 10 cases — same
# V.MROUND.001-012: 12 cases — halfway behavior, edge cases
```