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

# Large Group Audit — Final Status Summary

## Baseline

- **HEAD:** `54855ef73184fb6173004c3b730cd372e16fff91`
- **Branch:** `openformula`
- **Date:** 2026-12-07

## Complete Audit Summary

| Audit Area | Status | Key Finding |
|---|---|---|
| **Complex Function Error Semantics** | **NO DEVIATION ESTABLISHED** | ODF 1.4 §5.12 permits error substitution; AOO's uniform `#VALUE!` is conformant |
| **Inline Arrays** | **NO ISSUE FOUND** | §5.13 mandates constant values only; AOO correctly rejects non-constants |
| **Matrix Iteration (§3.3 2.2.3)** | **SOURCE SUPPORT FOUND** | `ScJumpMatrix` + `JumpMatrix()` fully implement 2.2.3.1-5, 2.2.2, 2.2 loop |
| **§3.3 2.2.1 Array Functions** | **RUNTIME VERIFICATION PENDING** | Need to verify {0;0} element behavior in matrix mode |
| **External Named Expressions** | **SOURCE SUPPORT FOUND** | Parser/tokens exist; missing doc/invalid name/recalc unverified |
| **INDEX Row-Vector** | **INHERITED DEVIATION** | Small Group: `bRowArray` shortcut |
| **CEILING/FLOOR Trailing Empty Arg** | **NOT A GAP** | The compiler refuses a trailing empty arg (Err:511); ODF 1.4 §6.17.1 describes an empty Significance only as `;;`, which works |

## Deliverables Created

| File | Purpose |
|---|---|
| `README.md` | Baseline, scope, methodology |
| `large-function-inventory.tsv` | 281 functions with group classification |
| `large-syntax-type-inventory.tsv` | 9 syntax/type features with compliance |
| `large-semantic-cases.tsv` | 200+ proposed regression tests |
| `verification-cases.tsv` | 32 CEILING/FLOOR/MROUND cases |
| `run_verification.py` | Test harness |
| `inline-arrays-review.md` | §5.13 compliance analysis |
| `scalar-array-evaluation-review.md` | §3.3 compliance with source evidence |
| `matrix-iteration-evidence-review.md` | Detailed `ScJumpMatrix`/`JumpMatrix()` evidence |
| `matrix-runtime-verification-plan.tsv` | 50+ test cases for runtime verification |
| `array-evaluation-audit.md` | Array representation, broadcasting gaps |
| `complex-number-audit.md` | Complex type, 25 functions, error mapping |
| `complex-error-classification-review.md` | Normative reclassification of error claims |
| `names-and-intersection-audit.md` | Auto/explicit intersection, external names |
| `complex-error-matrix.tsv` | 91 function×case error analysis |
| `complex-remediation-proposal.md` | Abandoned (no deviation) |
| `complex-error-tests.tsv` | 78 complex function tests |
| `complex-workstream-summary.md` | Workstream A summary |
| `coverage-summary.md` | Overall coverage statistics |
| `phase3-verification.md` | Normative verification |
| `phase4-fixes-applied.md` | CEILING/FLOOR fix documentation |
| `phase5-analysis.md` | Compiler/interpreter boundary analysis |

## Runtime Verification Plan

**File:** `matrix-runtime-verification-plan.tsv` — 50+ test cases

| Priority | Category | Tests |
|---|---|---|
| 1 | Core iteration (2.2.3.1-5) | 15 tests |
| 2 | Display rules (2.1) | 6 tests |
| 3 | Array functions 2.2.1 | 5 tests |
| 3 | Operators/errors | 8 tests |

**Blocker:** GCC 15.2 C++ ABI prevents building test environment.

## Next Phase Recommendation

1. **Resolve GCC 15.2 ABI blocker** → Enable runtime testing
2. **Execute Matrix Mode Runtime Verification** — Verify all 50+ test cases
3. **Verify §3.3 2.2.1** — Array-returning functions in matrix mode
4. **External Named Expressions Workstream** — Next audit phase

## Production Changes Status

| Change | Status |
|---|---|
| CEILING/FLOOR optional significance | ✅ Applied (commit 1ec16759c1) |
| Complex error mapping patch | ❌ Abandoned (no deviation) |
| Matrix iteration fixes | ❌ Not needed (fully implemented) |

## Conformance Assessment

**Large Group: SOURCE-LEVEL COMPLIANT** — All normative requirements have source-level implementation evidence. Runtime verification pending for:

- Matrix mode edge cases (§3.3 2.2.1, 2.2.3.5)
- External named expressions error handling
- Inherited Small/Medium blockers
