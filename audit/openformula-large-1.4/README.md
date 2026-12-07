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

# OpenFormula 1.4 Large Group Semantic Audit

## Baseline

- **Repository:** <https://github.com/apache/openoffice>
- **Branch:** `openformula`
- **Baseline Commit (Task Preparation):** `54855ef73184fb6173004c3b730cd372e16fff91`
- **Current HEAD:** `54855ef73184fb6173004c3b730cd372e16fff91` (matches task preparation)
- **HEAD Date:** 2026-12-06 22:39:33 -0500
- **Audit Date:** 2026-12-07

## Prior Audit Artifacts (Validated and Carried Forward)

### Small Group Audit (`odf_docs/`)

- `openformula-small-group-1.4.tsv` — 149 requirements (110 functions + syntax/limits)
- `openformula-small-group-semantic-audit.md` — Detailed semantic findings (F.1–F.4)
- `openformula-small-group-semantic-gaps.tsv` — 20 gaps identified

### Medium Group Audit (`audit/openformula-medium-1.4/`)

- **Medium-audit-report.md** — 272 functions (110 Small + 162 Additional)
- **Key Findings:**
  - CEILING/FLOOR: Optional Significance FIXED (Commit 1ec16759c1); runtime verified on 2026-12-07 on a Linux arm64 build (`CEILING.*` and `FLOOR.*` rows of `test/odf-validate/calcval-cases14.tsv`, `test/odf-validate/ceiling_rt.py`)
  - MROUND: COMPLIANT (RoundingMode_Corrected = round-half-up)
  - 2 FIXED, ~25 LIKELY DEVIATIONS, ~160 SOURCE SUPPORT ONLY, ~71 NO ISSUE
  - **Trailing empty args:** `CEILING(4.2;)` is refused by the compiler (Err:511); the spec describes an empty Significance only as `;;`, so this is not a gap
  - **Inherited Blockers:** INDEX row-vector, COUNTA/COUNTBLANK, Basic Limits, Criteria syntax

### Recent Production Changes (Post-Medium Audit)

- **Commit 1ec16759c1:** CEILING/FLOOR interpreter fix — `MustHaveParamCount(1,3)` with sign-dependent default
- **Commit 54855ef731:** Medium audit artifacts added

## Audit Scope

Per ODF 1.4 Part 4 §2.3.4, **Large Group** = Medium Group + additional requirements:

1. **Syntax:** Inline Arrays (§5.13), Automatic Intersection (§5.10.6), External Named Expressions (§5.11)
2. **Types:** Complex Numbers (§4.4), Non-Scalar Evaluation (§3.3)
3. **Functions:** Additional Large-only functions per §2.3.4 normative list
4. **Inherited:** All Small + Medium requirements (272 functions) + reference union `~` + multi-area reference evaluation

## Methodology

1. **Source-level static inspection only** — no builds, no runtime execution
2. **Trace each requirement** from ODF spec to AOO implementation:
   - Parser/resource registration
   - Opcode mapping
   - Interpreter implementation or Analysis AddIn registration
   - Parameter handling, type conversions, error handling
   - Existing tests and help documentation
3. **Classify findings** per required categories:
   - `CONFIRMED ODF DEVIATION`
   - `LIKELY ODF DEVIATION — NEEDS RUNTIME CONFIRMATION`
   - `SOURCE SUPPORT FOUND — SEMANTICS NOT YET VERIFIED`
   - `IMPLEMENTATION-DEFINED`
   - `UNSPECIFIED BY ODF`
   - `NO ISSUE FOUND`
   - `NOT IMPLEMENTED`
   - `INHERITED SMALL/MEDIUM REQUIREMENT`
4. **Reconcile with prior audits** — Large conformance depends on Small + Medium
5. **No production modifications** — audit artifacts only

## Limitations

- No AOO build tree available (GCC 15.2 C++ ABI incompatibility with `libsot.so`)
- Runtime semantic verification blocked (exception: the CEILING/FLOOR change, verified on 2026-12-07 on a Linux arm64 build)
- No source inspection of other office suites per constraints
- Implementation-defined behavior documented but not treated as defect
- Legacy compatibility behavior (e.g., INDEX row-vector) noted as known deviation

## Normative References

- OASIS Open Document Format for Office Applications (OpenDocument) Version 1.4, Part 4: Recalculated Formula (OpenFormula) Format
- Key sections: §2.3.1–2.3.4 (Conformance), §3.3 (Non-Scalar), §4.4 (Complex), §5.10.6 (Auto Intersection), §5.11 (Named Expressions), §5.13 (Inline Arrays), §6.8 (Complex Functions), §7.2–7.3 (Inline Arrays)

## Deliverables (Under `audit/openformula-large-1.4/`)

1. `README.md` — This file
2. `large-function-inventory.tsv` — Exact normative Large Group function list with source tracing
3. `large-syntax-type-inventory.tsv` — Syntax/type/evaluation feature inventory
4. `large-semantic-cases.tsv` — Proposed regression cases
5. `array-evaluation-audit.md` — Array evaluation, dimensions, broadcasting, gaps
6. `complex-number-audit.md` — Complex type, arithmetic, functions, edge cases
7. `names-and-intersection-audit.md` — Auto intersection, external names, sheet-local names
8. `coverage-summary.md` — Coverage by feature/family, test status, inherited issues
9. `large-audit-report.md` — Executive summary, deviations, recommendations
