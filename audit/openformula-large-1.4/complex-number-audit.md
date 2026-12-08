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

# Complex Number Audit — Large Group (ODF 1.4 §4.4, §6.8)

## 1. Type Representation

### 1.1 Complex Class

**Source:** `main/scaddins/source/analysis/analysishelper.hxx:436` / `analysishelper.cxx:1837`

```cpp
class Complex
{
    double_complex Num;  // typedef std::complex<double> double_complex

    inline Complex( double fReal, double fImag = 0.0, sal_Unicode cC = '\0' );
    Complex( const STRING& rComplexAsString );

    static sal_Bool ParseString( const STRING& rComplexAsString, Complex& rReturn );

    // Mutating operations (avoid copies)
    void Div( const Complex& rDivisor );
    void Mult( const Complex& rMult );
    void Sub( const Complex& rMult );
    void Add( const Complex& rAdd );
};
```

- Wraps `std::complex<double>` (C++ standard library)
- Uses `double_complex` = `std::complex<double>`
- Mutating operations to avoid copies
- Suffix handling: `i` or `j` (case-insensitive)

### 1.2 String Parsing

**Source:** `main/scaddins/source/analysis/analysishelper.cxx:1837`

```cpp
Complex::Complex( const STRING& rStr )
{
    if (!ParseString(rStr, *this))
        Num = double_complex(0.0, 0.0);  // Default on parse failure
}
```

**ParseString Logic (cxx:1849):**

1. Empty string → `(0,0)`
2. Suffix `i` or `j` (case-insensitive) → imaginary unit
3. Pure imaginary: `i`, `-i`, `+i`, `3i`, `-3.5j`
4. Pure real: `5`, `-3.14` (no suffix)
5. Complex: `a+bi`, `a-bi`, `a+bj`, `a-bj` (no spaces)
6. Missing real part before `+`/`-`: `+bi` → `(0, b)`, `-bi` → `(0, -b)`

### 1.3 String Output

**Source:** `main/scaddins/source/analysis/analysishelper.cxx:1913`

```cpp
STRING Complex::GetString() const
{
    // Formats as "a+bi" or "a+bj" based on construction suffix
    // Real part first, then imaginary with sign
    // Special cases: pure real, pure imaginary, zero
}
```

- Uses suffix from construction (`i` or `j`)
- Formats: `3+4i`, `3-4i`, `3i`, `-4i`, `5`, `0`

---

## 2. Complex Functions (§6.8) — Analysis AddIn Implementation

All 25 functions implemented in `main/scaddins/source/analysis/analysis.cxx`:

| Function | UNO Method | Source Line | Formula |
|---|---|---|---|
| COMPLEX | `getComplex` | 1345 | `COMPLEX(real, imag, suffix)` |
| IMABS | `getImabs` | 1084 | `\|z\| = sqrt(re² + im²)` |
| IMAGINARY | `getImaginary` | 1091 | `im(z)` |
| IMARGUMENT | `getImargument` | 1108 | `arg(z) = atan2(im, re)` |
| IMCONJUGATE | `getImconjugate` | 1117 | `conj(z)` |
| IMCOS | `getImcos` | 1127 | `cos(z)` |
| IMCOT | `getImcot` | 1137 | `cot(z) = cos(z)/sin(z)` |
| IMCSC | `getImcsc` | 1147 | `csc(z) = 1/sin(z)` |
| IMCSCH | `getImcsch` | 1157 | `csch(z) = 1/sinh(z)` |
| IMDIV | `getImdiv` | 1167 | `z1/z2` |
| IMEXP | `getImexp` | 1177 | `exp(z)` |
| IMLN | `getImln` | 1187 | `ln(z)` |
| IMLOG10 | `getImlog10` | 1197 | `log10(z)` |
| IMLOG2 | `getImlog2` | 1207 | `log2(z)` |
| IMPOWER | `getImpower` | 1217 | `z^y` |
| IMPRODUCT | `getImproduct` | 1225 | `∏ z_i` |
| IMREAL | `getImreal` | 1235 | `re(z)` |
| IMSEC | `getImsec` | 1245 | `sec(z) = 1/cos(z)` |
| IMSECH | `getImsech` | 1255 | `sech(z) = 1/cosh(z)` |
| IMSIN | `getImsin` | 1265 | `sin(z)` |
| IMSINH | `getImsinh` | 1275 | `sinh(z)` |
| IMSQRT | `getImsqrt` | 1285 | `sqrt(z)` |
| IMSUB | `getImsub` | 1295 | `z1 - z2` |
| IMSUM | `getImsum` | 1305 | `∑ z_i` |
| IMTAN | `getImtan` | 1315 | `tan(z) = sin(z)/cos(z)` |

---

## 3. Implementation Details

### 3.1 Complex Class Methods

| Method | Source | Implementation |
|---|---|---|
| `Abs()` | `analysishelper.cxx:814` | `std::abs(Num)` |
| `Arg()` | `analysishelper.cxx:1947` | `std::arg(Num)` |
| `Conjugate()` | `analysishelper.cxx:820` | `Num = std::conj(Num)` |
| `Mult()` | `analysishelper.cxx:832` | `Num *= rM.Num` |
| `Div()` | `analysishelper.cxx:840` | `Num /= rDivisor.Num` |
| `Power()` | `analysishelper.cxx:1958` | `Num = std::pow(Num, fPower)` |

### 3.2 Branch Cuts and Domain

Uses `std::complex` (C++11 standard library):

- `std::log`: branch cut along negative real axis
- `std::sqrt`: branch cut along negative real axis
- `std::pow`: uses `log` and `exp`
- Trigonometric/hyperbolic: entire complex plane

**Source:** Relies on C++ standard library implementation (libstdc++ for GCC)

### 3.3 Error Handling

| Condition | Function | Behavior |
|---|---|---|
| Division by zero | `IMDIV` | `Num /= 0` → INF/NaN → propagated |
| Log of zero | `IMLN`, `IMLOG10`, `IMLOG2` | `log(0)` → -INF |
| Invalid power | `IMPOWER` | `pow(0, negative)` → INF |
| Parse failure | Constructor | Returns `(0,0)` silently |

---

## 4. ODF 1.4 §4.4 / §6.8 Compliance

### 4.1 Type Compliance

| Requirement | AOO | Evidence |
|---|---|---|
| Complex type as `a+bi`/`a+bj` | ✅ | `ParseString` accepts both |
| Suffix `i` or `j` | ✅ | Case-insensitive |
| Real/imaginary parts | ✅ | `Real()`, `Imag()` methods |
| All 25 functions | ✅ | All implemented in AddIn |
| COMPLEX constructor | ✅ | `getComplex(real, imag, suffix)` |

### 4.2 Function Semantics

| Function | ODF Formula | AOO Implementation | Match? |
|---|---|---|---|
| IMABS | `sqrt(re²+im²)` | `std::abs` | ✅ |
| IMARGUMENT | `atan2(im,re)` | `std::arg` | ✅ |
| IMLN | `ln(z)` | `std::log` | ✅ |
| IMLOG10 | `log10(z)` | `std::log10` | ✅ |
| IMSQRT | `sqrt(z)` | `std::sqrt` | ✅ |
| IMPOWER | `z^y` | `std::pow` | ✅ |

All use `std::complex` which follows C++ standard (IEC 60559 / IEEE 754 compatible).

### 4.3 Gaps / Unverified

| Area | Status | Details |
|---|---|---|
| Branch cut compliance | **UNVERIFIED** | Requires testing edge cases (negative real axis) |
| Domain errors (log(0), div/0) | **UNVERIFIED** | Returns INF/NaN, not ODF error types |
| Pure imaginary parsing | **SOURCE SUPPORT FOUND** | `3i`, `-i`, `+i` handled |
| Pure real parsing | **SOURCE SUPPORT FOUND** | `5`, `-3.14` handled |
| Empty string | **SOURCE SUPPORT FOUND** | Returns `(0,0)` |
| Case sensitivity | **SOURCE SUPPORT FOUND** | `i`/`j` case-insensitive |
| Zero imaginary part output | **UNVERIFIED** | `GetString()` format for `3+0i` |
| Zero real part output | **UNVERIFIED** | `GetString()` format for `0+4i` |
| Array of complex | **NOT IMPLEMENTED** | No `svMatrix` of complex |
| Complex in array formulas | **NOT IMPLEMENTED** | No evidence |

### 4.4 ODF 1.4 Specific Requirements

| §4.4 Requirement | AOO Status |
|---|---|
| Complex number represented as text string | ✅ `ParseString`/`GetString` |
| Suffix `i` or `j` | ✅ |
| Real and imaginary parts as numbers | ✅ |
| `COMPLEX` function | ✅ |
| All `IM*` functions | ✅ 25/25 |

---

## 5. UNO Integration

**IDL:** `main/scaddins/source/analysis/analysisadd.idl`

```idl
module com { module sun { module star { module sheet { module addin {
    interface Analysis {
        double getImabs( [in] string Num );
        double getImaginary( [in] string Num );
        double getImargument( [in] string Num );
        string getImsum( [in] any NumList );  // seq<string>
        string getComplex( [in] double Real, [in] double Imaginary, [in] any Suffix );
        // ... 25 methods total
    };
}; }; }; };
```

- String-based API (complex as text)
- `getImproduct`/`getImsum` accept sequences
- `getComplex` returns string with suffix

---

## 6. Key Gaps

| Gap | Classification | Details |
|---|---|---|
| Domain error reporting | **LIKELY ODF DEVIATION** | Returns INF/NaN strings, not `#NUM!`/`#DIV/0!` |
| Branch cut testing | **UNVERIFIED** | No runtime verification |
| Complex in arrays | **NOT IMPLEMENTED** | No matrix of complex |
| Complex in cell values | **NOT IMPLEMENTED** | Cells store strings, not complex type |
| Round-trip ODS | **UNVERIFIED** | Complex strings in formulas |
| Parse error on invalid input | **SOURCE SUPPORT FOUND** | Returns `(0,0)` silently |

---

## 7. Proposed Test Cases

| ID | Formula | Expected | Section |
|---|---|---|---|
| CMPLX.01 | `=IMABS("3+4i")` | 5 | §6.8.3 |
| CMPLX.02 | `=IMARGUMENT("1+i")` | 0.785398... | §6.8.5 |
| CMPLX.03 | `=IMLN("-1")` | `0+3.14159i` | §6.8.12 |
| CMPLX.04 | `=IMSQRT("-1")` | `0+1i` | §6.8.18 |
| CMPLX.05 | `=IMPOWER("1+i";2)` | `0+2i` | §6.8.16 |
| CMPLX.06 | `=IMDIV("1+2i";"3+4i")` | `0.44+0.08i` | §6.8.9 |
| CMPLX.07 | `=COMPLEX(3;4;"j")` | `"3+4j"` | §6.8.2 |
| CMPLX.08 | `=IMLN("0")` | `#NUM!` (expected) / INF (actual) | §6.8.12 |
| CMPLX.09 | `=IMDIV("1";"0")` | `#DIV/0!` (expected) / INF (actual) | §6.8.9 |
| CMPLX.10 | `=IMSUM("1+2i";"3+4i")` | `"4+6i"` | §6.8.20 |

---

## 8. Files for Deep Inspection

- `main/scaddins/source/analysis/analysishelper.hxx` — Complex class
- `main/scaddins/source/analysis/analysishelper.cxx` — ParseString, GetString, methods
- `main/scaddins/source/analysis/analysis.cxx` — All 25 function implementations
- `main/scaddins/source/analysis/analysisadd.idl` — UNO interface
- `main/scaddins/source/analysis/analysis.hrc` — Function registration
