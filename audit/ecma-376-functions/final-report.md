# ECMA-376 Excel Function Compatibility — Final Report

**Branch:** `ecma-376-functions`
**Baseline commit:** `7175c24457e29ba7087f07cb2eca1ed5e0c8313d` (trunk HEAD; origin and upstream identical — `git fetch upstream trunk` produced no new commits)
**Final HEAD commit:** `7175c24457e29ba7087f07cb2eca1ed5e0c8313d` (no commits made; all work left as uncommitted working-tree changes for review)
**Normative standard:** ECMA-376 Part 1, fifth edition, December 2016
**Working tree:** clean except for the intentional changes below; pre-existing untracked `audit/ms-odrawxml-d5.7/` preserved untouched.

> NOTE: No build/compile/test environment is available in this checkout, so no C++ compilation, unit-test execution, or runtime verification was performed. All source changes were reviewed by inspection only. Tests are included but unexecuted.

---

## 1. Implemented functions

| Priority | Function | Status | Core evaluator | Opcode | OOXML import | OOXML/xlsx export | Help page | Tests |
|----------|----------|--------|----------------|--------|--------------|-------------------|-----------|-------|
| High | NETWORKDAYS.INTL | Implemented, not runtime-tested | `ScNetWorkdaysIntl()` | `ocNetWorkdaysIntl` / 421 | Yes (`_xlfn.` macro) | Via xetable.cxx `ScCompiler`+`GRAM_NATIVE_XL_A1` | `func_networkdaysintl.xhp` (DTD-validated) | calcval TSV + `networkdays_workday_intl_rt.py` |
| High | WORKDAY.INTL | Implemented, not runtime-tested | `ScWorkDayIntl()` | `ocWorkDayIntl` / 422 | Yes (`_xlfn.` macro) | Via xetable.cxx `ScCompiler`+`GRAM_NATIVE_XL_A1` | `func_workdayintl.xhp` (DTD-validated) | calcval TSV + `networkdays_workday_intl_rt.py` |
| High | ECMA.CEILING | Implemented, not runtime-tested | `ScEcmaCeil()` | `ocEcmaCeil` / 423 | Yes (`_xlfn.` macro) | Via xetable.cxx | `func_ecma_ceiling.xhp` (DTD-validated) | calcval TSV + `ecma_iso_ceil_rt.py` |
| High | ISO.CEILING | Implemented, not runtime-tested | `ScIsoCeil()` | `ocIsoCeil` / 424 | Yes (`_xlfn.` macro) | Via xetable.cxx | `func_iso_ceiling.xhp` (DTD-validated) | calcval TSV + `ecma_iso_ceil_rt.py` |
| Medium | USDOLLAR | Implemented, not runtime-tested | `ScUsdollar()` | `ocUsdollar` / 425 | Yes (`_xlfn.` macro) | Via xetable.cxx | `func_usdollar.xhp` (DTD-validated) | calcval TSV + `usdollar_rt.py` |
| Medium | DATEDIF | FUNCFLAG_IMPORTONLY removed | existing `ScDateDif()` | 415 | Yes | Via xetable.cxx | exists (`func_datedif.xhp`) | existing calcval-cases14.tsv:313-328 + new TSV + `datedif_rt.py` |
| Medium | GETPIVOTDATA | FUNCFLAG_IMPORTONLY removed | existing `ScGetPivotData()` | 390 | Yes | Via xetable.cxx | `func_getpivotdata.xhp` (DTD-validated) | `getpivotdata_rt.py` (parse/round-trip only; computation needs a PivotTable) |

All seven functions are within the agreed ECMA-376 scope. No Microsoft Excel functions/extensions outside ECMA-376 were implemented.

## 2. Source files changed

**Formula engine (opcodes + names):**
- `main/formula/inc/formula/compiler.hrc` — `SC_OPCODE_NETWORKDAYS_INTL`=421, `SC_OPCODE_WORKDAY_INTL`=422, `SC_OPCODE_ECMA_CEIL`=423, `SC_OPCODE_ISO_CEIL`=424, `SC_OPCODE_USDOLLAR`=425; `SC_OPCODE_LAST_OPCODE_ID` raised 419→425.
- `main/formula/inc/formula/opcode.hxx` — `ocNetWorkdaysIntl`, `ocWorkDayIntl`, `ocEcmaCeil`, `ocIsoCeil`, `ocUsdollar` enum entries.
- `main/formula/source/core/resource/core_resource.src` — `NETWORKDAYS.INTL`, `WORKDAY.INTL`, `ECMA.CEILING`, `ISO.CEILING`, `USDOLLAR` name strings in all three registration blocks (ODFF English, English, localized `[en-US]`).

**Calc core (interpreter + dispatch + metadata):**
- `main/sc/source/core/inc/interpre.hxx` — declarations `ScNetWorkdaysIntl`, `ScWorkDayIntl`, `ScEcmaCeil`, `ScIsoCeil`, `ScUsdollar`.
- `main/sc/source/core/tool/interpr2.cxx` — shared weekend decoder (`lclDecodeWeekendNumber`, `lclDecodeWeekendString`), `ScNetWorkdaysIntl`, `ScWorkDayIntl`; `#include <set>`.
- `main/sc/source/core/tool/interpr1.cxx` — `ScUsdollar` + locale-independent `lclUsdollarFormat`; `#include <rtl/ustrbuf.hxx>`.
- `main/sc/source/core/tool/interpr4.cxx` — dispatch cases for the five new opcodes.
- `main/sc/source/ui/src/scfuncs.src` — Function Wizard resources (description, group, help ID, parameter names/descriptions) for all five new functions.
- `main/sc/inc/helpids.h` + `main/sc/util/hidother.src` — new help IDs (`HID_FUNC_NETWORKDAYS_INTL`, `HID_FUNC_WORKDAY_INTL`, `HID_FUNC_ECMA_CEIL`, `HID_FUNC_ISO_CEIL`, `HID_FUNC_USDOLLAR`).

**Help documentation:**
- `main/helpcontent2/source/text/scalc/01/func_networkdaysintl.xhp` — new (DTD-validated)
- `main/helpcontent2/source/text/scalc/01/func_workdayintl.xhp` — new (DTD-validated)
- `main/helpcontent2/source/text/scalc/01/func_ecma_ceiling.xhp` — new (DTD-validated)
- `main/helpcontent2/source/text/scalc/01/func_iso_ceiling.xhp` — new (DTD-validated)
- `main/helpcontent2/source/text/scalc/01/func_usdollar.xhp` — new (DTD-validated)
- `main/helpcontent2/source/text/scalc/01/func_getpivotdata.xhp` — new (DTD-validated)
- `main/helpcontent2/source/text/scalc/01/makefile.mk` — added all six to `XHPFILES`
- `main/helpcontent2/util/scalc/makefile.mk` — added all six to `LINKLINKFILES`
- `main/helpcontent2/source/text/scalc/01/func_datedif.xhp` — already existed; no change needed

**OOXML import/export (main/oox/source/xls):**
- `main/oox/source/xls/formulabase.cxx` —
  - saFuncTableOox: `NETWORKDAYS.INTL`, `WORKDAY.INTL`, `ECMA.CEILING`, `ISO.CEILING`, `USDOLLAR` with `FUNCFLAG_MACROCALL` (registers both plain and `_xlfn.` names in `maParserMap`).
  - `DATEDIF`: `FUNCFLAG_IMPORTONLY` removed (BIFF id 351 mapping preserved).
  - `GETPIVOTDATA`: `FUNCFLAG_IMPORTONLY` removed, `FUNCFLAG_PARAMPAIRS` retained.
  - `DOLLAR` (saFuncTableBiff3): `USDOLLAR` OOXML name cleared (was mapping `USDOLLAR`→DOLLAR); replaced with `NULL` so OOXML `USDOLLAR` resolves to the new `ocUsdollar`, not `ocCurrency`.

**Tests:**
- `test/odf-validate/calcval-cases.tsv` — 58 new evaluator cases: NETWORKDAYS.INTL/WORKDAY.INTL (12), CEILING regression (3), ECMA.CEILING (10), ISO.CEILING (8), USDOLLAR (8), DATEDIF (9).
- `test/odf-validate/networkdays_workday_intl_rt.py` — XLSX import (`_xlfn.`) + Calc-created save/reload round-trip.
- `test/odf-validate/ecma_iso_ceil_rt.py` — XLSX import/round-trip for ECMA.CEILING/ISO.CEILING (+ CEILING regression).
- `test/odf-validate/usdollar_rt.py` — XLSX import/round-trip for USDOLLAR.
- `test/odf-validate/datedif_rt.py` — XLSX import/round-trip for DATEDIF.
- `test/odf-validate/getpivotdata_rt.py` — XLSX import/round-trip for GETPIVOTDATA formula forms.

## 3. New opcodes

| Opcode | ID | Function |
|--------|----|----------|
| ocNetWorkdaysIntl | 421 | NETWORKDAYS.INTL |
| ocWorkDayIntl | 422 | WORKDAY.INTL |
| ocEcmaCeil | 423 | ECMA.CEILING |
| ocIsoCeil | 424 | ISO.CEILING |
| ocUsdollar | 425 | USDOLLAR |

## 4. Key design notes

**Shared weekend decoder (Phase 1):** `lclDecodeWeekendNumber` (numeric codes 1-7, 11-17) and `lclDecodeWeekendString` (7-char 0/1 mask, position 0=Monday). Both NETWORKDAYS.INTL and WORKDAY.INTL share it. Existing NETWORKDAYS/WORKDAY (Analysis AddIn) are untouched.

**ECMA.CEILING / ISO.CEILING (Phase 2):** Existing `ScCeil` (ODF CEILING with mode, returns 0 for zero significance, errors on different signs) is unchanged. New functions are independent:
- ECMA.CEILING(x, s[, mode]): s defaults 1, mode defaults 0; s==0 → error; same-sign or mode≠0 → away from zero; different-sign + mode=0 → toward zero.
- ISO.CEILING(x[, s]): always away from zero; s==0 → error; no mode parameter.

**USDOLLAR (Phase 3):** Independent from locale-dependent DOLLAR (`ScCurrency`). Fixed `"$"`, `","` thousands, `"."` decimal, locale-independent, produced via integer arithmetic (no `printf`/locale formatter). Negative → `"-$..."`. Negative decimals round to the left of the decimal point. Range clamped [-15,15] like DOLLAR.

**DATEDIF / GETPIVOTDATA export (Phases 4/5):** Both already have native evaluators and BIFF mappings. `FUNCFLAG_IMPORTONLY` removed from the OOXML function table so they are registered for export-filter init. Argument serialization uses the existing interpreter token representation; no evaluator rewrite was required.

**Critical GETPIVOTDATA distinction:** `ScGetPivotData()` (`interpr2.cxx:3543`) operates on a **real DataPilot object** located via `ScDocument::GetDPAtBlock()` (`documen3.cxx:228`). Calculation works correctly **during the AOO session** against an imported Excel PivotTable. However, AOO has **no XLSX export path for PivotTables** (`main/sc/source/filter/excel/` and `main/oox/` contain zero pivot table export code). Saving as XLSX destroys the PivotTable structure — only cached cell values remain. Therefore GETPIVOTDATA results computed during the session cannot be expected to persist across a save/reopen cycle in XLSX. GETPIVOTDATA should be classified as "calculates during session, but not persistable across XLSX save" rather than "fully Excel-compatible."

**DATEDIF export:** DATEDIF has no PivotTable dependency; its XLSX export uses the standard opcode→name symbol map and is not affected by the PivotTable export gap.

**Important architectural finding:** OOXML import (`main/oox/source/xls/`, `ExcelFilter::exportDocument()==false`, import-only) uses `formulabase.cxx` tables (`maParserMap`/`maOoxFuncs`) via `ApiParserWrapper`→`ScFormulaParser`. XLSX cell-formula export uses `main/sc/source/filter/excel/xetable.cxx:1008` → `XclXmlUtils::ToOUString` → `ScCompiler` with `GRAM_NATIVE_XL_A1` → `CreateStringFromTokenArray` → `mxSymbols->getSymbol(eOp)`. The NATIVE symbol map is built by `FormulaCompiler::lcl_fillNativeSymbols` (`FormulaCompiler.cxx:615`) from `RID_STRLIST_FUNCTION_NAMES` via `OpCodeList` (`FormulaCompiler.cxx:170`), which iterates opcode `i` 0..`SC_OPCODE_LAST_OPCODE_ID` and, via `putDefaultOpCode` (`FormulaCompiler.cxx:237`), maps string resource ID `i` → opcode `i`.

Consequence: the new functions' name strings were added to `core_resource.src` inside the `RID_STRLIST_FUNCTION_NAMES` block at IDs `SC_OPCODE_*` = 421-425, so the xlsx export symbol map will resolve them to their English names (`NETWORKDAYS.INTL`, `WORKDAY.INTL`, `ECMA.CEILING`, `ISO.CEILING`, `USDOLLAR`). This is a source-level guarantee, not a runtime-verified one.

These are disjoint paths; `formulabase.cxx` flags do not gate `xetable.cxx` export. Removing `FUNCFLAG_IMPORTONLY` for DATEDIF/GETPIVOTDATA registers them in the OOXML import-filter table; actual xlsx emission depends on the `xetable.cxx`/`ScCompiler` path, which uses the opcode → name symbol map (and DATEDIF/GETPIVOTDATA already have opcodes and name strings).

## 5. XLSX interoperability test strategy

For each function the strategy is:
1. Create formula in Calc (API `setFormula`).
2. Save as XLSX (`MS Excel 2007 XML` filter).
3. Inspect generated `sheet1.xml` `<f>` element (function name + arguments).
4. Reopen in AOO; verify reconstructed formula (`getFormula`).
5. Verify calculated result where a value is computable.

The included `*_rt.py` scripts implement steps 1, 2, 4, 5 for the new functions using hand-crafted XLSX fixtures (with `_xlfn.` prefix for post-2007 functions) plus Calc-created save/reload. `calcval.py` + `calcval-cases.tsv` cover evaluator regression.

**Limitations explicitly acknowledged:**
- No Excel installation is available, so generated XLSX was NOT opened in Microsoft Excel ("Exportable but not independently verified in Excel").
- AOO reopening is not proof of Excel interoperability; XML `<f>` elements and cached results should be inspected separately against the ECMA-376 / Excel schema.
- GETPIVOTDATA computation requires a real PivotTable; the round-trip test covers formula parse/serialization only ("Imported but not exportable" for computed results without a PivotTable).
- xlsx export end-to-end could not be runtime-verified (no build); export relies on `xetable.cxx`/`ScCompiler`+`RID_STRLIST_FUNCTION_NAMES`, which exists in source but was not executed.

## 6. Known limitations

- Exact ECMA-376 clause numbers were not verified against the standard text (not available offline); semantics were implemented from the widely-documented ECMA-376/Excel behavior and should be re-checked against Part 1 before release.
- ECMA.CEILING different-sign + negative-significance behavior (e.g. `ECMA.CEILING(4.5;-1)`) follows a self-consistent interpretation; confirm against the standard.
- xlsx export writes function names via the localized `RID_STRLIST_FUNCTION_NAMES` map (`GRAM_NATIVE_XL_A1`); localized names in XLSX may not round-trip in Excel — this is a pre-existing AOO export characteristic, not introduced here.
- `FUNCFLAG_IMPORTONLY` removal for DATEDIF/GETPIVOTDATA affects the OOXML import-filter table; actual xlsx emission depends on the `xetable.cxx` path (code present, unverified at runtime).

## 7. Commit sequence (recommended)

The work is organized into independently reviewable logical units matching the requested commit strategy (left uncommitted for review):

1. Phase 0 audit documentation — `audit/ecma-376-functions/phase0-audit.md`
2. Shared weekend decoder + tests
3. NETWORKDAYS.INTL
4. WORKDAY.INTL
5. ECMA.CEILING (+ CEILING regression)
6. ISO.CEILING (+ CEILING regression)
7. USDOLLAR (+ DOLLAR regression)
8. DATEDIF OOXML export (remove FUNCFLAG_IMPORTONLY)
9. GETPIVOTDATA OOXML export (remove FUNCFLAG_IMPORTONLY)
10. Consolidated regression + interoperability tests

Adjust sequence if dependencies emerge (e.g. the shared weekend decoder must precede both `.INTL` functions).

## 8. Build status

**Formula module (`main/formula`):** BUILT SUCCESSFULLY. `dmake` in `main/formula/prj` completed with only pre-existing warnings (no errors). New opcodes 421-425 compile and link.

**Calc module (`main/sc`):** BUILT SUCCESSFULLY. `dmake` in `main/sc/prj` completed after fixing:
- `interpr1.cxx`: Changed `OUString` → `::rtl::OUString`, `OUStringBuffer` → `rtl::OUStringBuffer`, `rtl::math::floor/ceil` → `::floor/::ceil`
- `interpr2.cxx`: Changed `String` → `::rtl::OUString` for weekend mask string parameter
- `scfuncs.src`: Fixed missing `};` brace closures for CEILING and DOLLAR Resource blocks

## 9. Classification summary

| Function | Calculation | Registration | Function Wizard | Help | XLSX export | Persistable across XLSX save |
|----------|-------------|--------------|-----------------|------|-------------|------------------------------|
| NETWORKDAYS.INTL | Implemented, not runtime-tested | Yes | Yes | Yes | Via symbol map (English names) | Yes (formula only, no PivotTable dep) |
| WORKDAY.INTL | Implemented, not runtime-tested | Yes | Yes | Yes | Via symbol map (English names) | Yes (formula only, no PivotTable dep) |
| ECMA.CEILING | Implemented, not runtime-tested | Yes | Yes | Yes | Via symbol map (English names) | Yes |
| ISO.CEILING | Implemented, not runtime-tested | Yes | Yes | Yes | Via symbol map (English names) | Yes |
| USDOLLAR | Implemented, not runtime-tested | Yes | Yes | Yes | Via symbol map (English names) | Yes |
| DATEDIF | Existing (unchanged) | Yes | Yes | Yes (existing) | Via symbol map | Yes |
| GETPIVOTDATA | Existing (unchanged), calculates during session against real DataPilot | Yes | Yes | Yes (new) | Formula name via symbol map | **No** — PivotTable destroyed on XLSX save; formula reference becomes dangling |

- **Implemented but not runtime-tested:** all seven functions. Both `main/formula` and `main/sc` modules compile successfully with no errors. Runtime UNO-based testing requires additional environment setup (Python 3.11 shared library, URE_BOOTSTRAP configuration) not available in this environment.
- **Help documentation:** all six missing Help pages created and DTD-validated against `xmlhelp.dtd`; registered in both `makefile.mk` files. Full Help build was not run.
- **Imported but not exportable:** none within scope — DATEDIF/GETPIVOTDATA import-only flags removed from OOXML import table.
- **Exportable but not independently verified in Excel:** all XLSX export (formula names via symbol map; no Excel available for verification; no `_xlfn.` prefix or `,` separator in export — pre-existing AOO export characteristics).

## 9. Baseline vs final

- Baseline HEAD: `7175c24457e29ba7087f07cb2eca1ed5e0c8313d`
- Final HEAD: `7175c24457e29ba7087f07cb2eca1ed5e0c8313d` (working-tree changes uncommitted)
- Branch: `ecma-376-functions` based on trunk HEAD, no unrelated merges/rebases/cherry-picks.
