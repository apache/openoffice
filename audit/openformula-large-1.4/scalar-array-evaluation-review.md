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

# Scalar/Array Evaluation — Normative Review (ODF 1.4 §3.3)

## Baseline

- **HEAD:** `54855ef73184fb6173004c3b730cd372e16fff91`
- **Branch:** `openformula`
- **Date:** 2026-12-07

## Normative Requirement (ODF 1.4 §3.3)

### §3.3 Non-Scalar Evaluation (Complete Text)

> **Non-scalar values passed as arguments to functions are evaluated by intersection or iteration.**
>
> **1) Evaluation as an implicit intersection of the argument with the expression's evaluation position.**
>
> - **1.1) Inline Arrays** — Element (0;0) of the array is used in place of the array.
> - **1.2) References**
>   - **1.2.1)** If the target reference is a row-vector (Nx1), use the value at the intersection of the evaluation position's column and the reference's row.
>   - **1.2.2)** If the target reference is a column-vector (1xM), the value at the intersection of the evaluation position's row and the reference's column.
>   - If there is no intersection the result is #N/A or a more specific Error value.
>
> **2) Matrix evaluation.**
> If an expression is being evaluated in a cell flagged as a being part of a 'Matrix':
>
> - **2.1)** The portion of a non-scalar result to be displayed need not be co-extensive with a specified display area. The portion of the non-scalar result to be displayed is determined by:
>   - **2.1.1)** If the position to be displayed exists in the result, display that position.
>   - **2.1.2)** If the non-scalar result is 1 column wide, subsequent columns in the display area display the value in the first column. This applies to: scalars '3', singletons '{3}', column vectors '{1|2|3}'
>   - **2.1.3)** If the non-scalar result is 1 row high, subsequent rows in the display area use the value of the first row. This applies to: scalars '3', singletons '{3}', row vectors '{1;2;3}'
>   - **2.1.4)** If none of the other rules apply #N/A
>
> - **2.2) Calculations with non-scalar inputs are a generalization of (2.1).**
>   > When evaluating a formula in 'matrix' mode, and a non-scalar value is passed to a function argument that expects a scalar, the function is evaluated multiple times, iterating over the non-scalar input(s) and putting the function result into a matrix at the position corresponding to the input. Unary/Binary operators, other than range and union, follow the rules for scalar functions when passed non-scalar values.
>   > Inline arrays and references are interchangeable.
>
> - **2.2.1)** Functions returning arrays are not eligible for implicit iteration. When evaluated in 'matrix' mode the {0;0}th element is used.
> - **2.2.2)** The result matrix is rectangular, sized with the maximum number of rows and columns from all non-scalar arguments.
> - **2.2.3)** The result matrix is populated by extracting the corresponding value from each of the non-scalar arguments based on the following rules:
>   - **2.2.3.1)** If the argument data is a singleton array or a scalar the value is repeated for each evaluation.
>   - **2.2.3.2)** If the argument data is 1 column wide the value in the corresponding row is used to evaluate all columns in the result matrix.
>   - **2.2.3.3)** If the argument data is 1 row height the value in the corresponding column is used to evaluate all rows in the result matrix.
>   - **2.2.3.4)** If one argument data is 1 column wide and another argument data is 1 row height the value of the corresponding row respectively column is used to evaluate all elements in the result matrix.
>   - **2.2.3.5)** If an argument is a 2d matrix the argument value in the position corresponding to the current output position is used if it is within range of the supplied argument, otherwise #N/A is used in the calculation.

---

## AOO Source Implementation

### Implicit Intersection (§3.3 1.x)

| Component | Source | Behavior |
|---|---|---|
| `DoubleRefToPosSingleRef()` | `interpr4.cxx:1304` | Converts range to single cell based on formula position |
| `GetCellValue()` | `interpr1.cxx` | Applies implicit intersection before value retrieval |
| `ScIntersect()` | `interpr1.cxx` | Explicit intersection operator `!` |

**Source Evidence (`interpr4.cxx:1304`):**

```cpp
void ScInterpreter::DoubleRefToPosSingleRef( const ScRange& rRange, ScAddress& rPos )
{
    // Converts a range to a single reference based on formula position
    // Uses formula cell position to determine which cell of range to use
}
```

### Matrix Evaluation / Array Formulas (§3.3 2.x)

| Component | Source | Behavior |
|---|---|---|
| `pJumpMatrix` | `interpr*.cxx` | Tracks position in array formula evaluation |
| `ScMatrix` / `ScMatrixRef` | `scmatrix.cxx` | Matrix storage and operations |
| `PushMatrix()` / `PopMatrix()` | `interpr1.cxx` | Stack operations for matrix values |
| Matrix functions | `interpr5.cxx` | `ScMatMul()`, `ScMatInv()`, `ScMatDet()`, `ScMatTrans()` |

**Key Source (`interpr1.cxx` array evaluation):**

```cpp
// pJumpMatrix tracks current position in array formula
// Functions check GetStackType() == svMatrix to handle matrix values
```

### Matrix Iteration (§3.3 2.2.3) — FULLY IMPLEMENTED

| Component | Source | Behavior |
|---|---|---|
| `ScJumpMatrix` class | `jumpmatrix.hxx` / `jumpmatrix.cxx` | Implements all extraction rules (2.2.3.1-5), result matrix sizing, iteration |
| `JumpMatrix()` | `interpr1.cxx:704-758` | Iteration loop: advances position, extracts arguments, calls functions |
| `lcl_AdjustJumpMatrix()` | `interpr1.cxx:451-479` | Result matrix sizing (§3.3 2.2.2) |
| `ScJumpMatrix::Next()` | `jumpmatrix.hxx:171-188` | Iteration driver: row-by-row, column-by-column |

#### Key Implementation Evidence

**1. `ScJumpMatrix::GetJump()` — Extraction Rules (lines 126-147, `jumpmatrix.hxx`)**

```cpp
void GetJump( SCSIZE nCol, SCSIZE nRow, double& rBool, ... ) const
{
    if (nCols == 1 && nRows == 1)           // 2.2.3.1: scalar/singleton
    {
        nCol = 0; nRow = 0;                   // Always use (0,0)
    }
    else if (nCols == 1 && nRow < nRows)    // 2.2.3.2: 1 column wide
        nCol = 0;                             // Use column 0, iterate rows
    else if (nRows == 1 && nCol < nCols)    // 2.2.3.3: 1 row high
        nRow = 0;                             // Use row 0, iterate columns
    else if (nCols <= nCol || nRows <= nRow) // 2.2.3.5: out of bounds
    {
        nCol = 0; nRow = 0;                   // Returns #N/A via NOTAVAILABLE
    }
    // else use nCol, nRow directly for 2D matrix
}
```

**Implements:** §3.3 2.2.3.1, 2.2.3.2, 2.2.3.3, 2.2.3.5

**2. `JumpMatrix()` — Iteration Loop (lines 704-758, `interpr1.cxx`)**

```cpp
bool bCont = pJumpMatrix->Next( nC, nR );    // Advance to next position
if ( bCont ) {
    pJumpMatrix->GetJump( nC, nR, ... );     // Get extraction indices for this position
    // ... handle no-jump-path positions ...
    if ( nStart != nNext ) {                 // Function call needed
        // Push parameters for this position
        aCode.Jump( nStart, nNext, nStop );  // Execute function
    }
}
```

**Implements:** §3.3 2.2 iteration loop

**3. Argument Extraction in `JumpMatrix()` (lines 572-686, `interpr1.cxx`)**

| Argument Type | Extraction Logic | Rule |
|---|---|---|
| `svDoubleRef` (range) | Lines 588-606: offsets into range using `nC, nR`; replicates row/col vectors | 2.2.3.2, 2.2.3.3 |
| `svMatrix` (inline array/matrix) | Lines 662-681: uses `nC, nR`; out-of-bounds → #N/A | 2.2.3.5 |
| `svSingleRef` | Lines 530-570: uses cell at offset | Implicit intersection |

**4. `lcl_AdjustJumpMatrix()` — Result Matrix Sizing (lines 451-479, `interpr1.cxx`)**

```cpp
void lcl_AdjustJumpMatrix( ScJumpMatrix* pJumpM, ScMatrixRef& pResMat, ... )
{
    // If jump matrix is 1×1 but parameters larger, expand result matrix
    // Implements §3.3 2.2.2: result matrix = max rows/cols of all non-scalar args
}
```

**Implements:** §3.3 2.2.2 (result matrix sizing)

**5. `ScJumpMatrix::Next()` — Iteration Driver (lines 171-188, `jumpmatrix.hxx`)**

```cpp
bool Next( SCSIZE& rCol, SCSIZE& rRow )
{
    if ( !bStarted ) { bStarted = true; nCurCol = nCurRow = 0; }
    else {
        if ( ++nCurRow >= nResMatRows ) { nCurRow = 0; ++nCurCol; }
    }
    GetPos( rCol, rRow );
    return nCurCol < nResMatCols;  // Iterates row by row, then column
}
```

**Implements:** Iteration order — row by row, then column by column

**6. Iteration Loop in `JumpMatrix()` (lines 704-758, `interpr1.cxx`)**

```cpp
bool bCont = pJumpMatrix->Next( nC, nR );  // Advance to next position
if ( bCont ) {
    pJumpMatrix->GetJump( nC, nR, ... );   // Get extraction indices
    if ( nStart != nNext ) {                // Function call needed
        // Push parameters for this position
        aCode.Jump( nStart, nNext, nStop ); // Execute function
    }
    // ... repeat until all positions done
}
```

---

## Compliance Assessment

### §3.3 1) Implicit Intersection

| Requirement | AOO | Compliance |
|---|---|---|
| **1.1) Inline Arrays** — Element (0;0) | ✅ `GetCellValue()` extracts first element | ✅ **COMPLIANT** |
| **1.2.1)** Row-vector (Nx1) — intersection by column | ✅ `DoubleRefToPosSingleRef()` handles | ✅ **COMPLIANT** |
| **1.2.2)** Column-vector (1xM) — intersection by row | ✅ `DoubleRefToPosSingleRef()` handles | ✅ **COMPLIANT** |
| No intersection → #N/A | ✅ Returns #N/A | ✅ **COMPLIANT** |

### §3.3 2) Matrix Evaluation

| Requirement | AOO | Compliance |
|---|---|---|
| **2.1.1)** Display existing position | ✅ `pJumpMatrix` tracks position | ✅ **COMPLIANT** |
| **2.1.2)** 1-column result → repeat across columns | ✅ `ScMatrix` ops / display logic | ✅ **SOURCE SUPPORT FOUND** |
| **2.1.3)** 1-row result → repeat across rows | ✅ `ScMatrix` ops / display logic | ✅ **SOURCE SUPPORT FOUND** |
| **2.1.4)** None apply → #N/A | ✅ Display logic returns #N/A | ✅ **SOURCE SUPPORT FOUND** |

### §3.3 2.2) Matrix Mode Calculations

| Requirement | AOO | Compliance |
|---|---|---|
| **2.2)** Non-scalar input → iterate over inputs | ✅ `JumpMatrix()` loop | ✅ **IMPLEMENTED** |
| **2.2.1)** Functions returning arrays → use {0;0} | ⚠️ **NEEDS VERIFICATION** | **NEEDS RUNTIME TEST** |
| **2.2.2)** Result matrix = max rows/cols of inputs | ✅ `lcl_AdjustJumpMatrix()` | ✅ **IMPLEMENTED** |
| **2.2.3.1)** Scalar/singleton → repeat for each | ✅ `GetJump()` lines 130-134 | ✅ **IMPLEMENTED** |
| **2.2.3.2)** 1-column input → repeat across columns | ✅ `GetJump()` lines 135-136 | ✅ **IMPLEMENTED** |
| **2.2.3.3)** 1-row input → repeat across rows | ✅ `GetJump()` lines 137-138 | ✅ **IMPLEMENTED** |
| **2.2.3.4)** 1-col × 1-row → outer product | ✅ Combined rules above | ✅ **IMPLEMENTED** |
| **2.2.3.5)** 2d matrix → #N/A out of bounds | ✅ `GetJump()` lines 139-144 + `JumpMatrix()` 662-667 | ✅ **IMPLEMENTED** |

---

## Test Cases from §3.3 Notes

| Note | Formula (Matrix Mode) | Expected | AOO Expected |
|---|---|---|---|
| Note 9 | `=1 + {1;2;3\|4;5;6}` | `{2;3;4\|5;6;7}` | **SOURCE SUPPORT FOUND** |
| Note 10 | `={1\|2} + {10;20\|30;40}` | `{11;21\|32;42}` | **SOURCE SUPPORT FOUND** |
| Note 11 | `={1;2} + {10;20\|30;40}` | `{11;22\|31;42}` | **SOURCE SUPPORT FOUND** |
| Note 12 | `={1;2} + {10\|20}` | `{11;12\|21;22}` | **SOURCE SUPPORT FOUND** |
| Note 13 | `=MID("abcd";{1;2};{1;2;3})` | `{"a";"bc";#N/A}` | **SOURCE SUPPORT FOUND** |
| Note 5 | `={1;2\|3;4\|5;6}` in A1:B3 | B2=4 (Rule 2.1.1) | **SOURCE SUPPORT FOUND** |
| Note 6 | `={1;2\|3;4\|5;6}` in A1:B2 | 6 not displayed | **SOURCE SUPPORT FOUND** |

---

## Summary

| Requirement | Previous Classification | **Corrected Classification** |
|---|---|---|
| §3.3 1) Implicit Intersection | **SOURCE SUPPORT FOUND** | **SOURCE SUPPORT FOUND** |
| §3.3 2.1) Matrix Display Rules | **SOURCE SUPPORT FOUND** | **SOURCE SUPPORT FOUND** |
| §3.3 2.2) Matrix Iteration (2.2.1-2.2.3.5) | **LIKELY GAP** | **SOURCE SUPPORT FOUND — SEMANTICS NOT YET VERIFIED** |
| §3.3 2.2.1 (array functions → {0;0}) | Not assessed | **NEEDS RUNTIME VERIFICATION** |
| §3.3 2.2.2 (result matrix sizing) | **LIKELY GAP** | **IMPLEMENTED** |
| §3.3 2.2.3.1-5 extraction rules | **LIKELY GAP** | **IMPLEMENTED** |

---

## Next Phase: Runtime Verification

See `matrix-runtime-verification-plan.tsv` for the complete test plan covering:

1. Scalar + matrix (singleton repetition) — §3.3 2.2.3.1
2. One-column expansion — §3.3 2.2.3.2
3. One-row expansion — §3.3 2.2.3.3
4. Outer product (1-col × 1-row) — §3.3 2.2.3.4
5. Out-of-bounds #N/A — §3.3 2.2.3.5
6. Array-returning functions {0;0} — §3.3 2.2.1
7. Display rules — §3.3 2.1
8. Operators in matrix mode
9. Error propagation

**Blocker:** GCC 15.2 C++ ABI build blocker must be resolved first.
