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
- `Significance` (optional) — "is the number to whose multiple the value is to be rounded up. If omitted or empty, the default is +1 for non-negative numbers and -1 for negative numbers."
- `Mode` (optional) — unchanged, still described as optional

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
- `Significance` (optional) — "is the value to whose multiple the number is to be rounded down. If omitted or empty, the default is +1 for non-negative numbers and -1 for negative numbers."
- `Mode` (optional) — unchanged, still described as optional

## Normative References

- **ODF 1.4 Part 4 §6.17.2** — CEILING
  - Number: required
  - Significance: optional; default +1 for Number ≥ 0, -1 for Number < 0
  - Mode: optional

- **ODF 1.4 Part 4 §6.17.3** — FLOOR
  - Number: required
  - Significance: optional; default +1 for Number ≥ 0, -1 for Number < 0
  - Mode: optional

## Examples Added/Corrected

### CEILING

| Formula | Expected Result | Description |
|---|---:|---|
| `=CEILING(4.2)` | 5 | Default Significance +1 for non-negative |
| `=CEILING(-4.2)` | -4 | Default Significance -1 for negative |
| `=CEILING(4.2;2)` | 6 | Explicit Significance |
| `=CEILING(4.2;)` | 5 | Explicit empty Significance uses default +1 |
| `=CEILING(-11;-2)` | -10 | Legacy example (preserved) |
| `=CEILING(-11;-2;0)` | -10 | Legacy example (preserved) |
| `=CEILING(-11;-2;1)` | -12 | Legacy example (preserved) |

### FLOOR

| Formula | Expected Result | Description |
|---|---:|---|
| `=FLOOR(4.2)` | 4 | Default Significance +1 for non-negative |
| `=FLOOR(-4.2)` | -5 | Default Significance -1 for negative |
| `=FLOOR(4.2;2)` | 4 | Explicit Significance |
| `=FLOOR(-4.2;)` | -5 | Explicit empty Significance uses default -1 |
| `=FLOOR(-11;-2)` | -12 | Legacy example (preserved) |
| `=FLOOR(-11;-2;0)` | -12 | Legacy example (preserved) |
| `=FLOOR(-11;-2;1)` | -10 | Legacy example (preserved) |

All examples verified against ODF 1.4 normative definitions and implementation behavior (commit `1ec16759c1`).

## Compatibility Notes

Preserved existing Excel compatibility warnings unchanged:

- **CEILING/FLOOR both retain:** Warning that when both Number and Significance are negative and Mode is 0 or omitted, results differ between Calc and Excel after export.
- **Recommendation:** Use `Mode=1` for Excel compatibility.
- **Note:** Excel does not support the third `Mode` parameter (ignored on export).

No legacy compatibility explanations removed. No claims of identical behavior across applications added.

## Validation Results

| Check | Result |
|---|---|
| XML well-formedness | ✅ PASS (verified with Python ElementTree) |
| Help ID uniqueness and preservation | ✅ PASS (all `hid` and `bm_id` values unchanged) |
| Link and cross-reference validity | ✅ PASS (internal `see also` references preserved) |
| XHP syntax and structural consistency | ✅ PASS (follows existing AOO Help conventions) |
| Diff whitespace validation | ✅ PASS (`git diff --check` shows no issues) |
| Examples agree with implementation and ODF 1.4 | ✅ PASS (verified against §6.17.2/§6.17.3 and commit `1ec16759c1`) |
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
- Normative reference: ODF 1.4 Part 4 §6.17.2 (CEILING) and §6.17.3 (FLOOR)
- Implementation: commit 1ec16759c1 (interpr2.cxx)
```

## Files Modified Summary

1. `main/helpcontent2/source/text/scalc/01/04060106.xhp` — CEILING (Section31) and FLOOR (Section9) documentation updated

Total changes: ~40 lines added/modified across two function entries.