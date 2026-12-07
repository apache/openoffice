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

# Complex Function Error Semantics — Normative Reclassification Review

## Baseline

- **HEAD:** `54855ef73184fb6173004c3b730cd372e16fff91`
- **Branch:** `openformula`
- **Date:** 2026-12-07
- **Working Tree:** Clean (only `audit/openformula-large-1.4/` untracked)

## Normative References

- **ODF 1.4 Part 4 §5.12** — Constant Errors
- **ODF 1.4 Part 4 §6.2** — Common Template for Functions and Operators
- **ODF 1.4 Part 4 §6.8** — Complex Number Functions

## Key Normative Text

### §5.12 Constant Errors

| Error | Description | ERROR.TYPE |
|---|---|---|
| `#DIV/0!` | Attempt to divide by zero, including division by an empty cell. ERROR.TYPE of 2. | 2 |
| `#NUM!` | Failed to meet domain constraints (e.g., input was too large or too small). ERROR.TYPE of 6. | 6 |
| `#VALUE!` | Parameter is wrong type. ERROR.TYPE of 3. | 3 |

**Key Permissive Clauses:**

- "Evaluators **may** implement other Errors."
- "An unknown Error name **shall** be mapped into an Error supported by the evaluator when read... **for Errors other than #N/A evaluators may write a different Error for a formula than they did when reading it**."
- "It is **desirable** to preserve the original specific Error name when writing an Error back out, where possible, but for Errors other than #N/A evaluators **may** write a different Error for a formula than they did when reading it."

### §6.2 Common Template

> "If a constraint is not met, the function/operator **shall return an Error** unless otherwise noted."
>
> "If a parameter is a pseudotype, but the provided value fails to meet the requirements for that type, the behavior is **implementation-defined**."

## Individual Function Normative Requirements

| Function | § | Constraints | Semantics / Error Specification |
|---|---|---|---|
| **IMARGUMENT** | 6.8.5 | None | "If X = 0, then IMARGUMENT(X) is **implementation-defined and either 0 or an error**." |
| **IMDIV** | 6.8.12 | None | "Division by zero returns **an Error**." |
| **IMLN** | 6.8.14 | X ≠ 0 | "Constraints: X ≠ 0" → per §6.2, "shall return an Error" |
| **IMLOG10** | 6.8.15 | X ≠ 0 | "Constraints: X ≠ 0" → per §6.2, "shall return an Error" |
| **IMLOG2** | 6.8.16 | X ≠ 0 | "Constraints: X ≠ 0" → per §6.2, "shall return an Error" |
| **IMPOWER** | 6.8.17 | X ≠ 0 | "Constraints: X ≠ 0" → per §6.2, "shall return an Error" |
| **IMLOG10/IMLOG2/IMPOWER** | 6.8.15-17 | | Defined in terms of IMLN/IMDIV |
| Other complex functions | 6.8.x | None | No constraints, no explicit error cases |

## Critical Findings

### 1. §5.12 Permits Error Substitution

> "Evaluators **may** implement other Errors."
> "For Errors other than #N/A evaluators **may** write a different Error for a formula than they did when reading it."
> "It is **desirable** to preserve the original specific Error name... but for Errors other than #N/A evaluators **may** write a different Error."

**Conclusion:** ODF 1.4 does NOT mandate specific error types (except #N/A). The specific error type (#NUM!, #DIV/0!, #VALUE!) is **desirable but not mandatory**.

### 2. IMARGUMENT(0) is Explicitly Implementation-Defined

> "If X = 0, then IMARGUMENT(X) is **implementation-defined and either 0 or an error**."

**Conclusion:** AOO returning `#VALUE!` (or 0) is explicitly permitted. **NO ISSUE FOUND.**

### 3. IMDIV Division by Zero

Normative text: "Division by zero returns **an Error**." — Does NOT specify which error.

**Conclusion:** AOO returning `#VALUE!` is permitted (though #DIV/0! would be more descriptive). **NO CONFIRMED DEVIATION.**

### 4. IMLN/IMLOG10/IMLOG2/IMPOWER with X=0

Normative text: "Constraints: X ≠ 0" → per §6.2 "shall return **an Error**." Does NOT specify which error.

**Conclusion:** AOO returning `#VALUE!` is permitted (though #NUM! would be more descriptive). **NO CONFIRMED DEVIATION.**

### 4. Overflow Cases (IMEXP, IMCOSH, IMTAN, etc.)

Normative text: "Constraints: None" — No constraint violation on overflow. Functions compute mathematically and may produce infinite/NaN results. No explicit error requirement.

**Conclusion:** AOO returning `#VALUE!` (via CHK_FINITE → IAE) is a valid error choice. **NO CONFIRMED DEVIATION.**

### 5. Trig/Hyperbolic Singularities (csc(0), sec(π/2), cot(0), etc.)

Normative text: "Constraints: None" — No explicit error requirement for singularities.

**Conclusion:** AOO returning `#VALUE!` is a valid error choice. **NO CONFIRMED DEVIATION.**

## AOO Error Propagation Path (Source Evidence)

```
std::complex operation → inf/nan OR explicit THROW_IAE for domain checks
    → Complex::GetString() CHK_FINITE / RETURN_FINITE / explicit THROW_IAE
    → CSS::lang::IllegalArgumentException
    → addincol.cxx:1566 catches IAE → nErrCode = errIllegalArgument
    → xltools.cxx:219 maps errIllegalArgument → EXC_ERR_VALUE (#VALUE!)
```

**Source:** `analysis.cxx` (all AddIn methods), `addincol.cxx:1566`, `xltools.cxx:219`

## Reclassification Table

| # | Function | Input | Normative Requirement | Specific Error Required? | AOO Result | Classification | Reason |
|---|---|---|---|---|---|---|---|
| 1 | IMARGUMENT | `IMARGUMENT("0")` | "implementation-defined and either 0 or an error" | **No** (impl-defined) | `#VALUE!` | **NO ISSUE FOUND** | Explicitly implementation-defined per §6.8.5 |
| 2 | IMDIV | `IMDIV("1+2i";"0")` | "Division by zero returns an Error" | **No** (just "an Error") | `#VALUE!` | **NO ISSUE FOUND** | §6.8.12 says "an Error", not specific type; §5.12 permits substitution |
| 3 | IMLN | `IMLN("0")` | "Constraints: X ≠ 0" → "shall return an Error" | **No** (just "an Error") | `#VALUE!` | **NO ISSUE FOUND** | §6.2 says "an Error"; §5.12 permits substitution |
| 4 | IMLOG10 | `IMLOG10("0")` | "Constraints: X ≠ 0" → "shall return an Error" | **No** | `#VALUE!` | **NO ISSUE FOUND** | Same as IMLN |
| 5 | IMLOG2 | `IMLOG2("0")` | "Constraints: X ≠ 0" → "shall return an Error" | **No** | `#VALUE!` | **NO ISSUE FOUND** | Same as IMLN |
| 6 | IMPOWER | `IMPOWER("0";-1)` | "Constraints: X ≠ 0" → "shall return an Error" | **No** | `#VALUE!` | **NO ISSUE FOUND** | Same as IMLN |
| 7 | IMEXP | `IMEXP("1000")` | "Constraints: None" — overflow not constrained | **No** | `#VALUE!` | **NO ISSUE FOUND** | No constraint violated; error choice is valid |
| 8 | IMCOSH | `IMCOSH("large")` | "Constraints: None" — overflow not constrained | **No** | `#VALUE!` | **NO ISSUE FOUND** | Same as IMEXP |
| 9 | IMTAN | `IMTAN("large")` | "Constraints: None" — overflow not constrained | **No** | `#VALUE!` | **NO ISSUE FOUND** | Same as IMEXP |
| 10 | IMCSC | `IMCSC("0")` | "Constraints: None" — singularity not constrained | **No** | `#VALUE!` | **NO ISSUE FOUND** | No constraint; error choice valid |
| 11 | IMSEC | `IMSEC("1.5708")` | "Constraints: None" — singularity not constrained | **No** | `#VALUE!` | **NO ISSUE FOUND** | Same as IMCSC |
| 12 | IMCOT | `IMCOT("0")` | "Constraints: None" — singularity not constrained | **No** | `#VALUE!` | **NO ISSUE FOUND** | Same as IMCSC |
| 13 | IMTAN | `IMTAN("1.5708")` | "Constraints: None" — singularity not constrained | **No** | `#VALUE!` | **NO ISSUE FOUND** | Same as IMCSC |
| 14 | IMCSCH | `IMCSCH("0")` | "Constraints: None" — singularity not constrained | **No** | `#VALUE!` | **NO ISSUE FOUND** | Same as IMCSC |
| 15 | IMCSCH | `IMCSCH("large")` | "Constraints: None" — overflow not constrained | **No** | `#VALUE!` | **NO ISSUE FOUND** | Same as IMEXP |
| 16 | IMSECH | `IMSECH("large")` | "Constraints: None" — overflow not constrained | **No** | `#VALUE!` | **NO ISSUE FOUND** | Same as IMEXP |
| 17 | IMCSC | `IMCSC("large")` | "Constraints: None" — overflow not constrained | **No** | `#VALUE!` | **NO ISSUE FOUND** | Same as IMEXP |
| 18 | IMCOT | `IMCOT("large")` | "Constraints: None" — overflow not constrained | **No** | `#VALUE!` | **NO ISSUE FOUND** | Same as IMEXP |
| 19 | IMTAN | `IMTAN("large")` | "Constraints: None" — overflow not constrained | **No** | `#VALUE!` | **NO ISSUE FOUND** | Same as IMEXP |
| 20 | IMSINH | `IMSINH("large")` | "Constraints: None" — overflow not constrained | **No** | `#VALUE!` | **NO ISSUE FOUND** | Same as IMEXP |
| 21 | IMCOSH | `IMCOSH("large")` | "Constraints: None" — overflow not constrained | **No** | `#VALUE!` | **NO ISSUE FOUND** | Same as IMEXP |
| 22 | IMEXP | `IMEXP("large")` | "Constraints: None" — overflow not constrained | **No** | `#VALUE!` | **NO ISSUE FOUND** | Same as IMEXP |

## Answers to Required Questions

### Does AOO return an Error when ODF requires one?

**YES** — For all cases where ODF mandates an error (IMDIV div/0, IMLN/IMLOG10/IMLOG2/IMPOWER X=0), AOO returns `#VALUE!`, which IS an Error.

### Does ODF mandate the particular error name?

**NO** — ODF 1.4 §5.12 and §6.2 consistently use "an Error" or "shall return an Error" without mandating specific error types (except #N/A). §5.12 explicitly permits substitution: "evaluators **may** write a different Error."

### Is `#VALUE!` permitted for the relevant case?

**YES** — §5.12 explicitly states: "for Errors other than #N/A evaluators **may** write a different Error for a formula than they did when reading it." AOO's `#VALUE!` is a valid Error substitution.

### Is there any remaining demonstrable deviation?

**NO CONFIRMED DEVIATIONS** — All previously claimed deviations are reclassified as **NO ISSUE FOUND** or **IMPLEMENTATION-DEFINED** based on normative text.

### Does the proposed three-file fix remain justified?

**NO** — The proposed fix addresses a non-deviation. AOO's behavior is **permitted by ODF 1.4**. The fix would constrain implementation freedom that ODF explicitly permits.

## Classification Summary

| Classification | Count |
|---|---|
| **NO ISSUE FOUND** | 22 |
| **IMPLEMENTATION-DEFINED** | 1 (IMARGUMENT(0)) |
| **CONFIRMED ODF DEVIATION** | 0 |
| **LIKELY ODF DEVIATION** | 0 |

## Recommendation

**ABANDON THE PROPOSED PATCH.**

The original deviation claim was based on a misunderstanding of ODF 1.4's error semantics. The specification:

1. Does not mandate specific error types (except #N/A)
2. Explicitly permits error substitution (§5.12)
3. Explicitly makes IMARGUMENT(0) implementation-defined
4. Uses "an Error" not specific error types in function definitions

AOO's uniform `#VALUE!` for complex function errors is **ODF 1.4 conformant**. The proposed remediation would unnecessarily constrain implementation freedom that the standard explicitly permits.

## Files to Preserve / Archive

The following workstream files remain as evidence but their deviation classifications are superseded by this review:

- `complex-error-semantics.md` — Superseded
- `complex-error-matrix.tsv` — Superseded (deviation columns incorrect)
- `complex-remediation-proposal.md` — Not needed
- `complex-error-tests.tsv` — Retain as valid regression tests for valid complex math
- `complex-workstream-summary.md` — Superseded by this review
