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

# Inline Arrays — Normative Review (ODF 1.4 §5.13)

## Baseline

- **HEAD:** `54855ef73184fb6173004c3b730cd372e16fff91`
- **Branch:** `openformula`
- **Date:** 2026-12-07

## Normative Requirement (ODF 1.4 §5.13)

> **Inline Arrays**
>
> Inline arrays are enclosed with curly braces. Inside, they contain one or more rows, with each row separated by a row separator:
>
> ```
> Array ::= '{' MatrixRow ( RowSeparator MatrixRow )* '}'
> MatrixRow ::= Expression ( ';' Expression )*
> RowSeparator ::= '|'
> ```
>
> **Evaluators that support inline arrays shall accept a matrix with one or more rows, each with one or more columns, with the same number of columns in each row, with constant values for each expression.**
>
> Evaluators that do not support inline arrays, or cannot support a particular use permitted by this syntax, should compute an Error value for such arrays. An inline array is of type Array.
>
> **Note:** Expression authors should be aware that use of Expression other than constant Number or constant String may impair interoperability.

### Key Normative Points

| Requirement | Text | Classification |
|---|---|---|
| **Mandatory** | "with constant values for each expression" | **Constant Number or constant String** |
| **Permissive** | "Evaluators may implement other Errors" | Other error types allowed |
| **Advisory** | "Expression other than constant Number or constant String may impair interoperability" | Non-constant = interoperability risk, not required |

**Critical Distinction:** The normative "shall" applies to **constant values only**. The note warns that non-constant expressions "may impair interoperability" — this is an interoperability warning, not a conformance requirement.

## AOO Source Implementation

### Parser/Compiler Support

| Component | Source | Behavior |
|---|---|---|
| Lexer | `compiler.cxx:2532-2535` | Recognizes `;` (col sep) and `\|` (row sep) as `ocArrayColSep`/`ocArrayRowSep` |
| Token creation | `token.cxx:1193-1197` | `ocArrayOpen/Close/RowSep/ColSep` → `svSep` tokens |
| Nested array check | `compiler.cxx:3884-3885` | `errNestedArray` error if nested `{` inside array |
| Empty element handling | `compiler.cxx:3927-3930` | Inserts `FormulaMissingToken` for empty elements |

### Evaluator — `MergeArray()` in `token.cxx:1423-1597`

#### Validation Phase (lines 1433-1538)

| Token Type | Allowed? | Source Line |
|---|---|---|
| `svDouble` (Number) | ✅ | 1445-1448 |
| `svString` (String) | ✅ | 1445-1448 |
| `ocMissing` (empty) | ✅ | 1452-1460 |
| `ocTrue` / `ocFalse` | ✅ | 1452-1460 |
| `svSingleRef` / `svDoubleRef` | ❌ | 1445-1448 |
| `svError` | ❌ | 1445-1448 |
| Nested array (`ocArrayOpen` inside) | ❌ | 1444-1448 |
| Functions (`ocFunc`/`ocCall`) | ❌ | 1534-1536 |
| Operators (except unary +/-, spaces) | ❌ | 1534-1536 |

**Key Source Evidence (lines 1444-1448):**

```cpp
// no references or nested arrays
if ( t->GetType() != svDouble  && t->GetType() != svString )
{
    return NULL;  // Rejects everything except Number and String
}
```

**Key Source Evidence (line 1534-1536):**

```cpp
default :
    // no functions or operators
    return NULL;  // Rejects functions, operators, references
```

#### Construction Phase (lines 1546-1596)

| Element Type | Stored As | Source Line |
|---|---|---|
| `svDouble` | `PutDouble()` | 1553-1556 |
| `svString` | `PutString()` | 1558-1560 |
| `ocMissing` | `PutEmpty()` | 1564-1566 |
| `ocTrue` | `PutBoolean(true)` | 1568-1570 |
| `ocFalse` | `PutBoolean(false)` | 1572-1574 |

**Note:** The construction phase accepts more types than validation, but validation already filtered out non-constants.

---

## Compliance Assessment

### ODF 1.4 §5.13 Mandatory Requirement

> "Evaluators that support inline arrays **shall accept a matrix with one or more rows, each with one or more columns, with the same number of columns in each row, with constant values for each expression.**"

| AOO Behavior | ODF Requirement | Compliance |
|---|---|---|
| Constant Numbers | "constant Number" | ✅ **COMPLIANT** |
| Constant Strings | "constant String" | ✅ **COMPLIANT** |
| Empty elements | Not specified | ✅ **EXCEEDS** (explicit `ocMissing` support) |
| Boolean constants | Not specified | ✅ **EXCEEDS** (explicit `ocTrue`/`ocFalse`) |
| Rejects references | Not required | ✅ **COMPLIANT** (correctly rejects non-constants) |
| Rejects nested arrays | Not required | ✅ **COMPLIANT** |
| Rejects functions/expressions | "constant values for each expression" | ✅ **COMPLIANT** (correctly rejects non-constants) |

### ODF 1.4 §5.13 Note

> "Expression authors should be aware that use of **Expression other than constant Number or constant String may impair interoperability.**"

**Interpretation:** This is an **interoperability warning**, not a conformance requirement. AOO's rejection of non-constant expressions is **consistent with the note's intent** — it avoids the interoperability impairment by not supporting them.

---

## Reassessment of Prior Finding

### Prior Audit Claim (Medium/Large Audit)

> **Non-constant inline arrays** (§7.3) — **LIKELY ODF DEVIATION**
> "No evidence of expression evaluation within array elements"

### **Corrected Assessment**

| Prior Classification | Corrected Classification | Reason |
|---|---|---|
| **LIKELY ODF DEVIATION** | **NO ISSUE FOUND** | AOO correctly implements the §5.13 mandatory requirement (constant values only). The rejection of non-constant expressions is **conformant**, not a deviation. |

**Reasoning:**

1. §5.13 normative "shall" applies **only to constant values** (Number/String)
2. The note explicitly warns that non-constant expressions "may impair interoperability" — this is an interoperability advisory, not a conformance requirement
3. AOO's implementation **exceeds the minimum** by also supporting empty elements and boolean constants
4. AOO's rejection of non-constant elements is **conformant behavior**, not a deviation

---

## Test Cases (Per §5.13)

| Test ID | Formula | Expected | ODF Basis |
|---|---|---|---|
| IA-001 | `={1,2;3,4}` | 2×2 matrix | §5.13 constant Number |
| IA-002 | `={"a","b";"c","d"}` | 2×2 matrix | §5.13 constant String |
| IA-003 | `={1\|2\|3}` | 1×3 matrix | §5.13 row vector |
| IA-004 | `={1;2;3}` | 3×1 matrix | §5.13 column vector |
| IA-004 | `={,2;3,}` | matrix with empty | Exceeds minimum |
| IA-005 | `={TRUE,FALSE;FALSE,TRUE}` | logical matrix | Exceeds minimum |
| IA-006 | `={1+2,3;4,5}` | **Error** | §5.13 rejects non-constant |
| IA-007 | `={A1,A2;B1,B2}` | **Error** | §5.13 rejects references |
| IA-008 | `={SUM(A1:A3),2;3,4}` | **Error** | §5.13 rejects functions |
| IA-009 | `={1,{2,3};4,5}` | **Error** | Nested arrays rejected |

---

## Summary

| Aspect | Prior Assessment | **Corrected** |
|---|---|---|
| Non-constant inline arrays | **LIKELY ODF DEVIATION** | **NO ISSUE FOUND** |
| Reason | "No expression evaluation in literals" | **Correctly implements §5.13 mandatory requirement** (constant values only) |
| §7.3 non-constant arrays | Assumed required | **Not required** — note warns of interoperability risk |

---

## Recommendation

**No code changes needed.** AOO's inline array implementation is **conformant** with ODF 1.4 §5.13. The rejection of non-constant expressions (references, functions, nested arrays, operators) is **correct per the normative text** which mandates only constant values.

**Update:** Remove "LIKELY ODF DEVIATION" for non-constant inline arrays from `large-syntax-type-inventory.tsv` and related audit documents.
