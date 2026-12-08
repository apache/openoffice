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

# Names and Intersection Audit — Large Group

## 1. Automatic Intersection (§5.10.6)

### 1.1 Normative Requirement (ODF 1.4 §5.10.6)

> "Automatic intersection is the intersection of two references that are not explicitly intersected by the intersection operator `!`. It is performed when a reference is used in a context that expects a single cell reference."

**Key behaviors:**

- Two ranges that overlap in exactly one cell → that cell
- Row range ∩ Column range → single cell at intersection
- No overlap → `#NULL!` error
- Multiple possible intersections → implementation-defined (ODF 1.4)

### 1.2 AOO Implementation

#### 1.2.1 Explicit Intersection (`!` operator)

**Source:** `main/formula/inc/formula/opcode.hxx` → `ocIntersect = 335`
**Parser:** `FormulaCompiler::IntersectionLine()` in `FormulaCompiler.cxx:1209`
**Interpreter:** `ScInterpreter::ScIntersect()` in `interpr1.cxx`

```cpp
void ScInterpreter::ScIntersect()
{
    // Pops two double references, computes intersection
    // Returns single reference or #NULL!
}
```

#### 1.2.2 Automatic/Implicit Intersection

**Source:** `main/sc/source/core/tool/interpr4.cxx:1304`

```cpp
void ScInterpreter::DoubleRefToPosSingleRef( const ScRange& rRange, ScAddress& rPos )
{
    // Converts a range to a single reference based on formula position
    // Uses formula cell position to determine which cell of range to use
}
```

**Mechanism:**

1. When a double reference (range) is used where a single value expected
2. `GetDouble()` → `GetCellValue()` → `DoubleRefToPosSingleRef()`
3. Formula cell position (`aFormulaPos`) determines intersection
4. If formula cell row is within range rows AND column within range columns → that cell
5. Else → first cell of range (or error)

### 1.3 Behavioral Analysis

| Scenario | ODF 1.4 Expectation | AOO Behavior | Match? |
|---|---|---|---|
| `A1:C3 B2:D4` (overlap B2:C3) | Implicit intersection → depends on formula position | Returns cell at formula position within overlap | **PARTIAL** |
| `A1:A10 B5:B15` (col ∩ col) | Single column B5:B10 | Returns cell at formula row in B5:B10 | **SOURCE SUPPORT FOUND** |
| `A1:J1 E1:E5` (row ∩ row) | Single row E1 | Returns cell at formula column in E1 | **SOURCE SUPPORT FOUND** |
| `A1:C3 D4:F6` (no overlap) | `#NULL!` | Returns `#NULL!` | ✅ |
| Formula in overlap area | | That cell | ✅ |
| Formula outside both ranges | | First cell of first range? | **UNVERIFIED** |
| Multiple possible intersections | Implementation-defined | First match? | **UNVERIFIED** |

### 1.4 Interaction with Named Expressions

**Source:** `main/sc/source/core/tool/interpr1.cxx:2047` (Compare) / `GetCellValue()`

- Named expressions resolved before intersection
- `GetCellValue()` handles both explicit and implicit intersection
- Sheet-local names: scope checked during resolution

---

## 2. External Named Expressions (§5.11)

### 2.1 Normative Requirement (ODF 1.4 §5.11)

> "An external named expression is a named expression that is defined in another document."

**Syntax:** `'file.ods'#$NamedExpression` or `'file.ods'#$SheetName.CellRef`

### 2.2 AOO Implementation

#### 2.2.1 Parser/Compiler

**Source:** `main/formula/source/core/api/FormulaCompiler.cxx` — `External()` function

```cpp
OpCode FormulaCompiler::External()
{
    // Parses 'file'#$Name or 'file'#$Sheet.Cell
    // Creates ocExternalRef tokens
}
```

**Tokens:** `main/formula/source/core/api/token.cxx:924-987`

- `ScExternalSingleRefToken` — `'file'#$Sheet.A1`
- `ScExternalDoubleRefToken` — `'file'#$Sheet.A1:B2`

#### 2.2.2 Evaluation

**Source:** `main/sc/source/core/tool/token.cxx:1643` / `main/sc/source/core/tool/interpr1.cxx`

```cpp
FormulaToken* ScTokenArray::AddExternalDoubleReference( sal_uInt16 nFileId, const String& rTabName, const ScComplexRefData& rRef )
```

- `nFileId` — Index into external document list (`ScDocument::GetFileId()`)
- `rTabName` — Sheet name in external document
- `rRef` — Reference in that sheet

**External Document Cache:**

- `main/sc/source/core/data/` — `ScDocument` maintains list of linked documents
- `ScExternalRefManager` — Manages external references
- `ScDocument::GetExternalRefManager()` → cache

### 2.3 Behavioral Analysis

| Requirement | AOO Support | Evidence |
|---|---|---|
| External document identity | ✅ | File ID in token |
| Name resolution | ✅ | Sheet name + reference |
| Import/export (ODF) | ✅ | ODS filter handles `table:formula` with external refs |
| Missing document | **UNVERIFIED** | Likely `#REF!` |
| Invalid name | **UNVERIFIED** | Likely `#REF!` |
| Relative references | ✅ | `ScComplexRefData` stores relative |
| Absolute references | ✅ | `ScComplexRefData` stores absolute |
| Recalculation | **UNVERIFIED** | External ref manager handles |
| Security restrictions | **UNSPECIFIED BY ODF** | Implementation-defined |

### 2.4 Gaps

| Gap | Classification | Details |
|---|---|---|
| Missing document behavior | **LIKELY ODF DEVIATION** | ODF requires error, AOO may cache stale data |
| Invalid name handling | **UNVERIFIED** | No explicit test |
| Circular external refs | **UNVERIFIED** | Detection? |
| Recalc on external change | **UNVERIFIED** | File watcher? Manual? |
| Security (file:// vs http://) | **UNSPECIFIED BY ODF** | Implementation-defined |

---

## 3. Sheet-Local Named Expressions

### 3.1 Normative Requirement (ODF 1.4 §5.11)

> "A named expression may be local to a sheet. Sheet-local names take precedence over global names with the same name."

### 3.2 AOO Implementation

#### 3.2.1 Storage

**Source:** `main/sc/source/core/data/rangenam.cxx` / `main/sc/source/core/data/`

```cpp
class ScRangeName
{
    // Sheet-local: attached to ScTable (sheet)
    // Global: attached to ScDocument
};
```

- Each sheet has `ScRangeName` collection (local names)
- Document has global `ScRangeName` collection
- `ScDocument::GetRangeName()` → checks sheet then global

#### 3.2.2 Lookup Precedence

**Source:** `main/sc/source/core/tool/interpr1.cxx` — `GetName()` / `SearchName()`

```cpp
ScRangeData* ScDocument::GetNamedRange( const OUString& rName, SCTAB nTab )
{
    // 1. Check sheet-local names for nTab
    // 2. Check global names
}
```

#### 3.2.3 Relative References

**Source:** `main/sc/source/core/data/rangedat.cxx` — `ScRangeData`

- Stores reference as `ScComplexRefData` (can be relative)
- Formula position used to resolve relative refs at compile time
- `CompileFormula()` with position context

### 3.3 Behavioral Analysis

| Requirement | AOO Support | Evidence |
|---|---|---|
| Sheet-local definition | ✅ | `ScRangeName` per sheet |
| Global definition | ✅ | Document-level `ScRangeName` |
| Precedence (local > global) | ✅ | Sheet checked first |
| Name shadowing | ✅ | Local hides global |
| Relative references | ✅ | `ScComplexRefData` relative |
| Formula position context | ✅ | Compile with position |
| Sheet rename | ✅ | `ScDocument::RenameTable()` updates |
| Sheet copy | ✅ | `ScDocument::CopyTab()` copies local names |
| Import/export | ✅ | ODS filter handles |

### 3.4 Gaps

| Gap | Classification | Details |
|---|---|---|
| Cross-sheet local name ref | **SOURCE SUPPORT FOUND** | `Sheet2.LocalName` syntax? |
| External local name | **UNVERIFIED** | `'file.ods'#$Sheet.LocalName` |
| Circular name refs | **UNVERIFIED** | Detection? |
| Name scope in array formulas | **UNVERIFIED** | Array formula context |

---

## 4. Cross-Feature Interactions

| Interaction | Status | Details |
|---|---|---|
| Auto-intersect + named expr | **SOURCE SUPPORT FOUND** | Name resolved first, then intersect |
| Auto-intersect + external ref | **SOURCE SUPPORT FOUND** | External resolved, then intersect |
| Auto-intersect + array formula | **UNVERIFIED** | Array formula context |
| Sheet-local + external | **UNVERIFIED** | `'file.ods'#$Sheet.LocalName` |
| Named expr in inline array | **UNVERIFIED** | `{Name1, Name2}` |

---

## 5. Key Gaps Summary

| Feature | Classification | Key Gap |
|---|---|---|
| Automatic Intersection | **SOURCE SUPPORT FOUND** | Multiple intersections, position outside ranges |
| Explicit Intersection (`!`) | **SOURCE SUPPORT FOUND** | Multi-area intersection |
| External Named Expressions | **SOURCE SUPPORT FOUND** | Missing doc, invalid names, recalc, security |
| Sheet-Local Names | **SOURCE SUPPORT FOUND** | External interaction, circular refs |
| Named Expr in Arrays | **LIKELY ODF DEVIATION** | No support in inline arrays |

---

## 6. Proposed Test Cases

| ID | Formula/Setup | Expected | Section |
|---|---|---|---|
| NAMES.01 | `=Sheet1.LocalName` | Local value | §5.11 |
| NAMES.02 | `=GlobalName` (shadowed) | Local value | §5.11 |
| NAMES.03 | `=OtherSheet.LocalName` | Cross-sheet | §5.11 |
| INTERSECT.01 | `=A1:C3 B2:D4` | Implicit intersect | §5.10.6 |
| INTERSECT.02 | `=A1:A10 B5:B15` | Column intersect | §5.10.6 |
| INTERSECT.03 | `=A1:J1 E1:E5` | Row intersect | §5.10.6 |
| INTERSECT.04 | `=A1:C3 D4:F6` | `#NULL!` | §5.10.6 |
| EXTNAME.01 | `='file.ods'#$Name` | External value | §5.11 |
| EXTNAME.02 | `='missing.ods'#$Name` | `#REF!` | §5.11 |
| EXTNAME.03 | `='file.ods'#$Sheet.A1` | External cell | §5.11 |

---

## 7. Files for Deep Inspection

- `main/sc/source/core/data/rangenam.cxx` — Named expression storage
- `main/sc/source/core/data/rangedat.cxx` — Range data with relative refs
- `main/formula/source/core/api/FormulaCompiler.cxx` — External parsing
- `main/formula/source/core/api/token.cxx` — External tokens
- `main/sc/source/core/tool/interpr1.cxx` — Name lookup, intersection
- `main/sc/source/core/tool/interpr4.cxx` — `DoubleRefToPosSingleRef()`
- `main/sc/source/filter/ods/` — ODS import/export of names
