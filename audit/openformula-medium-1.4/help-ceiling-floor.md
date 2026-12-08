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

# CEILING/FLOOR Help Documentation Update Report

## Baseline Commit

`60e990a313` — "audit: OpenFormula 1.4 Large Group semantic audit artifacts"

## Modified Help Files

| File | Description |
|---|---|
| `main/helpcontent2/source/text/scalc/01/04060106.xhp` | Mathematical Functions reference — contains CEILING and FLOOR function documentation |

## Help IDs

| Function | Help ID (hid) | Bookmark ID |
|---|---|---|
| CEILING | `HID_FUNC_OBERGRENZE` | `bm_id3152530` (index), `bm_id3152518` (content) |
| FLOOR | `HID_FUNC_UNTERGRENZE` | `bm_id3157415` (index), `bm_id3157404` (content) |

## Before/After Syntax Descriptions

### CEILING

**Before:**

```
CEILING(Number; Significance; Mode)
```

- `Significance` — "is the number to whose multiple the value is to be rounded up." (implied required)
- `Mode` — "is an optional value..."

**After:**

```
CEILING(Number [; Significance [; Mode]])
```

- `Significance` (optional) — "is the number to whose multiple the value is to be rounded up. It is optional: if it is omitted, or left empty as in CEILING(-4.2;;1), it is -1 for a negative Number and 1 otherwise. An omitted Significance is saved as 1 when exporting to MS Excel."
- `Mode` (optional) — unchanged from the original text

### FLOOR

**Before:**

```
FLOOR(Number; Significance; Mode)
```

- `Significance` — "is the value to whose multiple the number is to be rounded down." (implied required)
- `Mode` — "is an optional value..."

**After:**

```
FLOOR(Number [; Significance [; Mode]])
```

- `Significance` (optional) — "is the value to whose multiple the number is to be rounded down. It is optional: if it is omitted, or left empty as in FLOOR(-4.2;;1), it is -1 for a negative Number and 1 otherwise. An omitted Significance is saved as 1 when exporting to MS Excel."
- `Mode` (optional) — unchanged from the original text

## Normative References

- **ODF 1.4 Part 4 §6.17.1** — CEILING
  - Number: required
  - Significance: optional; omitted or empty (`;;`), it is +1 for Number ≥ 0 and -1 for Number < 0
  - Mode: optional

- **ODF 1.4 Part 4 §6.17.3** — FLOOR
  - Number: required
  - Significance: optional; omitted or empty (`;;`), it is +1 for Number ≥ 0 and -1 for Number < 0
  - Mode: optional

## Examples Added/Corrected

The original examples keep their original paragraph ids (`par_id3145710`, `par_id3145725`, `par_id3145740` for CEILING; `par_id3163945`, `par_id3163966`, `par_id3163988` for FLOOR) because translations are keyed by paragraph id. The new examples have new ids (`par_id3145741` to `par_id3145744` for CEILING, `par_id3163989` to `par_id3163992` for FLOOR) and `l10n="NEW"`.

### CEILING examples

| Formula | Result | Paragraph id | Description |
|---|---:|---|---|
| `=CEILING(4.2)` | 5 | `par_id3145741` (new) | Omitted Significance, +1 for non-negative |
| `=CEILING(-4.2)` | -4 | `par_id3145742` (new) | Omitted Significance, -1 for negative |
| `=CEILING(-4.2;;1)` | -5 | `par_id3145743` (new) | Empty Significance (`;;`) with Mode 1 |
| `=CEILING(4.2;2)` | 6 | `par_id3145744` (new) | Explicit Significance |
| `=CEILING(-11;-2)` | -10 | `par_id3145710` | Original example |
| `=CEILING(-11;-2;0)` | -10 | `par_id3145725` | Original example |
| `=CEILING(-11;-2;1)` | -12 | `par_id3145740` | Original example |

### FLOOR examples

| Formula | Result | Paragraph id | Description |
|---|---:|---|---|
| `=FLOOR(4.2)` | 4 | `par_id3163989` (new) | Omitted Significance, +1 for non-negative |
| `=FLOOR(-4.2)` | -5 | `par_id3163990` (new) | Omitted Significance, -1 for negative |
| `=FLOOR(-4.2;;1)` | -4 | `par_id3163991` (new) | Empty Significance (`;;`) with Mode 1 |
| `=FLOOR(4.2;2)` | 4 | `par_id3163992` (new) | Explicit Significance |
| `=FLOOR( -11;-2)` | -12 | `par_id3163945` | Original example |
| `=FLOOR( -11;-2;0)` | -12 | `par_id3163966` | Original example |
| `=FLOOR( -11;-2;1)` | -10 | `par_id3163988` | Original example |

The help does not use the trailing empty form (`CEILING(4.2;)`, `FLOOR(-4.2;)`): the compiler refuses it with Err:511, and ODF 1.4 §6.17.1 describes an empty Significance only as `;;`.

Runtime results of the CEILING/FLOOR change were checked on 2026-12-07 on a Linux arm64 build; they are covered by the `CEILING.*` and `FLOOR.*` rows of `test/odf-validate/calcval-cases14.tsv` and by `test/odf-validate/ceiling_rt.py`.

## Compatibility Notes

Preserved existing Excel compatibility warnings unchanged:

- **CEILING/FLOOR both retain:** Warning that when both Number and Significance are negative and Mode is 0 or omitted, results differ between Calc and Excel after export.
- **Recommendation:** Use `Mode=1` for Excel compatibility.
- **Note:** Excel does not support the third `Mode` parameter (ignored on export).
- **xls export of the new behavior:** a 1-argument CEILING/FLOOR used to be saved to .xls as `=NA()`. It is now saved with Significance 1. An empty Significance (`;;`) is still saved as an empty argument and reloads unchanged (`CEILING(-4.2;;1)` reloads as `CEILING(-4.2;;1)` = -5). On reloading the xls in AOO, the xls import adds Mode 1 to the 1-argument form, so a negative Number gives Err:502.

No legacy compatibility explanations removed. No claims of identical behavior across applications added.

## Validation Results

| Check | Result |
|---|---|
| XML well-formedness | ✅ PASS (verified with Python ElementTree) |
| Help ID uniqueness and preservation | ✅ PASS (all `hid` and `bm_id` values unchanged) |
| Link and cross-reference validity | ✅ PASS (internal `see also` references preserved) |
| XHP syntax and structural consistency | ✅ PASS (follows existing AOO Help conventions) |
| Diff whitespace validation | ✅ PASS (`git diff --check` shows no issues) |
| Examples agree with implementation and ODF 1.4 | ✅ PASS (checked against §6.17.1/§6.17.3 and commit `1ec16759c1`; runtime results run on 2026-12-07 on a Linux arm64 build, see Examples) |
| Complete Help build | ⚠️ NOT VERIFIED (build environment not available) |

## Remaining Translation Work

The English source (`xml-lang="en-US"`) has been updated. The following l10n attributes indicate translation status:

- `l10n="U"` — Updated (translation needed)
- `l10n="CHG"` — Changed (translation needed)
- `l10n="NEW"` — New content (translation needed)

All modified paragraphs now carry `l10n="CHG"` or `l10n="NEW"` as appropriate. Translation synchronization follows the existing project workflow (typically handled via Pootle/translation platform). No manual translation changes were made.

## Suggested Commit Message

```
scalc: update CEILING and FLOOR help for optional significance

- Change syntax from CEILING(Number; Significance; Mode) to
  CEILING(Number [; Significance [; Mode]]) and similarly for FLOOR
- Document Significance as optional with sign-dependent default:
  +1 for non-negative numbers, -1 for negative numbers
- Add examples for omitted/empty Significance
- Preserve existing Excel compatibility warnings and Mode parameter docs
- Normative reference: ODF 1.4 Part 4 §6.17.1 (CEILING) and §6.17.3 (FLOOR)
- Implementation: commit 1ec16759c1 (interpr2.cxx)
```

## Files Modified Summary

1. `main/helpcontent2/source/text/scalc/01/04060106.xhp` — CEILING (Section31) and FLOOR (Section9) documentation updated

Total changes: ~40 lines added/modified across two function entries.
