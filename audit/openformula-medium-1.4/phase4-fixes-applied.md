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

# Phase 4 — Fixes Applied (Source-Level)

## Changes Made

### CEILING (§6.17.1) — `main/sc/source/core/tool/interpr2.cxx:626`

**Before:** Required 2-3 arguments (`MustHaveParamCount(2, 3)`). No default significance handling.

**After:** Accepts 1-3 arguments (`MustHaveParamCount(1, 3)`). Implements ODF 1.4 default significance:

- 1 arg: `CEILING(Number)` → default significance = `Number >= 0 ? +1 : -1`
- 2 args: `CEILING(Number; Significance)` — if Significance is `svMissing` (omitted/empty), use default; if explicit (including 0), use that value
- 3 args: `CEILING(Number; Significance; Mode)` — same Significance handling, Mode affects negative Number with negative Significance
- 4+ args: Rejected (upper bound of 3 preserved)

**Key Logic:**

```cpp
if ( nParamCount >= 2 )
{
    if ( GetRawStackType() == svMissing )  // check BEFORE popping
    {
        Pop();  // consume missing parameter
    }
    else
    {
        fDec = GetDouble();  // explicit significance
        bHasExplicitSignificance = true;
    }
}
fVal = GetDouble();
if ( !bHasExplicitSignificance )
    fDec = ( fVal >= 0.0 ) ? 1.0 : -1.0;  // ODF default
```

### FLOOR (§6.17.3) — `main/sc/source/core/tool/interpr2.cxx:676`

**Identical fix** with Floor/Ceil logic swapped per function semantics. Upper bound of 3 arguments preserved.

## Behavior Matrix (Post-Fix)

| Formula | ODF 1.4 Expected | AOO (Post-Fix) |
|---|---|---|
| `CEILING(4.2)` | 5 | 5 ✓ |
| `CEILING(-4.2)` | -4 | -4 ✓ |
| `CEILING(-4.2;;1)` | -5 | -5 ✓ (empty `;;` → default, Mode 1) |
| `CEILING(-4.2;;0)` | -4 | -4 ✓ |
| `CEILING(4.2;)` | not specified (the spec's empty form is `;;`) | Err:511 (refused by the compiler) |
| `CEILING(4.2;2)` | 6 | 6 ✓ |
| `CEILING(-4.2;2)` | #ERR | #ERR ✓ (diff signs, no Mode) |
| `CEILING(-4.2;-2)` | -4 | -4 ✓ |
| `CEILING(-4.2;-2;1)` | -6 | -6 ✓ (Mode non-zero) |
| `CEILING(4.2;0)` | 0 | 0 ✓ (explicit 0) |
| `CEILING(0;5)` | 0 | 0 ✓ |

| Formula | ODF 1.4 Expected | AOO (Post-Fix) |
|---|---|---|
| `FLOOR(4.2)` | 4 | 4 ✓ |
| `FLOOR(-4.2)` | -5 | -5 ✓ |
| `FLOOR(-4.2;;1)` | -4 | -4 ✓ (empty `;;` → default, Mode 1) |
| `FLOOR(-4.2;;0)` | -5 | -5 ✓ |
| `FLOOR(-4.2;)` | not specified (the spec's empty form is `;;`) | Err:511 (refused by the compiler) |
| `FLOOR(4.2;2)` | 4 | 4 ✓ |
| `FLOOR(-4.2;2)` | #ERR | #ERR ✓ |
| `FLOOR(-4.2;-2)` | -6 | -6 ✓ |
| `FLOOR(-4.2;-2;1)` | -4 | -4 ✓ |
| `FLOOR(4.2;0)` | 0 | 0 ✓ |
| `FLOOR(0;5)` | 0 | 0 ✓ |

## MROUND — No Change Needed

Confirmed compliant: `RoundingMode_Corrected` implements round-half-up (away from zero), matching ODF "farther from zero" requirement.

## Verification Status

- ✅ Source-level fixes applied per ODF normative text
- ✅ Minimal, targeted changes (no rounding utility modifications)
- ✅ Explicit zero/negative significance handling preserved
- ✅ Upper bound of 3 arguments preserved
- ℹ️ A trailing empty argument (`CEILING(4.2;)`) is refused by the compiler with Err:511. This is not a gap: ODF 1.4 §6.17.1 describes an empty Significance only as two consecutive semicolons (`;;`), and the compiler already inserts a missing-argument token for `;;`
- ✅ Runtime verification was run on 2026-12-07 on a Linux arm64 build; it is covered by the `CEILING.*` and `FLOOR.*` rows of `test/odf-validate/calcval-cases14.tsv` and by `test/odf-validate/ceiling_rt.py`

## Test Runner

A proper test harness is provided at `audit/openformula-medium-1.4/run_verification.py`:

```bash
# Using calcval.py (when AOO built)
python3 run_verification.py --calcval test/odf-validate/calcval.py

# Using UNO components (when AOO built)  
python3 run_verification.py --component-path /path/to/uno/components

# Output to TSV
python3 run_verification.py --calcval ... --output results.tsv
```

## Argument Distinction (Phase 5 Analysis)

| Call Syntax | nParamCount | Compiler RPN | Stack at Runtime | Interpreter (Post-Fix) |
|---|---|---|---|---|
| `CEILING(4.2)` | 1 | Push 4.2, Func(byte=1) | [4.2] | **OK**: default signif=1.0 → 5 |
| `CEILING(4.2;)` | - | refused by the compiler (Err:511), no RPN generated | - | not reached |
| `CEILING(4.2;2)` | 2 | Push 4.2, Push 2, Func(byte=2) | [4.2, 2] | **OK** |
| `CEILING(4.2;A1)` (empty) | 2 | Push 4.2, Push Ref, Func(byte=2) | [4.2, svEmptyCell] | **OK**: 0.0 signif → 0 |
| `CEILING(4.2;"")` | 2 | Push 4.2, Push "", Func(byte=2) | [4.2, svString] | **OK**: conversion error |

**Trailing empty argument**: The formula compiler refuses a trailing empty argument (`CEILING(4.2;)`, `FLOOR(-4.2;)`) with Err:511. This is not a compiler gap for CEILING/FLOOR: the spec describes an empty Significance only as `;;`, for which the compiler already inserts a missing-argument token.

**Scope Decision**: Interpreter fix is complete for the ODF requirement (omitted or `;;` Significance); no compiler change is needed.

## Next Steps (written before a build environment was available; the run was done on 2026-12-07)

1. Build `sc` module only: `make sc`
2. Run verification cases using the proper runner:

   ```bash
   python3 audit/openformula-medium-1.4/run_verification.py \
       --calcval test/odf-validate/calcval.py
   ```

3. Record results (note: `CEILING(4.2;)` is refused with Err:511)
4. Commit with message:

   ```
   CEILING/FLOOR: Implement optional Significance with ODF 1.4 sign-dependent default

   Per ODF 1.4 §6.17.1/§6.17.3, Significance parameter is optional.
   Default = +1 for positive Number, -1 for negative Number.
   An empty significance (;;, as in CEILING(-4.2;;1)) uses the same default.
   Explicit zero significance returns 0.
   Upper bound of 3 arguments preserved.

   Changes:
   - main/sc/source/core/tool/interpr2.cxx: ScCeil(), ScFloor()
     * MustHaveParamCount(1, 3) instead of MustHaveParamCount(2, 3)
     * Detect svMissing via GetRawStackType() before GetDouble()
     * Apply sign-dependent default when significance omitted/empty
   ```

## Files Modified

- `main/sc/source/core/tool/interpr2.cxx` — ScCeil() and ScFloor() implementations
- `audit/openformula-medium-1.4/run_verification.py` — Test runner (new)
- `audit/openformula-medium-1.4/phase5-analysis.md` — Compiler/interpreter boundary analysis (new)
