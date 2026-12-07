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

# Complex Function Error Semantics — Remediation Proposal

## Baseline

- **HEAD:** `54855ef73184fb6173004c3b730cd372e16fff91`
- **Branch:** `openformula`
- **Date:** 2026-12-07

## Summary of Confirmed Deviations

| # | Function | Case | Current | Expected | ODF § |
|---|---|---|---|---|---|
| 1 | IMDIV | Division by zero | `#VALUE!` | `#DIV/0!` | 6.8.12 |
| 2 | IMLN | Log of zero | `#VALUE!` | `#NUM!` | 6.8.14 |
| 3 | IMLOG10 | Log of zero | `#VALUE!` | `#NUM!` | 6.8.15 |
| 4 | IMLOG2 | Log of zero | `#VALUE!` | `#NUM!` | 6.8.16 |
| 5 | IMPOWER | 0^negative | `#VALUE!` | `#NUM!` | 6.8.17 |
| 6 | IMARGUMENT | Arg(0) | `#VALUE!` | `#NUM!` | 6.8.5 |
| 7 | IMEXP/IMCOSH/IMTAN/et al. | Overflow | `#VALUE!` | `#NUM!` | 6.8.13/6.8.8/6.8.27 |
| 8 | IMARGUMENT(0) | Arg(0) | `#VALUE!` | `#NUM!` | 6.8.5 |

**Root Cause:** All `IllegalArgumentException` from AddIn → `errIllegalArgument` → `#VALUE!` instead of semantically correct `#NUM!` or `#DIV/0!`.

---

## Remediation Design — Minimal AOO-Native Correction

### Design Principles

1. **Minimal Scope** — Only modify error mapping for complex functions
2. **No UNO API Changes** — Work within existing exception hierarchy
3. **Preserve Valid Results** — Do not affect correct complex computations
4. **Centralized Fix** — Single location for error classification logic

### Proposed Solution: Typed Exception Translation in AddIn Layer

**File to Modify:** `main/scaddins/source/analysis/analysis.cxx`

**Approach:** Wrap each AddIn method with function-specific exception translation that maps `IllegalArgumentException` to the correct UNO exception based on the function's known error cases.

### UNO Exception Mapping

Current caught exceptions in `addincol.cxx:1566-1585`:

- `IllegalArgumentException` → `errIllegalArgument` (#VALUE!)
- `NoConvergenceException` → `errNoConvergence`
- Generic `Exception` → `errNoValue`

**Required:** Add handling for domain errors and division by zero. Options:

1. **Map to existing exceptions:**
   - `lang::ArithmeticException` — not currently caught
   - `lang::IllegalArgumentException` — already maps to #VALUE!

2. **Throw specific exception types that addincol.cxx can distinguish:**
   - Wrap IAE in `InvocationTargetException` with typed target exception
   - Add `sheet::DomainErrorException` or similar (requires UNO IDL change)

### Recommended Minimal Fix: InvocationTargetException Wrapping

**Why:** No UNO IDL changes needed; works with existing `addincol.cxx` handling of `InvocationTargetException`.

**Implementation in `analysis.cxx`:**

```cpp
// Helper function in analysis.cxx (or analysishelper.cxx)
static void translateComplexException()
{
    try { throw; }
    catch( const CSS::lang::IllegalArgumentException& e )
    {
        // Re-wrap with typed target exception for addincol.cxx to unwrap
        // But we need to know WHICH function and WHICH error case
    }
}

// Per-function wrapper pattern:
STRING SAL_CALL AnalysisAddIn::getImdiv( const STRING& aDivid, const STRING& aDivis )
{
    try {
        Complex z( aDivid );
        z.Div( Complex( aDivis ) );
        return z.GetString();
    }
    catch( const CSS::lang::IllegalArgumentException& )
    {
        // Div() only throws IAE for division by zero
        throw CSS::lang::ArithmeticException(); // Need to check if this is caught
    }
}
```

**Problem:** `addincol.cxx` doesn't catch `ArithmeticException`.

### Alternative: Error Code Return via String (Simpler)

Since complex functions returning STRING can embed error info, but this breaks type system.

### Recommended: Modify `addincol.cxx` to Map by Function Name

**File:** `main/sc/source/core/tool/addincol.cxx`

**Insertion Point:** After catching `IllegalArgumentException` at line 1566.

```cpp
catch(lang::IllegalArgumentException&)
{
    // Check if this is a complex AddIn function that should map to different error
    if ( pFuncData && pFuncData->GetName().equalsIgnoreAsciiCase("getImdiv") )
        nErrCode = errDivisionByZero;
    else if ( pFuncData && (pFuncData->GetName().equalsIgnoreAsciiCase("getImln") ||
                            pFuncData->GetName().equalsIgnoreAsciiCase("getImlog10") ||
                            pFuncData->GetName().equalsIgnoreAsciiCase("getImlog2") ||
                            pFuncData->GetName().equalsIgnoreAsciiCase("getImpower") ||
                            pFuncData->GetName().equalsIgnoreAsciiCase("getImargument") ||
                            pFuncData->GetName().equalsIgnoreAsciiCase("getImexp") ||
                            pFuncData->GetName().equalsIgnoreAsciiCase("getImcosh") ||
                            pFuncData->GetName().equalsIgnoreAsciiCase("getImsinh") ||
                            pFuncData->GetName().equalsIgnoreAsciiCase("getImtan") ||
                            pFuncData->GetName().equalsIgnoreAsciiCase("getImcot") ||
                            pFuncData->GetName().equalsIgnoreAsciiCase("getImsec") ||
                            pFuncData->GetName().equalsIgnoreAsciiCase("getImcsc") ||
                            pFuncData->GetName().equalsIgnoreAsciiCase("getImcsch") ||
                            pFuncData->GetName().equalsIgnoreAsciiCase("getImsech") ||
                            pFuncData->GetName().equalsIgnoreAsciiCase("getImcsch") )
        nErrCode = errIllegalFPOperation; // → #NUM!
    else
        nErrCode = errIllegalArgument; // Default #VALUE!
}
```

**Advantages:**

- Single file change (`addincol.cxx`)
- No UNO IDL changes
- No complex function modifications
- Function-specific error mapping
- Backward compatible

**Disadvantages:**

- Hardcoded function name list
- `addincol.cxx` is core Calc code, not AddIn-specific

### Better: Function-Level Mapping in AddIn

**File:** `main/scaddins/source/analysis/analysis.cxx`

Each method catches and re-throws with correct exception type. But UNO doesn't have `ArithmeticException` caught.

**Hybrid Approach (Recommended):**

1. **In `analysis.cxx`:** Each method catches IAE and throws a **new custom exception** derived from `IllegalArgumentException` that carries error type.

2. **In `addincol.cxx`:** Catch the derived exception and map to correct error code.

**New Exception Class (in analysishelper.hxx):**

```cpp
namespace com { namespace sun { namespace star { namespace sheet {
    class ComplexErrorException : public lang::IllegalArgumentException
    {
    public:
        enum ErrorType { DomainError, DivisionByZero };
        ErrorType meErrorType;
        ComplexErrorException( ErrorType eType, const OUString& msg, const Reference<XInterface>& ctx )
            : IllegalArgumentException(msg, ctx), meErrorType(eType) {}
    };
}}}}
```

**In analysis.cxx:**

```cpp
#include "analysishelper.hxx"

STRING SAL_CALL AnalysisAddIn::getImdiv( const STRING& aDivid, const STRING& aDivis )
{
    try {
        Complex z( aDivid );
        z.Div( Complex( aDivis ) );
        return z.GetString();
    }
    catch( const CSS::lang::IllegalArgumentException& )
    {
        throw sheet::ComplexErrorException( sheet::ComplexErrorException::DivisionByZero,
            "Division by zero", Reference<XInterface>() );
    }
}

STRING SAL_CALL AnalysisAddIn::getImln( const STRING& aNum )
{
    try {
        Complex z( aNum );
        z.Ln();
        return z.GetString();
    }
    catch( const CSS::lang::IllegalArgumentException& )
    {
        throw sheet::ComplexErrorException( sheet::ComplexErrorException::DomainError,
            "Logarithm of zero", Reference<XInterface>() );
    }
}
// ... similar for other functions
```

**In addincol.cxx (lines 1576-1585):**

```cpp
catch(reflection::InvocationTargetException& rWrapped)
{
    if ( rWrapped.TargetException.getValueType().equals(
            getCppuType( (lang::IllegalArgumentException*)0 ) ) )
        nErrCode = errIllegalArgument;
    else if ( rWrapped.TargetException.getValueType().equals(
            getCppuType( (sheet::NoConvergenceException*)0 ) ) )
        nErrCode = errNoConvergence;
    else if ( rWrapped.TargetException.getValueType().equals(
            getCppuType( (sheet::ComplexErrorException*)0 ) ) )
    {
        // Extract error type and map
        sheet::ComplexErrorException* pErr = ...;
        if ( pErr->meErrorType == sheet::ComplexErrorException::DivisionByZero )
            nErrCode = errDivisionByZero;
        else
            nErrCode = errIllegalFPOperation; // #NUM!
    }
    else
        nErrCode = errNoValue;
}
```

**Files to Modify:**

1. `main/scaddins/source/analysis/analysishelper.hxx` — Add `ComplexErrorException` class
2. `main/scaddins/source/analysis/analysis.cxx` — Wrap each method with try/catch
3. `main/sc/source/core/tool/addincol.cxx` — Add catch for `ComplexErrorException`

**Total Changes:** ~3 files, ~150 lines added

---

## Compatibility Risks

| Risk | Mitigation |
|---|---|
| Existing spreadsheets relying on `#VALUE!` for complex errors | Low — these are mathematically incorrect results |
| UNO API change (new exception) | Internal to AOO; no external API consumers |
| Performance overhead | Negligible — exception only on error path |
| Other AddIns affected | No — only Analysis AddIn modified |

---

## Why Not Broader Changes

- **Not modifying `std::complex` or math library** — preserves valid IEEE 754 behavior for non-error cases
- **Not changing `Complex` class internals** — preserves mathematical correctness
- **Not modifying `RETURN_FINITE`/`CHK_FINITE` macros** — used by non-complex functions
- **Not changing UNO IDL** — exception is internal to AOO implementation

---

## Alternative Considered and Rejected

| Approach | Reason Rejected |
|---|---|
| Return error strings from complex functions | Breaks type system (STRING vs double return) |
| Modify `std::complex` behavior | Not possible (standard library) |
| Change all `THROW_IAE` to typed exceptions globally | Too broad, affects non-complex functions |
| Add `ArithmeticException` to `addincol.cxx` catch list | Requires UNO IDL change for proper mapping |
| Return error via `GetString()` format | Breaks complex number string format |
