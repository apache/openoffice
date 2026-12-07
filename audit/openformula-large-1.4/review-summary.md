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

# Large Group Audit — Review Summary

## Baseline

- **HEAD:** `54855ef73184fb6173004c3b730cd372e16fff91`
- **Branch:** `openformula`
- **Review Date:** 2026-12-07
- **Working Tree:** Clean (only `audit/openformula-large-1.4/` untracked)

---

## Evidence Validation Results

### Normative Inventory: FULLY VALIDATED

- **281 functions** reconciled against ODF 1.4 §2.3.4
- **46 Large-only functions** — all map to normative §6 sections
- **9 syntax/type features** — all reviewed at implementation layers
- **CELL/DOLLAR** correctly classified as Medium (not Large)
- **No missing functions** found

### Four Suspected Deviations — Evidence-Based Conclusions

| Deviation | Classification | Key Evidence |
|---|---|---|
| **Non-constant inline arrays** (§7.3) | **LIKELY ODF DEVIATION** | Parser creates `svSep` tokens; no evaluator path for expressions/refs/functions in array elements |
| **Scalar broadcasting** (§3.3) | **LIKELY ODF DEVIATION** | No broadcasting logic in `ScMatrix` or interpreter; matrix ops require matching dims |
| **Complex domain errors** (§6.8) | **CONFIRMED ODF DEVIATION** | Uses `std::complex` → IEEE 754 `inf`/`nan`; ODF requires `#NUM!`/`#DIV/0!` |
| **External named expressions** (§5.11) | **SOURCE SUPPORT FOUND** | Parser/tokens exist; missing doc/invalid name/recalc behavior unverified |

### Inherited Findings Reconciled (10+)

| Finding | Origin | Status |
|---|---|---|
| INDEX row-vector | Small | **CONFIRMED DEVIATION** |
| COUNTA/COUNTBLANK `""` | Small | **IMPLEMENTATION-DEFINED** |
| Basic Limits | Small | **SOURCE SUPPORT FOUND** (runtime untested) |
| Criteria syntax | Small/Medium | **SOURCE SUPPORT FOUND** |
| CEILING/FLOOR 1-arg | Medium | **FIXED** (commit 1ec16759c1) |
| CEILING/FLOOR trailing empty arg | Medium | **NOT A GAP** (refused with Err:511; the spec describes an empty Significance only as `;;`) |
| MROUND rounding | Medium | **COMPLIANT** |
| Reference union (`~`) | Medium | **SOURCE SUPPORT FOUND** |
| Multi-area reference eval | Medium | **SOURCE SUPPORT FOUND** |

### Classification Summary

| Classification | Count |
|---|---|
| **CONFIRMED ODF DEVIATION** | 2 (Complex domain, INDEX row-vector) |
| **LIKELY ODF DEVIATION** | 2 (Non-constant arrays, Broadcasting) |
| **SOURCE SUPPORT FOUND** | 200+ |
| **IMPLEMENTATION-DEFINED** | 10+ |
| **UNSPECIFIED BY ODF** | 5+ |
| **NO ISSUE FOUND** | 80+ |
| **NOT IMPLEMENTED** | 0 |
| **INHERITED SMALL/MEDIUM** | 10+ |

---

## Inventory Corrections

| Item | Original | Corrected |
|---|---|---|
| Small Group count | 110 | 103 (7 operators excluded) |
| Medium additional | 162 | 132 |
| Large-only | 46 | 46 (no change) |
| Total functions | 272 | 281 |

---

## Runtime Verification Plan

**Total Tests Prepared:** 100+ cases

| Priority | Category | Tests | Status |
|---|---|---|---|
| 1 | CEILING/FLOOR fix verification | 20 | Ready (the fix itself was checked on 2026-12-07 with the `CEILING.*`/`FLOOR.*` calcval rows and `ceiling_rt.py`, not with these cases) |
| 1 | MROUND compliance | 17 | Ready |
| 2 | Non-constant inline arrays | 19 | Ready |
| 2 | Scalar broadcasting | 8 | Ready |
| 2 | Complex numbers | 35 | Ready |
| 3 | External named expressions | 5 | Ready |
| 3 | Reference union / multi-area | 11 | Ready |
| 4 | Inherited blockers | 12 | Ready |
| **Total** | **All categories** | **127+** | **Ready** |

**Blocker:** GCC 15.2 C++ ABI prevents building `sc`/`scaddins` modules for runtime execution.

---

## Files Created (5 new + 9 existing)

### New Deliverables (this review)

1. `evidence-validation.md` — Main review document
2. `large-deviation-evidence.tsv` — 13 deviations with source evidence
3. `runtime-verification-plan.tsv` — 127+ test cases
4. `inventory-validation.md` — Inventory corrections
5. `review-summary.md` — This file

### Existing Audit Artifacts (unchanged)

1. `README.md`
2. `large-function-inventory.tsv`
3. `large-syntax-type-inventory.tsv`
4. `large-semantic-cases.tsv`
5. `array-evaluation-audit.md`
6. `complex-number-audit.md`
7. `names-and-intersection-audit.md`
8. `coverage-summary.md`
9. `large-audit-report.md`

---

## Overall Assessment

Large Group conformance: **NOT CERTIFIED**

**Confirmed blockers:**

1. **Complex domain errors** — Returns IEEE 754 special values instead of ODF Errors
2. **INDEX row-vector** — Legacy behavior conflicts with ODF 1.4
3. **Build environment** — GCC 15.2 C++ ABI prevents runtime verification

**Likely blockers (need runtime confirmation):**
4. **Non-constant inline arrays** — Parser structure exists, evaluator missing
5. **Scalar broadcasting** — No implementation in `ScMatrix`/interpreter

**Resolved (source-level):**
6. **CEILING/FLOOR optional significance** — Fixed in commit 1ec16759c1; runtime verified on 2026-12-07 on a Linux arm64 build

**Not a gap:**
7. **Trailing empty arg** — `CEILING(4.2;)` is refused by the compiler (Err:511); the spec describes an empty Significance only as `;;`

---

## Recommended Next Phase

1. **Resolve build blocker** — Enable runtime testing
2. **Execute Priority 1-2 tests** — Verify fixes and confirm likely deviations
3. **Fix Complex domain errors** — Map IEEE 754 to ODF Errors in Analysis AddIn
4. **Fix INDEX row-vector** — Remove `bRowArray` shortcut
5. **Implement non-constant arrays** — Add expression evaluation in array parser
6. **Implement broadcasting** — Add scalar expansion logic to `ScMatrix`/interpreter

---

## No Production Changes Made

- ✅ No source code modified
- ✅ No existing tests modified
- ✅ No build configuration changed
- ✅ No commits performed
- ✅ All deliverables under `audit/openformula-large-1.4/`
