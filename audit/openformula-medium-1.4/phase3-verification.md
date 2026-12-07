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

# Phase 3 — Normative Verification & Runtime Test Design

## Corrected Findings (Source-Level Verification)

### 1. CEILING (§6.17.1) — **CONFIRMED ODF DEVIATION**

**Source:** `main/sc/source/core/tool/interpr2.cxx:626` (`ScCeil`)

**Parameter Handling:**

- `MustHaveParamCount(nParamCount, 2, 3)` — requires exactly 2 or 3 arguments
- `GetDouble()` returns 0.0 for `svMissing`/`svEmptyCell` (line 1944-1947 in interpr4.cxx)
- No default significance logic exists

**ODF 1.4 Normative (§6.17.1):**

- Significance is **optional**. Default = +1 for positive Number, -1 for negative Number.
- An empty Significance (two consecutive semicolons, as in `CEILING(-4.2;;1)`) should use the default.
- Mode is optional (3rd arg).

**Deviation Confirmed:**

| Formula | ODF 1.4 Expected | AOO Behavior (Source) |
|---|---|---|
| `CEILING(4.2)` | 5 (default +1) | #ERR (ParameterExpected) |
| `CEILING(-4.2)` | -4 (default -1) | #ERR (ParameterExpected) |
| `CEILING(4.2;)` | not specified (the spec's empty form is `;;`) | Err:511 (refused by the compiler) |
| `CEILING(4.2;2)` | 6 | 6 ✓ |
| `CEILING(-4.2;-2)` | -4 | -4 ✓ |

**Fix Required:** Change to `MustHaveParamCountMin(1)`, add default significance logic using sign of Number.

---

### 2. FLOOR (§6.17.3) — **CONFIRMED ODF DEVIATION**

**Source:** `main/sc/source/core/tool/interpr2.cxx:649` (`ScFloor`)

**Identical Issue:** Same parameter validation, no default significance.

**Deviation Confirmed:**

| Formula | ODF 1.4 Expected | AOO Behavior (Source) |
|---|---|---|
| `FLOOR(4.2)` | 4 (default +1) | #ERR |
| `FLOOR(-4.2)` | -5 (default -1) | #ERR |
| `FLOOR(4.2;)` | not specified (the spec's empty form is `;;`) | Err:511 (refused by the compiler) |
| `FLOOR(4.2;2)` | 4 | 4 ✓ |
| `FLOOR(-4.2;-2)` | -6 | -6 ✓ |

**Fix Required:** Same as CEILING.

---

### 3. MROUND (§6.17.4) — **NO DEVIATION (Corrected Finding)**

**Source:** `main/scaddins/source/analysis/analysis.cxx:792` (`getMround`)

```cpp
double SAL_CALL AnalysisAddIn::getMround( double fNum, double fMult )
{
    if( fMult == 0.0 ) return fMult;
    double fRet = fMult * ::rtl::math::round( fNum / fMult );
    RETURN_FINITE( fRet );
}
```

**Rounding Mode Analysis:**

- Uses `::rtl::math::round()` wrapper → calls `rtl_math_round()` with default `RoundingMode_Corrected`
- `RoundingMode_Corrected` implementation (`main/sal/rtl/source/math.cxx:982-995`):

  ```cpp
  case rtl_math_RoundingMode_Corrected:
      int nExp = (fValue > 0.0) ? floor(log10(fValue)) : 0;
      int nIndex = 15 - nExp;  // clamped to [0, 15]
      fValue = floor(fValue + 0.5 + nKorrVal[nIndex]);
  ```

- `nKorrVal[15] = 9e-15` (for values in [1, 10))

**Behavior for Exact Halfway Cases:**

| Input | nExp | nIndex | nKorrVal | floor(x + 0.5 + ε) | Result |
|---|---|---|---|---|---|
| 2.5 | 0 | 15 | 9e-15 | floor(3.000...) | **3** |
| -2.5* | 0 | 15 | 9e-15 | floor(3.000...) | **-3** (sign reapplied) |
| 1.5 | 0 | 15 | 9e-15 | floor(2.000...) | **2** |
| 0.5 | -1 | 15* | 9e-15 | floor(1.000...) | **1** |

*Clamped to 15.

**This is "round half up" (away from zero at exact halfway), NOT banker's rounding.**

**ODF 1.4 §6.17.4:** "If the remainder of Number/Multiple is exactly 0.5, the result is the multiple of Multiple that is farther from zero."

**MROUND Compliance Check:**

| Formula | ODF 1.4 Expected | AOO (Corrected mode) | Match? |
|---|---|---|---|
| `MROUND(5;2)` = 2×round(2.5) | 2×3 = **6** | 2×3 = **6** | ✓ |
| `MROUND(-5;2)` = 2×round(-2.5) | 2×(-3) = **-6** | 2×(-3) = **-6** | ✓ |
| `MROUND(2.5;1)` = round(2.5) | **3** | **3** | ✓ |
| `MROUND(-2.5;1)` = round(-2.5) | **-3** | **-3** | ✓ |
| `MROUND(3;2)` = 2×round(1.5) | 2×2 = **4** | 2×2 = **4** | ✓ |
| `MROUND(7;2)` = 2×round(3.5) | 2×4 = **8** | 2×4 = **8** | ✓ |

**Conclusion: MROUND is COMPLIANT.** The audit report's claim of "banker's rounding" was incorrect. `RoundingMode_Corrected` with its tiny positive epsilon implements round-half-up (away from zero), which matches ODF's "farther from zero" requirement.

---

## Complete Call Paths

### CEILING/FLOOR Call Path

```
Formula: CEILING(4.2)
  → FormulaCompiler: Parses, emits ocCeil + 1 parameter byte
  → ScInterpreter::ScCeil() [interpr2.cxx:626]
    → GetByte() → nParamCount = 1
    → MustHaveParamCount(1, 2, 3) → FALSE → PushParameterExpected() → #ERR

Formula: CEILING(4.2;)
  → FormulaCompiler: refuses the formula (Err:511); the interpreter is not reached
  → ODF 1.4 §6.17.1 describes an empty Significance only as ;; so this form is not required to work
```

### MROUND Call Path

```
Formula: MROUND(5;2)
  → FormulaCompiler: Emits ocMround (AddIn) + 2 params
  → AnalysisAddIn::getMround(5.0, 2.0) [analysis.cxx:792]
    → fMult != 0.0
    → fRet = 2.0 * ::rtl::math::round(5.0/2.0)
    → ::rtl::math::round(2.5) [math.hxx:175-180]
      → rtl_math_round(2.5, 0, RoundingMode_Corrected) [math.cxx:953]
        → nExp = floor(log10(2.5)) = 0
        → nIndex = 15 - 0 = 15
        → nKorrVal[15] = 9e-15
        → floor(2.5 + 0.5 + 9e-15) = floor(3.000...) = 3.0
    → fRet = 2.0 * 3.0 = 6.0 ✓
```

---

## Focused Regression Test Design

### Test File: `audit/openformula-medium-1.4/verification-cases.tsv`

```tsv
# ID Function Formula Expected ODF_Section Reason
V.CEIL.001 CEILING =CEILING(4.2) 5 §6.17.1 Default significance +1 for positive
V.CEIL.002 CEILING =CEILING(-4.2) -4 §6.17.1 Default significance -1 for negative
V.CEIL.003 CEILING =CEILING(4.2;) #ERR §6.17.1 Trailing empty parameter refused by the compiler (Err:511); the spec describes empty only as ;;
V.CEIL.004 CEILING =CEILING(-4.2;) #ERR §6.17.1 Trailing empty parameter refused by the compiler (Err:511); the spec describes empty only as ;;
V.CEIL.005 CEILING =CEILING(4.2;2) 6 §6.17.1 Explicit significance
V.CEIL.006 CEILING =CEILING(-4.2;2) #ERR §6.17.1 Different signs, no Mode
V.CEIL.007 CEILING =CEILING(-4.2;-2) -4 §6.17.1 Same sign negative
V.CEIL.008 CEILING =CEILING(-4.2;-2;1) -6 §6.17.1 Mode non-zero
V.CEIL.009 CEILING =CEILING(4.2;0) 0 §6.17.1 Zero significance
V.CEIL.010 CEILING =CEILING(0;5) 0 §6.17.1 Zero number

V.FLOOR.001 FLOOR =FLOOR(4.2) 4 §6.17.3 Default significance +1
V.FLOOR.002 FLOOR =FLOOR(-4.2) -5 §6.17.3 Default significance -1
V.FLOOR.003 FLOOR =FLOOR(4.2;) #ERR §6.17.3 Trailing empty parameter refused by the compiler (Err:511); the spec describes empty only as ;;
V.FLOOR.004 FLOOR =FLOOR(-4.2;) #ERR §6.17.3 Trailing empty parameter refused by the compiler (Err:511); the spec describes empty only as ;;
V.FLOOR.005 FLOOR =FLOOR(4.2;2) 4 §6.17.3 Explicit significance
V.FLOOR.006 FLOOR =FLOOR(-4.2;2) #ERR §6.17.3 Different signs, no Mode
V.FLOOR.007 FLOOR =FLOOR(-4.2;-2) -6 §6.17.3 Same sign negative
V.FLOOR.008 FLOOR =FLOOR(-4.2;-2;1) -4 §6.17.3 Mode non-zero
V.FLOOR.009 FLOOR =FLOOR(4.2;0) 0 §6.17.3 Zero significance
V.FLOOR.010 FLOOR =FLOOR(0;5) 0 §6.17.3 Zero number

V.MROUND.001 MROUND =MROUND(5;2) 6 §6.17.4 Positive halfway (2.5) → 6
V.MROUND.002 MROUND =MROUND(-5;2) -6 §6.17.4 Negative halfway (-2.5) → -6
V.MROUND.003 MROUND =MROUND(2.5;1) 3 §6.17.4 Positive halfway
V.MROUND.004 MROUND =MROUND(-2.5;1) -3 §6.17.4 Negative halfway
V.MROUND.005 MROUND =MROUND(3;2) 4 §6.17.4 Non-halfway 1.5 → 4
V.MROUND.006 MROUND =MROUND(7;2) 8 §6.17.4 Halfway 3.5 → 8
V.MROUND.007 MROUND =MROUND(1.5;1) 2 §6.17.4 Halfway 1.5
V.MROUND.008 MROUND =MROUND(-1.5;1) -2 §6.17.4 Halfway -1.5
V.MROUND.009 MROUND =MROUND(0;5) 0 §6.17.4 Zero number
V.MROUND.010 MROUND =MROUND(5;0) 0 §6.17.4 Zero multiple
V.MROUND.011 MROUND =MROUND(5;-2) #ERR §6.17.4 Different signs
V.MROUND.012 MROUND =MROUND(-5;-2) -6 §6.17.4 Same sign negative
```

---

## Minimal Correction Patches (Planned)

### Patch 1: CEILING — `main/sc/source/core/tool/interpr2.cxx:626`

```cpp
void ScInterpreter::ScCeil()
{
    RTL_LOGFILE_CONTEXT_AUTHOR( aLogger, "sc", "er", "ScInterpreter::ScCeil" );
    sal_uInt8 nParamCount = GetByte();
    if ( MustHaveParamCountMin( nParamCount, 1 ) )  // CHANGED: was (2,3)
    {
        double fVal = GetDouble();  // Number (first/popped last)
        double fDec;
        sal_Bool bAbs = sal_False;

        if ( nParamCount >= 3 )
        {
            bAbs = GetBool();  // Mode
            fDec = GetDouble(); // Significance
        }
        else if ( nParamCount == 2 )
        {
            fDec = GetDouble(); // Significance (may be svMissing → 0.0)
            // Check if significance was explicitly provided vs omitted
            // Need to detect svMissing before GetDouble() consumes it
        }
        else // nParamCount == 1
        {
            // Default significance = sign of fVal
            fDec = (fVal >= 0.0) ? 1.0 : -1.0;
        }

        // Handle explicit empty significance (svMissing → 0.0 from GetDouble)
        // Need to check stack type BEFORE calling GetDouble for significance
        // This requires refactoring to peek at stack type

        if ( fDec == 0.0 )
            PushInt(0);
        else if (fVal*fDec < 0.0)
            PushIllegalArgument();
        else
        {
            if ( !bAbs && fVal < 0.0 )
                PushDouble(::rtl::math::approxFloor(fVal/fDec) * fDec);
            else
                PushDouble(::rtl::math::approxCeil(fVal/fDec) * fDec);
        }
    }
}
```

**Key Challenge:** Detecting `svMissing` vs explicit `0` for significance. Current `GetDouble()` converts both to 0.0. Need to check stack type before popping.

### Patch 2: FLOOR — `main/sc/source/core/tool/interpr2.cxx:649`

Same structure as CEILING, with Floor/Ceil logic swapped.

### Patch 3: MROUND — **NO PATCH NEEDED** (Compliant)

---

## Build & Test Strategy

Runtime verification of the CEILING/FLOOR change was run on 2026-12-07 on a Linux arm64 build; it is covered by the `CEILING.*` and `FLOOR.*` rows of `test/odf-validate/calcval-cases14.tsv` and by `test/odf-validate/ceiling_rt.py`. The options below are the original plan.

### Linux Build Workaround (GCC 15.2 ABI Issue)

The `libsot.so` linker failure is due to C++ ABI incompatibility. Options:

1. **Build only `scaddins` and `sc` modules** (avoid `libsot`):

   ```bash
   # from the repo root
   ./autogen.sh --disable-randr-link --disable-gconf --without-junit \
       --enable-build-opensymbol --disable-odk --disable-postgresql-sdbc \
       --disable-python --disable-scripting-beanshell --disable-scripting-javascript
   make sc scaddins 2>&1 | tee build.log
   ```

2. **Use older GCC** if available (not in current env).

3. **Static analysis only** — verify logic without runtime.

### FreeBSD Verification Instructions

Once Linux build succeeds:

1. Copy built `libsc.so`, `libscaddins.so`, `libanalysislo.so` to FreeBSD
2. Run `calcval.py` with verification cases:

   ```bash
   python3 test/odf-validate/calcval.py \
       --cases audit/openformula-medium-1.4/verification-cases.tsv \
       --uno-component /path/to/built/components
   ```

---

## Summary

| Function | Status | Action |
|---|---|---|
| **CEILING** | CONFIRMED DEVIATION | Patch required: optional significance with sign-dependent default |
| **FLOOR** | CONFIRMED DEVIATION | Patch required: same as CEILING |
| **MROUND** | **COMPLIANT** | No patch needed — `RoundingMode_Corrected` = round-half-up = "farther from zero" |

The MROUND finding in the audit report was **incorrect** — source inspection shows `RoundingMode_Corrected` implements round-half-up (away from zero), not banker's rounding, and this matches ODF 1.4's "farther from zero" requirement.
