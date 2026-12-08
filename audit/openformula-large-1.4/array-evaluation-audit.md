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

# Array Evaluation Audit — Large Group

## 1. Array Representation

### 1.1 ScMatrix Class

**Source:** `main/sc/source/core/tool/scmatrix.cxx` / `scmatrix.hxx`

| Aspect | Implementation | Notes |
|---|---|---|
| Storage | `double_complex` array (`Num` in `Complex` class) | Actually `ScMatrixValue` union: double, string, boolean, error |
| Dimensions | `nColCount`, `nRowCount` (SCSIZE) | Dynamic resizing via `Resize()` |
| Element types | Double, String, Boolean, Error, Empty | `ScMatValType` enum |
| Memory management | Reference counted (`ScMatrixRef`) | `IMPL_FIXEDMEMPOOL_NEWDEL` |

### 1.2 Matrix Token

**Source:** `main/sc/source/core/tool/token.cxx:849`

```cpp
const ScMatrix* ScMatrixToken::GetMatrix() const { return pMatrix; }
```

- `ScMatrixToken` holds `ScMatrixRef pMatrix`
- Created via `ScTokenArray::AddMatrix()` from `svMatrix` stack type

### 1.3 Stack Representation

**Source:** `main/sc/source/core/tool/interpr4.cxx:1918-1937`

```cpp
case svMatrix:
{
    ScMatrixRef pMat = PopMatrix();
    if (!pMat) nVal = 0.0;
    else if (!pJumpMatrix) nVal = pMat->GetDouble(0);
    else ... // array formula context
}
```

---

## 2. Array Evaluation

### 2.1 Scalar Context (Implicit Intersection)

When an array is used in scalar context:

1. `GetDouble()` on `svMatrix` returns `pMat->GetDouble(0)` (first element)
2. If `pJumpMatrix` exists (array formula), uses position-dependent element

### 2.2 Array Formula Context

**Source:** `main/sc/source/core/tool/interpr1.cxx` / `interpr5.cxx`

- `pJumpMatrix` tracks current position in array formula
- `ScInterpreter::ScMatEval()` / similar functions handle array operations
- Matrix functions: `ScMatDet()` (MDETERM), `ScMatInv()` (MINVERSE), `ScMatMul()` (MMULT), `ScMatTrans()` (TRANSPOSE)

### 2.3 Element-wise Operations

| Operation | Source | Behavior |
|---|---|---|
| Addition/Subtraction | `interpr5.cxx` | Element-wise via `ScMatrix::MatAdd()` |
| Multiplication | `interpr5.cxx` | Matrix multiplication via `ScMatrix::MatMul()` |
| Division | `interpr5.cxx` | Element-wise or matrix inverse |
| Comparison | `interpr1.cxx` | Element-wise via `ScMatrix::Compare*()` |

---

## 3. Dimensions and Broadcasting

### 3.1 Current Behavior

| Scenario | AOO Behavior | ODF 1.4 Expectation |
|---|---|---|
| Matrix + Scalar | Element-wise (scalar added to each) | **UNVERIFIED** |
| Matrix + Matrix (same dim) | Element-wise | **SOURCE SUPPORT FOUND** |
| Matrix + Matrix (diff dim) | Error / truncation | **LIKELY DEVIATION** |
| Scalar expansion in array formula | **LIKELY GAP** | ODF 1.4 §3.3 requires broadcasting |

### 3.2 Missing Broadcasting Logic

ODF 1.4 §3.3 (Non-Scalar Evaluation) requires:

- Scalar + Array → Array (scalar broadcast)
- Array + Scalar → Array (scalar broadcast)
- 1×N + M×1 → M×N (outer product style)

**Source Evidence:** No explicit broadcasting logic found in `ScMatrix` or interpreter. Matrix operations check dimension compatibility and error on mismatch.

---

## 4. Inline Arrays (§5.13, §7.2, §7.3)

### 4.1 Constant Arrays (§7.2)

**Parser:** `FormulaCompiler::Array()` in `FormulaCompiler.cxx`

- Parses `{ ... }` with `;` row separator, `|` column separator
- Creates `ocArrayOpen/Close/RowSep/ColSep` tokens
- Elements must be constants (numbers, strings, logical, errors)

**Evaluation:** Creates `ScMatrix` at parse time or evaluation time?

**Gap:** No clear evidence of constant array creation at parse time vs evaluation time. The tokens are `svSep` type, not a dedicated array token.

### 4.2 Non-Constant Arrays (§7.3)

ODF 1.4 §7.3 allows expressions, references, function calls inside `{}`.

**Source Evidence:** No evidence of expression evaluation inside array literals. The parser treats array elements as factors but the evaluation path is unclear.

**LIKELY ODF DEVIATION** — Non-constant inline arrays (§7.3) not supported.

---

## 5. Array Persistence and Round-Trip

### 5.1 ODS Save/Load

**Source:** `main/sc/source/filter/ods/` / `main/sc/source/filter/`

- `ScMatrix` has `Store()` / `Load()` methods
- Formula cells with array formulas save matrix range

### 5.2 Inline Array Serialization

**Gap:** Inline arrays in formula text — are they saved as `{...}` text or expanded?

---

## 6. Key Gaps Summary

| Area | Classification | Details |
|---|---|---|
| Scalar broadcasting | **LIKELY ODF DEVIATION** | No broadcasting logic for scalar + array |
| Dimension mismatch handling | **SOURCE SUPPORT FOUND** | Errors on mismatch (correct per ODF) |
| Non-constant inline arrays | **LIKELY ODF DEVIATION** | §7.3 not supported |
| Nested arrays | **LIKELY ODF DEVIATION** | No nested array parsing |
| References in arrays | **LIKELY ODF DEVIATION** | No reference handling in literals |
| Dynamic arrays (spill) | **NOT IMPLEMENTED** | ODF 1.4 doesn't require, but Excel compatible |
| Array formula recalc | **SOURCE SUPPORT FOUND** | Standard recalc chain |
| Inline array round-trip | **UNVERIFIED** | Requires ODS test |

---

## 7. Proposed Test Cases

| ID | Formula | Expected | ODF Section |
|---|---|---|---|
| ARR.01 | `=A1:A3+1` | Array {A1+1, A2+1, A3+1} | §3.3 |
| ARR.02 | `={1,2,3}+{4,5,6}` | {5,7,9} | §3.3 |
| ARR.03 | `={1,2;3,4}*{2,2;2,2}` | {2,4;6,8} | §3.3 |
| ARR.03 | `=MMULT({1,2};{3;4})` | 11 | §6.5.4 |
| ARR.04 | `=MINVERSE({4,3;3,2})` | {-2,3;3,-4} | §6.5.3 |
| ARR.05 | `={1,2;3,4}+5` | {6,7;8,9} (broadcast) | §3.3 |
| ARR.06 | `={1,2}+{3,4,5}` | Error (dimension) | §3.3 |
| ARR.07 | `={A1,A2;B1,B2}` | Array of ref values | §5.13 |
| ARR.08 | `={1+2,3;4,5}` | {3,3;4,5} (§7.3) | §7.3 |
| ARR.09 | `={1,{2,3};4,5}` | Error (nested) | §5.13 |

---

## 8. Files to Inspect for Full Audit

- `main/sc/source/core/tool/scmatrix.cxx` — Full matrix implementation
- `main/sc/source/core/tool/interpr5.cxx` — Matrix operations
- `main/sc/source/core/tool/interpr1.cxx` — Array formula evaluation
- `main/formula/source/core/api/FormulaCompiler.cxx` — Array parsing
- `main/formula/source/core/api/token.cxx` — Array tokens
- `main/sc/source/filter/ods/` — ODS array persistence
