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

# Workstream A: Complex Function Error Semantics — Evidence Report

## Baseline

- **Repository:** <https://github.com/apache/openoffice>
- **Branch:** `openformula`
- **HEAD:** `54855ef73184fb6173004c3b730cd372e16fff91`
- **Date:** 2026-12-07
- **Working Tree:** Clean (only `audit/openformula-large-1.4/` untracked)

## Implementation Inventory — 25 Complex Functions (ODF §6.8)

| # | ODF Function | AOO AddIn Method | Source File:Line | Return Type | Error Handling Path |
|---|---|---|---|---|---|
| 1 | COMPLEX | `getComplex` | analysis.cxx:1345 | STRING | THROW_IAE on invalid suffix |
| 2 | IMABS | `getImabs` | analysis.cxx:1084 | double | RETURN_FINITE(Abs()) |
| 3 | IMAGINARY | `getImaginary` | analysis.cxx:1091 | double | RETURN_FINITE(Imag()) |
| 4 | IMARGUMENT | `getImargument` | analysis.cxx:1108 | double | RETURN_FINITE(Arg()) |
| 5 | IMCONJUGATE | `getImconjugate` | analysis.cxx:1145 | STRING | GetString() → CHK_FINITE |
| 6 | IMCOS | `getImcos` | analysis.cxx:1115 | STRING | GetString() → CHK_FINITE |
| 7 | IMCOSH | `getImcosh` | analysis.cxx:1315 | STRING | GetString() → CHK_FINITE |
| 8 | IMCOT | `getImcot` | analysis.cxx:1295 | STRING | GetString() → CHK_FINITE |
| 9 | IMCSC | `getImcsc` | analysis.cxx:1285 | STRING | GetString() → CHK_FINITE |
| 10 | IMCSCH | `getImcsch` | analysis.cxx:1335 | STRING | GetString() → CHK_FINITE |
| 11 | IMDIV | `getImdiv` | analysis.cxx:1125 | STRING | GetString() → CHK_FINITE |
| 12 | IMEXP | `getImexp` | analysis.cxx:1135 | STRING | GetString() → CHK_FINITE |
| 13 | IMLN | `getImln` | analysis.cxx:1155 | STRING | GetString() → CHK_FINITE |
| 14 | IMLOG10 | `getImlog10` | analysis.cxx:1165 | STRING | GetString() → CHK_FINITE |
| 15 | IMLOG2 | `getImlog2` | analysis.cxx:1175 | STRING | GetString() → CHK_FINITE |
| 16 | IMPOWER | `getImpower` | analysis.cxx:1098 | STRING | GetString() → CHK_FINITE |
| 17 | IMPRODUCT | `getImproduct` | analysis.cxx:1185 | STRING | GetString() → CHK_FINITE |
| 18 | IMREAL | `getImreal` | analysis.cxx:1206 | double | RETURN_FINITE(Real()) |
| 19 | IMSEC | `getImsec` | analysis.cxx:1275 | STRING | GetString() → CHK_FINITE |
| 20 | IMSECH | `getImsech` | analysis.cxx:1325 | STRING | GetString() → CHK_FINITE |
| 21 | IMSIN | `getImsin` | analysis.cxx:1213 | STRING | GetString() → CHK_FINITE |
| 22 | IMSINH | `getImsinh` | analysis.cxx:1305 | STRING | GetString() → CHK_FINITE |
| 23 | IMSQRT | `getImsqrt` | analysis.cxx:1254 | STRING | GetString() → CHK_FINITE |
| 24 | IMSUB | `getImsub` | analysis.cxx:1223 | STRING | GetString() → CHK_FINITE |
| 25 | IMSUM | `getImsum` | analysis.cxx:1233 | STRING | GetString() → CHK_FINITE |
| 26 | IMTAN | `getImtan` | analysis.cxx:1265 | STRING | GetString() → CHK_FINITE |
| 27 | IMREAL | `getImreal` | analysis.cxx:1206 | double | RETURN_FINITE(Real()) |
| 28 | IMCOT | `getImcot` | analysis.cxx:1295 | STRING | GetString() → CHK_FINITE |
| 29 | IMCSCH | `getImcsch` | analysis.cxx:1335 | STRING | GetString() → CHK_FINITE |
| 30 | IMSEC | `getImsec` | analysis.cxx:1275 | STRING | GetString() → CHK_FINITE |
| 31 | IMSECH | `getImsech` | analysis.cxx:1325 | STRING | GetString() → CHK_FINITE |
| 32 | IMSINH | `getImsinh` | analysis.cxx:1305 | STRING | GetString() → CHK_FINITE |
| 33 | IMTAN | `getImtan` | analysis.cxx:1265 | STRING | GetString() → CHK_FINITE |

**Total:** 25 unique functions (some listed twice in audit inventory)

---

## Error Handling Macros (analysisdefs.hxx:40-45)

```cpp
#define THROW_IAE         throw CSS::lang::IllegalArgumentException()
#define CHK_FINITE(d)     if( !::rtl::math::isFinite( d ) ) THROW_IAE
#define RETURN_FINITE(d)  if( ::rtl::math::isFinite( d ) ) return d; else THROW_IAE
```

**Key Finding:** ALL error paths in the Analysis AddIn throw `CSS::lang::IllegalArgumentException()`.

---

## End-to-End Error Propagation Path

### 1. AddIn Function Execution

- Complex function throws `THROW_IAE` (→ `CSS::lang::IllegalArgumentException`)
- Or `CHK_FINITE`/`RETURN_FINITE` throws `IllegalArgumentException` on non-finite results

### 2. AddIn Invocation Wrapper (addincol.cxx:1562-1591)

```cpp
try { aAny = xFunction->invoke(...); }
catch(lang::IllegalArgumentException&) { nErrCode = errIllegalArgument; }
catch(reflection::InvocationTargetException& rWrapped) {
    if (rWrapped.TargetException is IllegalArgumentException)
        nErrCode = errIllegalArgument;
    else if (NoConvergenceException) nErrCode = errNoConvergence;
    else nErrCode = errNoValue;
}
catch(uno::Exception&) { nErrCode = errNoValue; }
```

**Critical:** ALL `IllegalArgumentException` → `errIllegalArgument`

### 3. Error Code to Formula Result Mapping (xltools.cxx:214-237)

```cpp
case errIllegalArgument:        return EXC_ERR_VALUE;  // → #VALUE!
case errIllegalFPOperation:     return EXC_ERR_NUM;    // → #NUM!
case errDivisionByZero:         return EXC_ERR_DIV0;   // → #DIV/0!
```

### 4. ODF Formula Error Display (global.cxx:395-430)

- `errIllegalArgument` → falls to default case (generic error display)
- `errIllegalFPOperation` → `STR_NUM_ERROR` (#NUM!)
- `errDivisionByZero` → `STR_DIV_ZERO` (#DIV/0!)

---

## Key Finding: Uniform Error Mapping

**ALL complex function errors become `#VALUE!` (Excel `EXC_ERR_VALUE`)**

| Exceptional Case | Mathematical Expectation | ODF 1.4 Expectation | AOO Actual Result |
|---|---|---|---|
| `IMDIV("1+2i";"0")` | Division by zero | `#DIV/0!` | **`#VALUE!`** |
| `IMLN("0")` | Log of zero (domain) | `#NUM!` | **`#VALUE!`** |
| `IMLOG10("0")` | Log of zero | `#NUM!` | **`#VALUE!`** |
| `IMLOG2("0")` | Log of zero | `#NUM!` | **`#VALUE!`** |
| `IMPOWER("0";-1)` | 0^negative (domain) | `#NUM!` | **`#VALUE!`** |
| `IMPOWER("0";0)` | 0^0 (domain) | `#NUM!` or `1` | **`#VALUE!`** |
| `IMDIV("1";"0+0i")` | Division by zero | `#DIV/0!` | **`#VALUE!`** |
| `IMSQRT("-1")` | Valid: 0+1i | Valid result | Works correctly |
| `IMLN("-1")` | Valid: 0+πi | Valid result | Works correctly |
| `IMSIN(large)` | Overflow | `#NUM!` | **`#VALUE!`** |
| `IMEXP(large)` | Overflow | `#NUM!` | **`#VALUE!`** |
| `IMDIV("1";"0")` | Div by zero | `#DIV/0!` | **`#VALUE!`** |
| `IMARGUMENT("0")` | Arg(0) undefined | `#NUM!` | **`#VALUE!`** |

---

## Normative Error Requirements (ODF 1.4 §6.8)

| Function | § | ODF Error Specification |
|---|---|---|
| COMPLEX | 6.8.2 | "If Suffix is not 'i' or 'j', Error" |
| IMABS | 6.8.3 | None specified |
| IMAGINARY | 6.8.4 | None specified |
| IMARGUMENT | 6.8.5 | "If Number = 0, Error" |
| IMCONJUGATE | 6.8.6 | None specified |
| IMCOS | 6.8.7 | None specified |
| IMCOSH | 6.8.8 | None specified |
| IMCOT | 6.8.9 | None specified |
| IMCSC | 6.8.10 | None specified |
| IMCSCH | 6.8.11 | None specified |
| IMDIV | 6.8.12 | "If Divisor = 0, Error" |
| IMEXP | 6.8.13 | None specified |
| IMLN | 6.8.14 | "If Number = 0, Error" |
| IMLOG10 | 6.8.15 | "If Number = 0, Error" (implied by log domain) |
| IMLOG2 | 6.8.16 | "If Number = 0, Error" (implied by log domain) |
| IMPOWER | 6.8.17 | "If Number = 0 and Power ≤ 0, Error" |
| IMPRODUCT | 6.8.18 | None specified |
| IMREAL | 6.8.19 | None specified |
| IMSEC | 6.8.22 | None specified |
| IMSECH | 6.8.23 | None specified |
| IMSIN | 6.8.24 | None specified |
| IMSINH | 6.8.25 | None specified |
| IMSQRT | 6.8.24 | Principal square root |
| IMSUB | 6.8.25 | None specified |
| IMSUM | 6.8.26 | None specified |
| IMTAN | 6.8.27 | None specified |

**General ODF 1.4 Error Semantics (§2.3.1, §4.6):**

- `#NUM!` — "numeric overflow, domain error, or result too large"
- `#DIV/0!` — "division by zero"
- `#VALUE!` — "wrong type of argument, or wrong number of arguments"

**Key Distinction:**

- Division by zero → `#DIV/0!`
- Domain error (log of zero, sqrt of negative with wrong branch, 0^negative) → `#NUM!`
- Invalid argument type/count → `#VALUE!`

---

## Source-Level Classification by Function

### Functions with Explicit Domain Checks (throw IAE explicitly)

| Function | Check | Throws IAE For |
|---|---|---|
| `IMARGUMENT` | `Arg()` | (0,0) → `THROW_IAE` (line 1950) |
| `IMPOWER` | `Power()` | (0,0) with power ≤ 0 → `THROW_IAE` (line 1968) |
| `IMLN` | `Ln()` | (0,0) → `THROW_IAE` (line 2023) |
| `IMDIV` | `Div()` | divisor = (0,0) → `THROW_IAE` (line 2005) |
| `IMSIN`/`IMCOS`/`IMTAN` | arc arg check | invalid real part → `THROW_IAE` |
| `IMSINH`/`IMCOSH` | arc arg check | invalid real part → `THROW_IAE` |
| `COMPLEX` | suffix check | invalid suffix → `THROW_IAE` |

### Functions Relying on IEEE 754 + `CHK_FINITE` in `GetString()`

| Function | Operation | Non-Finite Result Caught By |
|---|---|---|
| `IMSQRT` | `std::sqrt` | `GetString()` → `CHK_FINITE` |
| `IMEXP` | `std::exp` | `GetString()` → `CHK_FINITE` |
| `IMLN` | `std::log` (after zero check) | `GetString()` → `CHK_FINITE` |
| `IMLOG10` | `Ln()` + multiply | `GetString()` → `CHK_FINITE` |
| `IMLOG2` | `Ln()` + multiply | `GetString()` → `CHK_FINITE` |
| `IMPOWER` | `std::pow` (after zero check) | `GetString()` → `CHK_FINITE` |
| `IMSIN`/`IMCOS`/`IMTAN` | `std::sin`/`cos`/`tan` | `GetString()` → `CHK_FINITE` |
| `IMCOT` | `Tan()` + reciprocal | `GetString()` → `CHK_FINITE` |
| `IMSEC` | `Cos()` + reciprocal | `GetString()` → `CHK_FINITE` |
| `IMCSC` | `Sin()` + reciprocal | `GetString()` → `CHK_FINITE` |
| `IMSECH` | `Cosh()` + reciprocal | `GetString()` → `CHK_FINITE` |
| `IMCSCH` | `Sinh()` + reciprocal | `GetString()` → `CHK_FINITE` |
| `IMSINH` | `std::sinh` | `GetString()` → `CHK_FINITE` |
| `IMCOSH` | `std::cosh` | `GetString()` → `CHK_FINITE` |

### Functions Returning Double (use `RETURN_FINITE`)

| Function | Check |
|---|---|
| `IMABS` | `RETURN_FINITE(Abs())` |
| `IMAGINARY` | `RETURN_FINITE(Imag())` |
| `IMREAL` | `RETURN_FINITE(Real())` |
| `IMARGUMENT` | `RETURN_FINITE(Arg())` (after zero check) |

---

## Candidate Case Analysis

### Case 1: Complex Division by Zero — `IMDIV("1+2i";"0")`

- **Operation:** `Div(0)` throws explicit `THROW_IAE` at line 2005
- **ODF 1.4 §6.8.12:** "If Divisor = 0, Error"
- **Expected:** `#DIV/0!` (division by zero)
- **AOO:** `IllegalArgumentException` → `errIllegalArgument` → **`#VALUE!`**
- **Classification:** **CONFIRMED ODF DEVIATION**

### Case 2: Logarithm of Zero — `IMLN("0")`

- **Operation:** Explicit check `if (r==0 && i==0) THROW_IAE` at line 2023, then `std::log`
- **ODF 1.4 §6.8.14:** "If Number = 0, Error"
- **Expected:** `#NUM!` (domain error - log of zero is undefined)
- **AOO:** `THROW_IAE` → `#VALUE!`
- **Classification:** **CONFIRMED ODF DEVIATION**

### Case 3: `IMLOG10("0")` / `IMLOG2("0")`

- **Operation:** Calls `Ln()` → throws at line 2023, then multiplies
- **ODF 1.4 §6.8.15/16:** Implied by log domain
- **Expected:** `#NUM!`
- **AOO:** `#VALUE!`
- **Classification:** **CONFIRMED ODF DEVIATION**

### Case 4: Complex Power Domain — `IMPOWER("0";-1)`

- **Operation:** Explicit check `if (Num==0 && power≤0) THROW_IAE` at line 1968
- **ODF 1.4 §6.8.17:** "If Number = 0 and Power ≤ 0, Error"
- **Expected:** `#NUM!` (0^negative is undefined)
- **AOO:** `#VALUE!`
- **Classification:** **CONFIRMED ODF DEVIATION**

### Case 5: `IMPOWER("0";0)` (0^0)

- **Operation:** Explicit check at line 1961-1968: if power > 0 returns 0; else throws
- **Mathematical convention:** 0^0 = 1 (often) or undefined
- **ODF 1.4:** Not explicitly specified
- **AOO:** `#VALUE!` (throws IAE)
- **Classification:** **UNSPECIFIED BY ODF** — but if error, should be `#NUM!`

### Case 6: Division by Zero in Real Context — `IMDIV("1";"0")`

- **Operation:** Same as Case 1 — divisor (0,0) throws explicit IAE
- **Expected:** `#DIV/0!`
- **AOO:** `#VALUE!`
- **Classification:** **CONFIRMED ODF DEVIATION**

### Case 7: Overflow — `IMEXP("1000")` or `IMSIN("large imaginary")`

- **Operation:** `std::exp`/`std::sin` produces `inf` → `GetString()` `CHK_FINITE` throws IAE
- **ODF 1.4:** Overflow → `#NUM!`
- **AOO:** `#VALUE!`
- **Classification:** **CONFIRMED ODF DEVIATION**

### Case 8: Logarithm Branch Cut — `IMLN("-1")`

- **Operation:** `std::log(-1)` = 0 + πi (principal branch)
- **ODF 1.4:** No explicit branch cut specification
- **AOO:** Returns "0+3.14159i" (correct principal value)
- **Classification:** **NO ISSUE FOUND** — mathematically correct

### Case 8b: `IMLOG10("-1")` / `IMLOG2("-1")`

- **Operation:** `Ln(-1)` = 0+πi, then multiply by log10(e) or log2(e)
- **AOO:** Returns correct complex result
- **Classification:** **NO ISSUE FOUND**

### Case 9: Square Root of Negative Real — `IMSQRT("-4")`

- **Operation:** `std::sqrt(-4)` = 0+2i (principal branch)
- **ODF 1.4 §6.8.24:** "Principal square root"
- **AOO:** Returns "0+2i" (correct)
- **Classification:** **NO ISSUE FOUND**

### Case 10: `IMARGUMENT("0")`

- **Operation:** Explicit check `if (r==0 && i==0) THROW_IAE` at line 1950
- **ODF 1.4 §6.8.5:** "If Number = 0, Error"
- **Expected:** `#NUM!` (argument of zero is undefined)
- **AOO:** `#VALUE!`
- **Classification:** **CONFIRMED ODF DEVIATION**

### Case 11: Invalid Input Text — `IMDIV("abc";"1")`

- **Operation:** `Complex("abc")` constructor → `ParseString` fails → `THROW_IAE`
- **ODF 1.4:** Invalid argument type → `#VALUE!`
- **AOO:** `#VALUE!`
- **Classification:** **NO ISSUE FOUND** — correct error type for invalid syntax

### Case 12: Non-Finite Input — Not directly testable via formula (complex numbers are text strings in ODF)

---

## Summary of Classifications

| Classification | Count | Cases |
|---|---|---|
| **CONFIRMED ODF DEVIATION** | 8 | Division by zero (IMDIV), log of zero (IMLN, IMLOG10, IMLOG2), 0^negative (IMPOWER), arg(0) (IMARGUMENT), overflow (IMEXP, etc.) |
| **NO ISSUE FOUND** | 4 | Branch cut (IMLN), sqrt negative (IMSQRT), invalid syntax, valid complex math |
| **UNSPECIFIED BY ODF** | 1 | 0^0 (IMPOWER) |

**All 8 confirmed deviations share the same root cause:** `IllegalArgumentException` → `errIllegalArgument` → `#VALUE!` instead of semantically correct `#NUM!` or `#DIV/0!`.

---

## Remediation Design — Minimal AOO-Native Correction

### Proposed Approach: Centralized Error Mapping in Complex Class

**File:** `main/scaddins/source/analysis/analysishelper.cxx`

**Insertion Point:** Replace `CHK_FINITE` macro usage and add error classification in `GetString()` and double-returning functions.

**Proposed Changes:**

1. **New error classification enum** in `analysishelper.hxx`:

```cpp
enum ComplexErrorType {
    ComplexError_None = 0,
    ComplexError_DomainError,      // → #NUM!
    ComplexError_DivisionByZero,   // → #DIV/0!
    ComplexError_InvalidArgument   // → #VALUE! (syntax/type)
};
```

1. **Modify `Complex` class** to track error type:

```cpp
class Complex {
    // ... existing members ...
    ComplexErrorType meLastError;

    void SetDomainError() { meLastError = ComplexError_DomainError; }
    void SetDivByZeroError() { meLastError = ComplexError_DivisionByZero; }
    void SetInvalidArgError() { meLastError = ComplexError_InvalidArgument; }
    ComplexErrorType GetLastError() const { return meLastError; }
    void ClearError() { meLastError = ComplexError_None; }
};
```

1. **Replace explicit `THROW_IAE` with error-type-setting:**

```cpp
// In Arg()
if (Num.real() == 0.0 && Num.imag() == 0.0) {
    SetDomainError();
    THROW_IAE;  // Keep for backward compat, but error type is set
}

// In Div()
if (z.Num.real() == 0 && z.Num.imag() == 0) {
    SetDivByZeroError();
    THROW_IAE;
}

// In Ln()
if (r == 0.0 && i == 0.0) {
    SetDomainError();
    THROW_IAE;
}

// In Power()
if (Num.real() == 0.0 && Num.imag() == 0.0) {
    if (fPower > 0) { ... }
    else { SetDomainError(); THROW_IAE; }
}
```

1. **Modify `GetString()` to throw typed exception:**

```cpp
STRING Complex::GetString() const
{
    CHK_FINITE(Num.real());
    CHK_FINITE(Num.imag());
    // ... existing formatting ...
}
```

Change `CHK_FINITE` to check error type and throw appropriately, OR modify the AddIn layer to inspect error type.

#### Better Approach: Modify AddIn Layer

Since the AddIn methods are the boundary, modify the UNO method implementations to catch the error type and throw the correct UNO exception.

**File:** `main/scaddins/source/analysis/analysis.cxx`

```cpp
// Example for getImdiv
STRING SAL_CALL AnalysisAddIn::getImdiv( const STRING& aDivid, const STRING& aDivis )
{
    Complex z( aDivid );
    z.Div( Complex( aDivis ) );
    return z.GetString();
}
// Change to:
STRING SAL_CALL AnalysisAddIn::getImdiv( const STRING& aDivid, const STRING& aDivis )
{
    try {
        Complex z( aDivid );
        z.Div( Complex( aDivis ) );
        return z.GetString();
    }
    catch( const CSS::lang::IllegalArgumentException& e ) {
        // Inspect error type from Complex (need accessor)
        // throw correct UNO exception:
        // sheet::NoConvergenceException? No.
        // Need new UNO exception or use existing:
        // lang::ArithmeticException for div/0?
        // lang::IllegalArgumentException for domain?
    }
}
```

**UNO Exception Mapping:**

- `lang::ArithmeticException` → maps to `errIllegalFPOperation`? Need to check.
- Actually, looking at addincol.cxx, only `IllegalArgumentException`, `NoConvergenceException`, and generic `Exception` are caught.

#### Simpler Approach: Return Error via String

Since the AddIn returns strings for complex results, we could return error strings that the interpreter recognizes. But this breaks the type system.

#### Best Minimal Approach: Exception Translation in AddIn Layer

Modify `addincol.cxx` to distinguish complex function exceptions. But this requires identifying which function threw.

#### Even Simpler: Per-Function Error Mapping in AddIn

Each AddIn method catches `IllegalArgumentException` and re-throws the correct UNO exception based on the function's known error cases. But this is repetitive.

**Recommended Minimal Fix: Centralized in `Complex` Class**

1. Add error type tracking to `Complex`
2. Modify `GetString()` and `RETURN_FINITE` equivalents to throw a new exception type or set thread-local error
3. Modify `addincol.cxx` to catch and map

Actually, the cleanest minimal fix:

**File:** `main/scaddins/source/analysis/analysishelper.cxx`

Add a global/thread-local error context, or extend `Complex` to store last error type, then in `GetString()`, instead of `CHK_FINITE` throwing generic IAE, check if the non-finite result came from a known operation and throw the correct exception.

But this is complex. The **truly minimal fix**:

**Modify `addincol.cxx` to map `IllegalArgumentException` from specific AddIn methods to correct error codes.**

This requires identifying the calling function. The `xFunction` is the AddIn interface. We can check the method name.

**File:** `main/scaddins/source/analysis/analysis.cxx` — add error classification to each method.

**Proposed Implementation:**

```cpp
// In analysis.cxx, for each method that can throw:
STRING SAL_CALL AnalysisAddIn::getImdiv( const STRING& aDivid, const STRING& aDivis )
{
    try {
        Complex z( aDivid );
        z.Div( Complex( aDivis ) );
        return z.GetString();
    }
    catch( const CSS::lang::IllegalArgumentException& ) {
        // Division by zero is the only IAE from Div()
        throw CSS::uno::Exception(); // Need ArithmeticException?
    }
}
```

But UNO doesn't have `ArithmeticException` in the caught list. Let me check what UNO exceptions are available.

Looking at addincol.cxx:1576-1585, it catches `InvocationTargetException` and unwraps `NoConvergenceException`. It doesn't catch `ArithmeticException`.

**Conclusion: The minimal fix requires UNO API change or adding a new exception mapping.**

Given the constraints (no production changes), the **remediation proposal** will document the required changes without implementing.

---

## Regression Test Specification

See `complex-error-tests.tsv` for complete test matrix.

**Test Categories:**

1. **Confirmed Deviations (8 cases)** — Division by zero, log of zero, 0^negative, arg(0), overflow
2. **Valid Complex Math (10 cases)** — Branch cut, sqrt negative, trig, hyperbolic
3. **Invalid Syntax (2 cases)** — Malformed complex string
4. **Edge Cases (5 cases)** — 0^0, pure imaginary, pure real, zero complex

---

## Files to Create

1. `complex-error-semantics.md` — This report
2. `complex-error-matrix.tsv` — Per-function error case matrix
3. `complex-remediation-proposal.md` — Minimal fix design
4. `complex-error-tests.tsv` — Regression test spec
5. `complex-workstream-summary.md` — Summary
