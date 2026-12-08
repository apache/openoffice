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

# Medium Group Semantic Audit — Initial Findings (Phase 2)

## A. CEILING (§6.17.1)

### A.1 Normative Requirement (ODF 1.4 §6.17.1)

#### CEILING(Number; Significance; Mode)

- Rounds Number up to the nearest multiple of Significance.
- **Significance is optional.** If Significance is omitted or an empty parameter (two consecutive `;;` semicolons) it is assumed to be -1 if N is negative and +1 if N is non-negative (i.e., default Significance has the same sign as Number).
- **Mode is optional.** If given and non-zero, affects negative Number with negative Significance.
- If Significance = 0, result is 0.
- If Number and Significance have different signs and Mode is not given or zero, return Error.

### A.2 AOO Implementation Location

- `ScCeil()` — `main/sc/source/core/tool/interpr2.cxx:626`
- Dispatch: `interpr4.cxx:3567` (ocCeil → ScCeil)
- Declaration: `main/sc/source/core/inc/interpre.hxx` (ScCeil)
- Resource: `main/sc/source/ui/src/scfuncs.src:4297` (SC_OPCODE_CEIL)
- Parameter class: `MustHaveParamCount(nParamCount, 2, 3)` — requires 2 or 3 parameters

### A.3 Execution Path — ScCeil

```
nParamCount = GetByte()           // 2 or 3
bAbs = (nParamCount == 3) ? GetBool() : sal_False
fDec = GetDouble()                // Significance
fVal = GetDouble()                // Number

if (fDec == 0.0) → PushInt(0)
else if (fVal * fDec < 0.0) → PushIllegalArgument()  // different signs
else
    if (!bAbs && fVal < 0.0)
        PushDouble(approxFloor(fVal/fDec) * fDec)
    else
        PushDouble(approxCeil(fVal/fDec) * fDec)
```

### A.4 Current Behavior vs ODF 1.4

| Scenario | ODF 1.4 Normative | AOO Behavior | Match? |
|---|---|---|---|
| `CEILING(4.2)` | Significance defaults to +1 → 5 | **Requires 2 args** — error if only 1 arg | **DEVIATION** |
| `CEILING(4.2;)` | Not specified (the spec describes an empty Significance only as `;;`) | Err:511, refused by the compiler | Not a deviation |
| `CEILING(-4.2)` | Significance defaults to -1 → -4 | **Requires 2 args** — error | **DEVIATION** |
| `CEILING(4.2; 0)` | Significance 0 → 0 | Returns 0 | Yes |
| `CEILING(-4.2; 2)` | Different signs, no Mode → Error | PushIllegalArgument | Yes |
| `CEILING(-4.2; -2)` | Same sign → -4 | `!bAbs && fVal<0` → approxFloor(-4.2/-2)=approxFloor(2.1)=2 → 2*-2=-4 | Yes |
| `CEILING(-4.2; -2; 1)` | Mode non-zero → -6 | `bAbs=true` → approxCeil(2.1)=3 → 3*-2=-6 | Yes |
| `CEILING(4.2; 2)` | Same sign → 6 | approxCeil(2.1)=3 → 6 | Yes |
| `CEILING(4.2; -2)` | Different signs → Error | PushIllegalArgument | Yes |

### A.5 Conformance Classification

**CONFIRMED ODF DEVIATION** — AOO requires Significance parameter (2 or 3 args), but ODF 1.4 makes it optional with a sign-dependent default. Missing:

- Omitted significance handling
- Empty significance (`;;`, as in `CEILING(-4.2;;1)`) handling
- Default significance = sign(Number) ? 1 : -1

### A.6 Minimal Reproducible Formula

```
CEILING(4.2)          → ODF: 5, AOO: #ERR (missing parameter)
CEILING(-4.2)         → ODF: -4, AOO: #ERR (missing parameter)
```

### A.7 Implementation Fix Required

In `ScCeil()`:

1. Change `MustHaveParamCount(nParamCount, 2, 3)` to `MustHaveParamCountMin(nParamCount, 1)` (1 to 3 args)
2. Handle nParamCount == 1: default significance = (fVal >= 0) ? 1.0 : -1.0
3. Handle nParamCount >= 2 with empty significance (svMissing): same default
4. Keep existing logic for 2/3 args with explicit significance

---

## B. FLOOR (§6.17.3)

### B.1 Normative Requirement (ODF 1.4 §6.17.3)

#### FLOOR(Number; Significance; Mode)

- Rounds Number down to the nearest multiple of Significance.
- **Significance is optional.** If omitted or empty (`;;`), default is +1 for non-negative Number, -1 for negative Number.
- **Mode is optional.** If given and non-zero, affects negative Number with negative Significance.
- If Significance = 0, result is 0.
- If Number and Significance have different signs and Mode is not given or zero, return Error.

### B.2 AOO Implementation Location

- `ScFloor()` — `main/sc/source/core/tool/interpr2.cxx:649`
- Dispatch: `interpr4.cxx:3568` (ocFloor → ScFloor)
- Declaration: `main/sc/source/core/inc/interpre.hxx` (ScFloor)
- Resource: `main/sc/source/ui/src/scfuncs.src:4337` (SC_OPCODE_FLOOR)
- Parameter class: `MustHaveParamCount(nParamCount, 2, 3)` — requires 2 or 3 parameters

### B.3 Execution Path — ScFloor

```
nParamCount = GetByte()           // 2 or 3
bAbs = (nParamCount == 3) ? GetBool() : sal_False
fDec = GetDouble()                // Significance
fVal = GetDouble()                // Number

if (fDec == 0.0) → PushInt(0)
else if (fVal * fDec < 0.0) → PushIllegalArgument()
else
    if (!bAbs && fVal < 0.0)
        PushDouble(approxCeil(fVal/fDec) * fDec)
    else
        PushDouble(approxFloor(fVal/fDec) * fDec)
```

### B.4 Current Behavior vs ODF 1.4

| Scenario | ODF 1.4 Normative | AOO Behavior | Match? |
|---|---|---|---|
| `FLOOR(4.2)` | Significance defaults to +1 → 4 | **Requires 2 args** — error | **DEVIATION** |
| `FLOOR(4.2;)` | Not specified (the spec describes an empty Significance only as `;;`) | Err:511, refused by the compiler | Not a deviation |
| `FLOOR(-4.2)` | Significance defaults to -1 → -5 | **Requires 2 args** — error | **DEVIATION** |
| `FLOOR(4.2; 0)` | Significance 0 → 0 | Returns 0 | Yes |
| `FLOOR(-4.2; 2)` | Different signs, no Mode → Error | PushIllegalArgument | Yes |
| `FLOOR(-4.2; -2)` | Same sign → -6 | `!bAbs && fVal<0` → approxCeil(2.1)=3 → 3*-2=-6 | Yes |
| `FLOOR(-4.2; -2; 1)` | Mode non-zero → -4 | `bAbs=true` → approxFloor(2.1)=2 → 2*-2=-4 | Yes |
| `FLOOR(4.2; 2)` | Same sign → 4 | approxFloor(2.1)=2 → 4 | Yes |
| `FLOOR(4.2; -2)` | Different signs → Error | PushIllegalArgument | Yes |

### B.5 Conformance Classification

**CONFIRMED ODF DEVIATION** — Same as CEILING: AOO requires Significance parameter, but ODF 1.4 makes it optional with sign-dependent default.

### B.6 Minimal Reproducible Formula

```
FLOOR(4.2)          → ODF: 4, AOO: #ERR
FLOOR(-4.2)         → ODF: -5, AOO: #ERR
```

### B.7 Implementation Fix Required

In `ScFloor()`:

1. Change `MustHaveParamCount(nParamCount, 2, 3)` to `MustHaveParamCountMin(nParamCount, 1)`
2. Handle nParamCount == 1: default significance = (fVal >= 0) ? 1.0 : -1.0
3. Handle nParamCount >= 2 with empty significance (svMissing): same default
4. Keep existing logic for 2/3 args with explicit significance

---

## C. MROUND (§6.17.4) — **COMPLIANT (Corrected Finding)**

### C.1 Normative Requirement (ODF 1.4 §6.17.4)

#### MROUND(Number; Multiple)

- Rounds Number to the nearest multiple of Multiple.
- **Tie-breaking rule:** "If the remainder of Number/Multiple is exactly 0.5, the result is the multiple of Multiple that is farther from zero."
  - `MROUND(5; 2)` → 6 (5/2 = 2.5, remainder 0.5, farther from zero = 3*2 = 6)
  - `MROUND(-5; 2)` → -6 (-5/2 = -2.5, remainder -0.5, farther from zero = -3*2 = -6)
- If Multiple = 0, result is 0.
- If Number and Multiple have different signs, return Error.

### C.2 AOO Implementation Location

- `getMround()` — `main/scaddins/source/analysis/analysis.cxx:792`
- UNO entry point: `com.sun.star.sheet.addin.Analysis.getMround`
- Registration: `analysishelper.cxx:60` (FUNCDATA Mround)
- IDL: `analysisadd.idl:120`
- Help ID: `HID_AAI_FUNC_MROUND` (sc/inc/helpids.h:339)

### C.3 Execution Path — getMround

```
getMround(fNum, fMult):
    if (fMult == 0.0) return 0.0
    fRet = fMult * ::rtl::math::round(fNum / fMult)
    RETURN_FINITE(fRet)
```

`::rtl::math::round()` default mode: `rtl_math_RoundingMode_Corrected`

### C.4 Rounding Mode Analysis — `RoundingMode_Corrected`

**Source:** `main/sal/rtl/source/math.cxx:982-995`

```cpp
case rtl_math_RoundingMode_Corrected:
    int nExp = (fValue > 0.0) ? floor(log10(fValue)) : 0;
    int nIndex = 15 - nExp;  // clamped to [0, 15]
    fValue = floor(fValue + 0.5 + nKorrVal[nIndex]);
```

`nKorrVal[15] = 9e-15` (for values in [1, 10))

**Behavior for Exact Halfway Cases:**

| Input | nExp | nIndex | nKorrVal | floor(x + 0.5 + ε) | Result |
|---|---|---|---|---|---|
| 2.5 | 0 | 15 | 9e-15 | floor(3.000...) | **3** |
| -2.5* | 0 | 15 | 9e-15 | floor(3.000...) | **-3** (sign reapplied) |
| 1.5 | 0 | 15 | 9e-15 | floor(2.000...) | **2** |
| 0.5 | -1 | 15* | 9e-15 | floor(1.000...) | **1** |

*Clamped to 15.

**This is "round half up" (away from zero at exact halfway), NOT banker's rounding.**

### C.5 MROUND Compliance Check

| Formula | ODF 1.4 Expected | AOO (Corrected mode) | Match? |
|---|---|---|---|
| `MROUND(5; 2)` = 2×round(2.5) | 2×3 = **6** | 2×3 = **6** | ✓ |
| `MROUND(-5; 2)` = 2×round(-2.5) | 2×(-3) = **-6** | 2×(-3) = **-6** | ✓ |
| `MROUND(2.5; 1)` = round(2.5) | **3** | **3** | ✓ |
| `MROUND(-2.5; 1)` = round(-2.5) | **-3** | **-3** | ✓ |
| `MROUND(3; 2)` = 2×round(1.5) | 2×2 = **4** | 2×2 = **4** | ✓ |
| `MROUND(7; 2)` = 2×round(3.5) | 2×4 = **8** | 2×4 = **8** | ✓ |

**Conclusion: MROUND is COMPLIANT.** The audit report's claim of "banker's rounding" was incorrect. `RoundingMode_Corrected` with its tiny positive epsilon implements round-half-up (away from zero), which matches ODF's "farther from zero" requirement.

---

## Summary of Phase 2/3 Findings

| Function | Classification | Key Deviation |
|---|---|---|
| CEILING | **CONFIRMED ODF DEVIATION** | Significance parameter required (ODF: optional, default=sign(Number)) |
| FLOOR | **CONFIRMED ODF DEVIATION** | Significance parameter required (ODF: optional, default=sign(Number)) |
| MROUND | **COMPLIANT** | No deviation — Corrected mode = round-half-up = "farther from zero" |

Two confirmed deviations (CEILING, FLOOR), one corrected finding (MROUND).
