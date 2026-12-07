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

# Reference Union Operator (`~`) and Multi-Area Reference Audit

## Phase 4 — Medium Group Requirement

ODF 1.4 §2.3.3 Medium Group requires support for the reference union operator `~` and multi-area reference evaluation.

---

## 1. Parser Recognition

### 1.1 Source Locations

- **Token recognition:** `main/sc/source/core/tool/compiler.cxx` — `NextNewToken()` and `CompileString()`
- **Opcode:** `SC_OPCODE_UNION` (55) / `ocUnion`
- **Resource mapping:** `main/formula/source/core/resource/core_resource.src:57` — `String SC_OPCODE_UNION { Text = "~" ; };`

### 1.2 Grammar Position

From `compiler.cxx` precedence hierarchy (highest to lowest):

```
ReferenceOp (! ~ :)  — RangeLine → IntersectionLine → RangeLine → UnionLine
```

The `~` operator is at the **lowest precedence** of reference operators (below `:` range and `!` intersection).

### 1.3 Token Creation

In `compiler.cxx`, the union operator creates a `svRefList` token (reference list) that can hold multiple `ScRange` areas.

---

## 2. Interpreter Implementation

### 2.1 ScUnionFunc()

**Location:** `main/sc/source/core/tool/interpr1.cxx` (search for `ScUnionFunc`)

```
void ScInterpreter::ScUnionFunc()
{
    // Pops two references, combines into svRefList
    // Handles: single ref + single ref, range + range, ref + range, ref list + ref/range
    // Preserves order: left operand areas first, then right operand areas
}
```

### 2.2 ScMultiArea()

**Location:** `main/sc/source/core/tool/interpr1.cxx` (search for `ScMultiArea`)

Handles evaluation of `svRefList` tokens in functions that accept reference lists.

### 2.3 svRefList Handling

The `svRefList` stack type represents a list of `ScRange` objects. Used by:

- `ScUnionFunc()` — creates union
- `ScRangeFunc()` — `:` operator
- `ScIntersect()` — `!` operator
- Functions accepting ReferenceList: SUM, AVERAGE, COUNT, etc.

---

## 3. ODF 1.4 Normative Requirements

### 3.1 Syntax (§5.8, §5.5 Table 1)

- `ReferenceOp ::= '!' | ':' | '~'`
- Precedence: `!` > `:` > `~`
- Left-associative

### 3.2 Semantics (§6.4.13)

- `Reference1 ~ Reference2` produces a **reference list** (multi-area reference)
- Areas are combined in order (left to right)
- Duplicate cells are NOT removed (union is not a set union)
- Overlapping areas are preserved as separate areas
- Cross-sheet references allowed if both references are on same sheet (or 3D references)

### 3.3 Function Behavior with Reference Lists

Functions that accept `ReferenceList` (per §6.3.12):

- Iterate over each area in order
- Apply function to each area
- Combine results per function semantics (e.g., SUM adds all areas)

---

## 4. Audit of Required Behaviors

### 4.1 Test Cases to Verify

| Case | Formula | Expected Behavior | AOO Status |
|---|---|---|---|
| Basic union | `SUM(A1:A2~C1:C2)` | Sum of A1:A2 + C1:C2 | **SOURCE SUPPORT FOUND** |
| AREAS | `AREAS(A1:A2~C1:C2)` | Returns 2 (two areas) | **SOURCE SUPPORT FOUND** |
| INDEX | `INDEX(A1:B2~D1:E2; 1; 1; 1)` | First area, row 1, col 1 | **NEEDS VERIFICATION** |
| Overlapping | `SUM(A1:C3~B2:D4)` | Overlap cells counted twice | **NEEDS VERIFICATION** |
| Cross-sheet | `SUM(Sheet1.A1:A2~Sheet1.C1:C2)` | Same sheet: works | **NEEDS VERIFICATION** |
| Cross-sheet diff | `SUM(Sheet1.A1:A2~Sheet2.A1:A2)` | Different sheets: Error or 3D ref | **NEEDS VERIFICATION** |
| Nested union | `SUM(A1:A2~B1:B2~C1:C2)` | Three areas combined left-assoc | **NEEDS VERIFICATION** |
| Union with range | `SUM(A1:A2~B1:C3)` | Range + union | **NEEDS VERIFICATION** |
| Union with intersection | `SUM(A1:C3!B2:D4~E1:E2)` | Intersection then union | **NEEDS VERIFICATION** |

### 4.2 Source Evidence for Basic Support

| Requirement | Source Location | Evidence |
|---|---|---|
| Parser recognizes `~` | `compiler.cxx` UnionLine grammar | Creates `ocUnion` opcode |
| Opcode defined | `compiler.hrc:199` `opcode.hxx:190` | `SC_OPCODE_UNION = 55` |
| Interpreter implements union | `interpr1.cxx:ScUnionFunc()` | Combines two refs into `svRefList` |
| `svRefList` type exists | `interpre.hxx` stack type enum | `svRefList` = reference list |
| Functions accept ref lists | `interpr1.cxx` various `Sc*()` | Many functions iterate `svRefList` |
| Resource mapping | `core_resource.src:57` | `"~"` → `SC_OPCODE_UNION` |

### 4.3 Gaps / Unverified Areas

| Area | Gap Description | Confidence |
|---|---|---|
| Duplicate/overlapping handling | Does AOO preserve overlapping cells or deduplicate? | UNKNOWN — needs runtime |
| Cross-sheet union | Are cross-sheet unions allowed? ODF says same sheet only for 2D refs | UNKNOWN |
| Order preservation | Left-to-right order guaranteed? | LIKELY (source shows left then right) |
| Error propagation | If one area errors, does function error? | UNKNOWN |
| Empty areas | How are empty ranges in union handled? | UNKNOWN |
| INDEX with multi-area | AreaNumber parameter (4th arg) support? | UNKNOWN |
| SUBTOTAL with union | Function 103 (COUNTA) etc. on union? | UNKNOWN |

---

## 5. Implementation-Defined Behaviors

Per ODF 1.4 §2.3.2.B, the reference union operator is **optional for Small Group** but **required for Medium Group**. AOO implements it.

### 5.1 Known AOO Behaviors (Source-Level)

- `svRefList` stores `ScRange` objects in a dynamic array
- `ScUnionFunc()` appends right operand ranges to left operand ranges
- No deduplication of overlapping ranges (preserves all areas)
- Order: left operand areas first, then right operand areas

### 5.2 Functions Known to Handle `svRefList`

From `interpr1.cxx` scan:

- `ScSum()`, `ScAverage()`, `ScCount()`, `ScCount2()`, `ScMin()`, `ScMax()`
- `ScProduct()`, `ScStDev()`, `ScStDevP()`, `ScVar()`, `ScVarP()`
- `ScDBSum()`, `ScDBCount()`, `ScDBAverage()`, etc. (database functions)
- `ScSubTotal()` — function 103 (COUNTA), etc.
- `ScAreas()` — returns count of areas
- `ScIndex()` — handles AreaNumber parameter

---

## 6. Conformance Classification

| Requirement | Classification | Evidence |
|---|---|---|
| Parser recognizes `~` | **SOURCE SUPPORT FOUND** | `compiler.cxx` grammar, `ocUnion` opcode |
| Opcode mapping | **SOURCE SUPPORT FOUND** | `compiler.hrc`, `core_resource.src` |
| Interpreter creates ref list | **SOURCE SUPPORT FOUND** | `ScUnionFunc()` in `interpr1.cxx` |
| `svRefList` stack type | **SOURCE SUPPORT FOUND** | `interpre.hxx` |
| Functions iterate ref lists | **SOURCE SUPPORT FOUND — SEMANTICS NOT YET VERIFIED** | Multiple `Sc*()` functions handle `svRefList` |
| Duplicate preservation | **SOURCE SUPPORT FOUND — SEMANTICS NOT YET VERIFIED** | Source appends ranges without dedup |
| Order preservation | **SOURCE SUPPORT FOUND — SEMANTICS NOT YET VERIFIED** | Source appends left then right |
| Cross-sheet behavior | **SOURCE SUPPORT FOUND — SEMANTICS NOT YET VERIFIED** | No explicit cross-sheet check in `ScUnionFunc` |
| INDEX AreaNumber | **SOURCE SUPPORT FOUND — SEMANTICS NOT YET VERIFIED** | `ScIndex()` has `nArea` parameter |
| SUBTOTAL with union | **SOURCE SUPPORT FOUND — SEMANTICS NOT YET VERIFIED** | `ScSubTotal()` iterates ref list |

---

## 7. Recommended Regression Tests (Proposed)

| ID | Formula | Expected | ODF Section |
|---|---|---|---|
| MG.REF.UNION.01 | `=SUM(A1:A2~C1:C2)` | Sum of both ranges | §6.4.13, §6.16.61 |
| MG.REF.UNION.02 | `=AREAS(A1:A2~C1:C2)` | 2 | §6.13.6 |
| MG.REF.UNION.03 | `=INDEX(A1:B2~D1:E2;1;1;2)` | Value at D1 (2nd area) | §6.14.6 |
| MG.REF.UNION.04 | `=SUM(A1:C3~B2:D4)` | Overlap cells counted twice | §6.4.13 |
| MG.REF.UNION.05 | `=SUM(Sheet1.A1:A2~Sheet1.C1:C2)` | Sum of both ranges | §6.4.13 |
| MG.REF.UNION.06 | `=SUM(A1:A2~B1:B2~C1:C2)` | Three areas, left-assoc | §5.5 Table 1 |
| MG.REF.UNION.07 | `=SUM(A1:C3!B2:D4~E1:E2)` | Intersection then union | §5.5 Table 1 |

---

## 8. Next Steps

1. **Runtime verification** required for all "SEMANTICS NOT YET VERIFIED" items
2. **Cross-sheet union** behavior needs explicit test (ODF may restrict to same sheet)
3. **Error handling** for mixed valid/invalid areas in union
4. **Performance** — large reference lists (many areas) handling
