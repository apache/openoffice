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

# OpenFormula 1.4 Medium Group Semantic Audit

## Baseline

- **Repository:** <https://github.com/pgiffuni/openoffice>
- **Branch:** `openformula`
- **Baseline Commit:** `6a2f74207300e1eb0c86da8d2294d74c5e8a77cb` (per audit mandate)
- **Current HEAD:** `8a34e1c650c7323fa5ff73ff0442ca2df1ef8d92` (69 commits ahead of baseline)
- **Audit Date:** 2026-12-07

## Audit Scope

This audit covers the **Medium Group** conformance requirements per ODF 1.4 Part 4 §2.3.3, which includes:

- All Small Group requirements (§2.3.2) — 110 functions, syntax, operators, basic limits
- **162 additional Medium Group functions** (272 total functions for Medium Group)
- Reference union operator (`~`) and multi-area reference evaluation
- Inline array support (`{ }`)
- Criteria syntax for database functions (§4.11.11)

## Methodology

1. **Source-level static inspection only** — no builds, no runtime execution
2. **Trace each function** from ODF specification to AOO implementation:
   - Parser/resource registration
   - Opcode mapping
   - Interpreter implementation or Analysis AddIn registration
   - Parameter handling and type conversions
   - Error handling
   - Existing tests and help documentation
3. **Classify findings** per the required categories:
   - `CONFIRMED ODF DEVIATION`
   - `LIKELY ODF DEVIATION — NEEDS RUNTIME CONFIRMATION`
   - `SOURCE SUPPORT FOUND — SEMANTICS NOT YET VERIFIED`
   - `IMPLEMENTATION-DEFINED`
   - `NO ISSUE FOUND`
4. **Reconcile with Small Group audit** — Medium conformance depends on Small Group conformance

## Limitations

- No AOO build tree available (GCC 15.2 C++ ABI incompatibility with `libsot.so`)
- Runtime semantic verification blocked — all `RUNTIME_PENDING` items from Small Group audit remain unverified
- Exception: the CEILING/FLOOR change was verified at runtime on 2026-12-07 on a Linux arm64 build (`CEILING.*` and `FLOOR.*` rows of `test/odf-validate/calcval-cases14.tsv`, and `test/odf-validate/ceiling_rt.py`)
- No source inspection or behavior reference of other office suites per constraints
- Implementation-defined behavior per ODF 1.4 is documented but not treated as a defect
- Legacy compatibility behavior (e.g., INDEX row-vector) is noted as known deviation

## Normative References

- OASIS Open Document Format for Office Applications (OpenDocument) Version 1.4, Part 4: Recalculated Formula (OpenFormula) Format
- Key sections: §2.3.3 (Medium Group), §4.11.11 (Criteria), §5 (Syntax), §6 (Functions), §7 (Operators)

## Existing Audit Artifacts (Inherited)

- `odf_docs/openformula-small-group-1.4.tsv` — Small Group requirements (149 entries)
- `odf_docs/openformula-small-group-semantic-audit.md` — Small Group semantic findings (F.1–F.4)
- `odf_docs/openformula-small-group-semantic-gaps.tsv` — Small Group gap inventory (20 gaps)
- `odf_docs/openformula-functions.tsv` — Full function inventory (326 functions)
- `test/odf-validate/calcval-cases14.tsv` — ODF 1.4 validation test corpus
- `audit/openformula-function-gaps/` — Post-merge function gap audit
