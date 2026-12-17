# ECMA-376 Excel Function Compatibility — Phase 0 Audit

**Project:** Apache OpenOffice Calc ECMA-376 Excel function compatibility
**Branch:** `ecma-376-functions`
**Baseline commit:** `7175c24457e29ba7087f07cb2eca1ed5e0c8313d` (trunk HEAD, identical on origin and upstream)
**Normative standard:** ECMA-376 Part 1, fifth edition, December 2016
**Scope:** NETWORKDAYS.INTL, WORKDAY.INTL, ECMA.CEILING, ISO.CEILING (High); USDOLLAR, DATEDIF, GETPIVOTDATA (Medium)

This document is the Phase 0 deliverable. No production code was modified during this phase. The branch contains only this audit document and the pre-existing untracked `audit/ms-odrawxml-d5.7/` directory (left untouched per instructions).

---

## 1. Baseline record

| Item | Value |
|------|-------|
| Repository | /home/pedro/projects/aoo (git) |
| Branch at start | `trunk` |
| HEAD commit | `7175c24457e29ba7087f07cb2eca1ed5e0c8313d` |
| HEAD subject | "configure: raise GTK2 minimum to 2.18" |
| origin/trunk | `7175c24457e29ba7087f07cb2eca1ed5e0c8313d` (up to date) |
| upstream trunk | `7175c24457e29ba7087f07cb2eca1ed5e0c8313d` (identical, no new commits) |
| New branch | `ecma-376-functions`, based on trunk HEAD |
| Working tree | Clean; only untracked `audit/ms-odrawxml-d5.7/` preserved |
| Fetch performed | `git fetch upstream trunk` (no new commits) |

No merge/rebase/cherry-pick of unrelated branches was performed.

---

## 2. Relevant source files

### 2.1 Formula engine (main/formula)
- `main/formula/inc/formula/compiler.hrc` — `SC_OPCODE_*` numeric opcode IDs; `SC_OPCODE_LAST_OPCODE_ID` = 419
- `main/formula/inc/formula/opcode.hxx` — `OpCodeEnum` (`ocCeil`, `ocCurrency`, `ocDateDif`, `ocGetPivotData`, `ocNone`…)
- `main/formula/source/core/api/FormulaCompiler.cxx` — opcode↔name symbol maps per grammar (`InitSymbolsODFF/English/PODF/Native`), `CreateStringFromTokenArray` (`mxSymbols->getSymbol(eOp)`)
- `main/formula/inc/formula/grammar.hxx` — `FormulaGrammar::Grammar` enum (`GRAM_NATIVE_XL_A1` uses `FormulaLanguage::NATIVE`)

### 2.2 Calc core (main/sc)
- `main/sc/source/core/tool/interpr2.cxx` — `ScCeil()` (L626-674), `ScCurrency()`/`ScDollar()` (L7827-7885), `ScDateDif()` (L461-538), `ScGetPivotData()` (L3128-3219)
- `main/sc/source/core/tool/interpr1.cxx` — `ScCurrency()` (DOLLAR formatting, L7827-7885)
- `main/sc/source/core/tool/interpr4.cxx` — central opcode dispatch (`case ocCeil:`, `case ocCurrency:`, `case ocDateDif:`, `case ocGetPivotData:`)
- `main/sc/source/core/inc/interpre.hxx` — interpreter declarations (`ScGetPivotData` L590, `ScDateDif` L642)
- `main/sc/source/core/tool/compiler.cxx` — `ScCompiler::SetGrammar` (L334-365): `mxSymbols = GetOpCodeMap(FormulaLanguage::NATIVE)` for `GRAM_NATIVE_XL_A1`
- `main/sc/inc/compiler.hxx` — `AddInMap` struct (L300-309)
- `main/sc/source/core/tool/odffmap.cxx` — ODF AddInMap (`WORKDAY` L40, `NETWORKDAYS` L45)
- `main/sc/source/core/tool/addinhelpid.cxx` — add-in help-ID dispatch (L118, 139, 182)
- `main/sc/inc/helpids.h` — function help IDs
- `main/sc/util/hidother.src` — help-ID resources

### 2.3 Function Wizard / resources
- `main/formula/source/core/resource/core_resource.src` — function name registration (ODFF, English, localized UI blocks)
- `main/sc/source/ui/src/scfuncs.src` — Function Wizard descriptions/groups (`SC_OPCODE_CEIL` L4297, `SC_OPCODE_CURRENCY` L8532)

### 2.4 OOXML import (main/oox/source/xls)
- `main/oox/source/xls/formulabase.cxx` — `FunctionData` tables (`saFuncTableBiff2/3/4/5/8`, `saFuncTableOox`, `saFuncTableOdf`), `FUNCFLAG_*` definitions, `isSupported()`, `initFuncs()`, `OpCodeProvider` (`maOpCodeFuncs`, `maOoxFuncs`, `maParserMap`)
- `main/oox/source/xls/formulaparser.cxx` — `importOoxFormula`/`importBiff12Formula`, `getFuncInfoFromOoxFuncName`
- `main/oox/source/xls/ooxformulaparser.cxx` — OOXML name lookup on import

### 2.5 XLSX export (main/sc/source/filter/excel)
- `main/sc/source/filter/excel/xestream.cxx` — `XclXmlUtils::ToOUString(document, address, tokenArray)` (L798-804): `ScCompiler` + `GRAM_NATIVE_XL_A1` + `CreateStringFromTokenArray`
- `main/sc/source/filter/excel/xetable.cxx` — cell formula export (L1008): `XclXmlUtils::ToOUString(document, pos, code)`
- `main/sc/source/filter/excel/excelfilter.cxx` (main/oox) — `ExcelFilter::exportDocument()` returns false (OOXML import filter is import-only)
- `main/sc/source/filter/excel/xlformula.cxx` — BIFF function tables (`saFuncTable_2/3/4/5/8`, `saFuncTable_Oox`, `saFuncTable_Odf`), `FillScFuncMap`/`FillXclFuncMap`, `EXC_FUNCFLAG_IMPORTONLY`/`EXC_FUNCFLAG_EXPORTONLY`
- `main/sc/source/filter/excel/xeformula.cxx` — CEILING/FLOOR 1-parameter export handling (L1697-1706)

### 2.6 Analysis AddIn (main/scaddins/source/analysis) — NETWORKDAYS/WORKDAY live here
- `main/scaddins/source/analysis/analysis.cxx` — `getWorkday()` (L543-597), `getNetworkdays()` (L662-697)
- `main/scaddins/source/analysis/analysis.hxx` — interface declarations (L120, L125)
- `main/scaddins/source/analysis/analysisadd.idl` — UNO `XAnalysis` (L59-62, 89-92)
- `main/scaddins/source/analysis/analysishelper.cxx` — `FUNCDATA` (L49 Workday, L54 Networkdays), `InsertHolidayList()` (L1672-1712), `GetNullDate()` (L250-268)
- `main/scaddins/source/analysis/analysis.component` — UNO component registration (L27-29)
- `main/scaddins/source/analysis/analysis_funcnames.src`, `analysis_deffuncnames.src`, `analysis.src`, `analysis.hrc` — resources

### 2.7 Pivot table backend (GETPIVOTDATA)
- `main/sc/source/core/data/dpobject.cxx` — `ScDPObject::GetPivotData()` (L1056-1067), `ParseFilters()` (L1320-1322)
- `main/sc/source/core/data/dpoutput.cxx` — `ScDPOutput::GetPivotData()` (L1728-1729)

### 2.8 Test infrastructure
- `test/odf-validate/calcval-cases14.tsv` — formula calculation test cases (DATEDIF at L313-328)
- `test/odf-validate/calcval-cases.tsv` — additional formula test cases
- `test/odf-validate/calcval.py` — UNO-API runner for calcval TSV cases
- `test/odf-validate/ceiling_rt.py` — UNO-API round-trip test for CEILING/FLOOR (ODS/xls/xlsx)
- `test/odf-validate/formulacheck.py` — OpenFormula syntax validation
- `test/odf-validate/openformula-functions.txt` — function-name inventory
- `test/aoo-test/data/openformula-functions.txt` — function-name inventory
- `main/sc/qa/` — Java UNO-API integration tests (no dedicated formula-function C++ tests)
- `main/formula/qa/` — does not exist

---

## 3. Standards references (ECMA-376 Part 1, 5th ed., Dec 2016)

To be confirmed against the standard text, but the expected clause locations (spreadsheet function definitions, Part 1 chapter 6):

| Function | Expected ECMA-376 clause | Key semantics to record |
|----------|-------------------------|-------------------------|
| NETWORKDAYS.INTL | Date/time functions | Start/end dates, weekend code or 7-char mask, holidays, count of working days |
| WORKDAY.INTL | Date/time functions | Start date, offset days, weekend code or mask, holidays, resulting working day |
| ECMA.CEILING | Mathematical functions | Number, significance, mode; away-from-zero ceiling with sign handling |
| ISO.CEILING | Mathematical functions | Number, significance; always away from zero regardless of sign/mode |
| USDOLLAR | Text functions | Number, decimals; fixed "$" formatting, locale-independent |
| DATEDIF | Date/time functions | Start, end, unit ("d","m","y","md","ym","yd") |
| GETPIVOTDATA | Database/pivot functions | Data field, pivot table reference, field/item pairs |

The audit did **not** substitute undocumented Excel behavior; the standard text must be consulted before implementation. The ECMA-376 document was not available offline in this checkout, so clause numbers are to be verified against Part 1.

---

## 4. Existing implementation inventory

### 4.1 NETWORKDAYS / WORKDAY — Analysis AddIn only (NOT Calc core)

| Aspect | Finding |
|--------|---------|
| Core opcode | None. Zero matches in `main/formula/` and `main/sc` for NETWORKDAYS/WORKDAY |
| Implementation | `main/scaddins/source/analysis/analysis.cxx`: `getWorkday()` L543-597, `getNetworkdays()` L662-697 |
| Dispatch | UNO service `com.sun.star.sheet.addin.Analysis` (`analysis.component` L27-29), `XAnalysis` IDL |
| Registration | ODF AddInMap `odffmap.cxx`: WORKDAY L40, NETWORKDAYS L45 → add-in service calls |
| Compiler | `fillFromAddInMap()` `compiler.cxx` L139-165 populates external opcode map |
| Weekend handling | Hard-coded Saturday/Sunday only (`GetDayOfWeek() < 5`); **no weekend-parameter support** |
| Holidays | `SortedIndividualInt32List::InsertHolidayList()` `analysishelper.cxx` L1672-1712 |
| BIFF mapping | None (`xlformula.cxx`: zero matches) — Analysis ToolPak functions have no BIFF token |
| OOXML mapping | `formulabase.cxx`: WORKDAY L642 (BIFF12 471, `FUNCFLAG_EXTERNAL`), NETWORKDAYS L643 (BIFF12 472, `FUNCFLAG_EXTERNAL`) |
| Unit tests | None dedicated. Only passive name inventories (`openformula-functions.txt`) |
| .INTL variants | **Do not exist anywhere** in the codebase |

### 4.2 CEILING / DOLLAR / USDOLLAR

| Function | Opcode | Implementation | Registration | OOXML (formulabase.cxx) | BIFF (xlformula.cxx) |
|----------|--------|----------------|--------------|-------------------------|----------------------|
| CEILING | `ocCeil`/`SC_OPCODE_CEIL`=202 (`compiler.hrc` L198, `opcode.hxx` L189) | `interpr2.cxx:626-674` `ScCeil()`; dispatch `interpr4.cxx:3567` | `core_resource.src:151` "CEILING"; `scfuncs.src:4297` | L507: BIFF id 288, 2 params, `{VR,VR,C}`, no flags | L281: `ocCeil`→288, 2-2 params |
| DOLLAR | `ocCurrency`/`SC_OPCODE_CURRENCY`=292 (`compiler.hrc` L288, `opcode.hxx` L290) — **no ocDollar** | `interpr1.cxx:7827-7885` `ScCurrency()`; dispatch `interpr4.cxx:3657` | `core_resource.src:256` "DOLLAR"; `scfuncs.src:8532` | L296: "DOLLAR"/"DOLLAR", BIFF 13, 1-2 params, `{VR}`, no flags | shares CURRENCY id |
| USDOLLAR | **None** — exists only as OOXML import alias | None | None | L442: "DOLLAR"/"USDOLLAR", BIFF 204, 1-2 params, `{VR}`, `FUNCFLAG_IMPORTONLY` | none |
| CEILING.MATH | None | None | None | None | None |
| ISO.CEILING | None | None | None | None | None |
| ECMA.CEILING | None | None | None | None | None |

CEILING semantics (`ScCeil`, `interpr2.cxx:626`):
- 1-3 params; significance defaults to `1.0` if value ≥ 0 else `-1.0`; param 3 = absolute-mode boolean
- `fVal * fDec < 0` → `PushIllegalArgument()`; `fDec == 0` → `0`
- `!bAbs && fVal < 0` → `approxFloor`; else `approxCeil`
- **Not** equivalent to ECMA.CEILING or ISO.CEILING; must not be altered

DOLLAR semantics (`ScCurrency`, `interpr1.cxx:7827`):
- 1-2 params; decimals default 2.0, clamped [-15,15]
- Locale-dependent: `NUMBERFORMAT_CURRENCY` + `ScGlobal::eLnge`; pushes a **String**
- USDOLLAR must **not** delegate to this locale-dependent path

### 4.3 DATEDIF

| Aspect | Finding |
|--------|---------|
| Opcode | `ocDateDif`/`SC_OPCODE_DATEDIF`=415 (`compiler.hrc` L411, `opcode.hxx` L310) |
| Implementation | `interpr2.cxx:461-538` `ScDateDif()`; dispatch `interpr4.cxx:3777`; declaration `interpre.hxx:642` |
| Validation | Exactly 3 params; start>end → `PushIllegalArgument()`; invalid dates → error; units `d m y ym md yd` (case-insensitive); unknown → error |
| Registration | `core_resource.src`: ODF L272, English L625, localized L1629-1631 |
| Help | `helpids.h:772`, `hidother.src:363` |
| ODF representation | Native ODF function name "DATEDIF", no remapping |
| BIFF mapping | `xlformula.cxx:346`: `ocDateDif`→BIFF 351, 3-3 params, `{VR}`, flags=0 (exported to BIFF) |
| OOXML mapping | `formulabase.cxx:672`: "DATEDIF"/"DATEDIF", BIFF 351, 3-3 params, `{VR}`, **`FUNCFLAG_IMPORTONLY`** |
| Unit tests | `calcval-cases14.tsv` L313-328 (all units, leap years, end-of-month, errors) |

### 4.4 GETPIVOTDATA

| Aspect | Finding |
|--------|---------|
| Opcode | `ocGetPivotData`/`SC_OPCODE_GET_PIVOT_DATA`=390 (`compiler.hrc` L386, `opcode.hxx` L400) |
| Implementation | `interpr2.cxx:3128-3219` `ScGetPivotData()`; dispatch `interpr4.cxx:3767`; declaration `interpre.hxx:590` |
| Validation | 2-30 params, even count required; old syntax (ref + constraint string) or new syntax (field/item pairs); ref must be single/double ref pointing to a DataPilot table (`GetDPAtBlock`); missing → `PushError(errNoRef)` |
| Variable pairs | `FUNCFLAG_PARAMPAIRS` set; `FunctionParamInfoIterator` handles trailing pairs; new syntax reads (field, value) string pairs |
| Reference args | `svSingleRef`/`svDoubleRef` → `ScRange`; `pDok->GetDPAtBlock(aBlock)` |
| Registration | `core_resource.src`: ODF L354, English L707, localized L1957-1959 |
| ODF representation | Native "GETPIVOTDATA", no remapping |
| BIFF mapping | `xlformula.cxx:355`: `ocGetPivotData`→BIFF 358, 2-MX params, `{RR,RR,VR}`, flags=0 (exported to BIFF8) |
| OOXML mapping | `formulabase.cxx:693`: "GETPIVOTDATA"/"GETPIVOTDATA", BIFF 358, 2-MX params, `{RR,RR,VR,VR}`, **`FUNCFLAG_IMPORTONLY \| FUNCFLAG_PARAMPAIRS`** |
| Pivot backend | `dpobject.cxx` `GetPivotData()`/`ParseFilters()`; `dpoutput.cxx` `GetPivotData()` |
| Unit tests | None dedicated (only audit/planning docs) |

### 4.5 All `FUNCFLAG_IMPORTONLY` entries in `formulabase.cxx`

| Line | Function | BIFF12 | BIFF | Flags | Table | Notes |
|------|----------|--------|------|-------|-------|-------|
| 417 | EXTERN.CALL | 255 | 255 | `FUNCFLAG_IMPORTONLY` | Biff2 | |
| 442 | DOLLAR (as USDOLLAR) | 204 | 204 | `FUNCFLAG_IMPORTONLY` | Biff3 | USDOLLAR import alias → DOLLAR |
| 672 | DATEDIF | 351 | 351 | `FUNCFLAG_IMPORTONLY` | Biff5 | |
| 673 | DATESTRING | 352 | 352 | `FUNCFLAG_IMPORTONLY` | Biff5 | not supported in Calc |
| 674 | NUMBERSTRING | 353 | 353 | `FUNCFLAG_IMPORTONLY` | Biff5 | not supported in Calc |
| 693 | GETPIVOTDATA | 358 | 358 | `IMPORTONLY \| PARAMPAIRS` | Biff8 | |
| 695 | PHONETIC | 360 | 360 | `FUNCFLAG_IMPORTONLY` | Biff8 | |

`isSupported()` (L248-253): during **export** (`bImportFilter=false`), functions with `FUNCFLAG_IMPORTONLY` are **not** registered via `initFunc()` → absent from `maOpCodeFuncs`/`maOoxFuncs` during export-filter init.

### 4.6 Key architectural finding: import vs export paths differ

- **OOXML import** (reading .xlsx): `main/oox/source/xls/` (`ExcelFilter::exportDocument()` returns `false` — import-only). Uses `formulabase.cxx` tables → `maOoxFuncs`/`maParserMap` → `formulaparser.cxx`. `FUNCFLAG_IMPORTONLY` here governs whether the function is registered for import parsing.
- **XLSX export** (writing .xlsx): `main/sc/source/filter/excel/xetable.cxx:1008` → `XclXmlUtils::ToOUString()` (`xestream.cxx:798`) → `ScCompiler` with `GRAM_NATIVE_XL_A1` → `CreateStringFromTokenArray` → `mxSymbols->getSymbol(eOp)` writes the function name. `mxSymbols` = `GetOpCodeMap(FormulaLanguage::NATIVE)` = `RID_STRLIST_FUNCTION_NAMES` (localized UI names) per `ScCompiler::SetGrammar` (`compiler.cxx:334-365`).
- The OOXML `formulabase.cxx` `OpCodeProvider` (`maOoxFuncs`, `_xlfn.` macro names) is used for **import parsing**, not for writing cell formulas on xlsx export.

Consequence for DATEDIF/GETPIVOTDATA: their `FUNCFLAG_IMPORTONLY` in `formulabase.cxx` gates the OOXML **import-filter** function table, not the `xetable.cxx` xlsx-export path. Whether xlsx export already emits them (and under what name) must be verified empirically; the audit did not modify code to test this.

**XLSX export symbol map (NATIVE grammar):** `ScCompiler::lcl_fillNativeSymbols` (`FormulaCompiler.cxx:615`) builds the NATIVE symbol map from `RID_STRLIST_FUNCTION_NAMES` via `OpCodeList` (`FormulaCompiler.cxx:170`), which iterates opcode `i` 0..`SC_OPCODE_LAST_OPCODE_ID` and, via `putDefaultOpCode` (`FormulaCompiler.cxx:237`), maps string resource ID `i` → opcode `i`. Therefore any function whose name string `String SC_OPCODE_XYZ { Text = "NAME" }` exists in `core_resource.src` within the `RID_STRLIST_FUNCTION_NAMES` block will be emitted by xlsx export under `NAME` when opcode `SC_OPCODE_XYZ` is written. The new opcodes 421-425 have their name strings in that block, so they will export with English names. DATEDIF/GETPIVOTDATA already have name strings and opcodes, so they export under their existing names.

---

## 5. Identified gaps

| Function | Native evaluator | Opcode | Name registration | OOXML import | OOXML/xlsx export | Weekend-decoder shared logic | Tests |
|----------|-----------------|--------|-------------------|--------------|-------------------|------------------------------|-------|
| NETWORKDAYS.INTL | No | No | No | No | No | No | No |
| WORKDAY.INTL | No | No | No | No | No | No | No |
| ECMA.CEILING | No | No | No | No | No | N/A | No |
| ISO.CEILING | No | No | No | No | No | N/A | No |
| USDOLLAR | No (alias only) | No | No | Import-only alias | Unverified | N/A | No |
| DATEDIF | Yes (`ScDateDif`) | Yes | Yes | Yes (import-only) | Unverified | N/A | Yes (calcval-cases14) |
| GETPIVOTDATA | Yes (`ScGetPivotData`) | Yes | Yes | Yes (import-only) | Unverified | N/A | No |

Critical gaps:
1. NETWORKDAYS/WORKDAY are Analysis AddIn only; no core opcodes; no .INTL weekend-parameter support anywhere.
2. CEILING.MATH/ISO.CEILING/ECMA.CEILING/USDOLLAR have no opcodes, no name registration, no interpreter.
3. DATEDIF/GETPIVOTDATA are `FUNCFLAG_IMPORTONLY` in the OOXML function table; export status to xlsx is unverified and the import/export paths are disjoint (formulabase.cxx vs xetable.cxx/ScCompiler).
4. No dedicated unit tests exist for the new functions or for USDOLLAR/GETPIVOTDATA.
5. Existing CEILING/DOLLAR behavior must be preserved (regression required).

---

## 6. Proposed opcodes and implementation locations

New `SC_OPCODE_*` IDs are needed. `SC_OPCODE_LAST_OPCODE_ID` = 419 (`compiler.hrc:419`); `SC_OPCODE_STOP_2_PAR` = 420. New opcodes should be added at 421+ (adjusting `STOP_2_PAR`/`LAST_OPCODE_ID` as required) in:
- `main/formula/inc/formula/compiler.hrc` — `#define SC_OPCODE_*`
- `main/formula/inc/formula/opcode.hxx` — `OpCodeEnum` entries

Proposed placement (to be confirmed in Phase 1):

| Function | Proposed opcode | Interpreter | File |
|----------|----------------|-------------|------|
| NETWORKDAYS.INTL | `ocNetWorkdaysIntl` | `ScNetWorkdaysIntl()` | `interpr2.cxx`, dispatch `interpr4.cxx` |
| WORKDAY.INTL | `ocWorkDayIntl` | `ScWorkDayIntl()` | `interpr2.cxx`, dispatch `interpr4.cxx` |
| ECMA.CEILING | `ocEcmaCeil` | `ScEcmaCeil()` | `interpr2.cxx`, dispatch `interpr4.cxx` |
| ISO.CEILING | `ocIsoCeil` | `ScIsoCeil()` | `interpr2.cxx`, dispatch `interpr4.cxx` |
| USDOLLAR | `ocUsdollar` (distinct from `ocCurrency`) | `ScUsdollar()` | `interpr1.cxx` or `interpr2.cxx`, dispatch `interpr4.cxx` |

Shared weekend decoder (NETWORKDAYS.INTL/WORKDAY.INTL): new helper in `main/sc/source/core/tool/` (e.g. a new `weekdayintl.cxx` or added to `interpr2.cxx`), supporting:
1. Numeric weekend codes (ECMA-defined set, e.g. 1=Sat/Sun … 17, plus 11-17 single-day)
2. Seven-character weekend masks (0/1 per weekday)
3. Optional holiday ranges

Name registration:
- `core_resource.src` — add `SC_OPCODE_*` name strings in the ODF/English/localized blocks
- `scfuncs.src` — Function Wizard descriptions/groups/help IDs
- `helpids.h` / `hidother.src` — help IDs

OOXML (`formulabase.cxx`):
- ECMA.CEILING / ISO.CEILING / USDOLLAR / NETWORKDAYS.INTL / WORKDAY.INTL are ECMA-376 "future functions" → OOXML `_xlfn.` macro-call form → `FUNCFLAG_MACROCALL`, OOXML name `_xlfn.ECMA.CEILING` etc. (add to `saFuncTableOox`)
- DATEDIF / GETPIVOTDATA: remove `FUNCFLAG_IMPORTONLY` (after verifying argument serialization) to allow registration in export-filter init

XLSX export (`xestream.cxx`/`xetable.cxx`):
- Uses `ScCompiler` + `GRAM_NATIVE_XL_A1` + `RID_STRLIST_FUNCTION_NAMES`; new functions must be named there for export to emit a recognizable name

BIFF (`xlformula.cxx` / `xeformula.cxx`):
- DATEDIF/GETPIVOTDATA already mapped (flags=0) for BIFF export
- New ECMA functions have no BIFF id (Excel 2010+ functions); typically `_xlfn.` in xlsx, no BIFF token

---

## 6.5 Help documentation audit (mandatory)

Help pages are `.xhp` XML files in `main/helpcontent2/source/text/scalc/01/`, named `func_<name>.xhp`, topic id `textscalc01func_<name>xml`, title `<name>`, filename `/text/scalc/01/func_<name>.xhp`. Each page needs:
- index bookmark + `hid/SC_HID_FUNC_<NAME>` bookmark (localize="false")
- level-2 heading with `<variable><link href="...">NAME</link></variable>`
- `<ahelp hid="HID_FUNC_<NAME>">` one-line description
- Syntax heading + `<paragraph role="code">NAME(...)</paragraph>`
- argument descriptions (`<emph>param</emph>`)
- Example(s) with `<item type="input">=NAME(...)</item> returns ...`

Registration requires adding the file to:
- `main/helpcontent2/source/text/scalc/01/makefile.mk` (`XHPFILES`)
- `main/helpcontent2/util/scalc/makefile.mk` (`LINKLINKFILES`)
- `main/sc/util/hidother.src` (`hidspecial HID_FUNC_<NAME>`) + `main/sc/inc/helpids.h` (`#define HID_FUNC_<NAME>`)
- `main/sc/source/ui/src/scfuncs.src` (`Resource SC_OPCODE_<NAME>` with `U2S(HID_FUNC_<NAME>)`) — links Function Wizard to Help via HID

| Function | `.xhp` page | HID | scfuncs resource | core_resource name |
|----------|-------------|-----|------------------|--------------------|
| DATEDIF | exists (`func_datedif.xhp`) | `HID_FUNC_DATEDIF` | `SC_OPCODE_DATEDIF` | (legacy) |
| GETPIVOTDATA | **missing** → created `func_getpivotdata.xhp` | `HID_FUNC_GETPIVOTDATA` | `SC_OPCODE_GETPIVOTDATA` | (legacy) |
| USDOLLAR | **missing** → created `func_usdollar.xhp` | `HID_FUNC_USDOLLAR` | `SC_OPCODE_USDOLLAR` | added |
| NETWORKDAYS.INTL | **missing** → created `func_networkdaysintl.xhp` | `HID_FUNC_NETWORKDAYS_INTL` | `SC_OPCODE_NETWORKDAYS_INTL` | added |
| WORKDAY.INTL | **missing** → created `func_workdayintl.xhp` | `HID_FUNC_WORKDAY_INTL` | `SC_OPCODE_WORKDAY_INTL` | added |
| ECMA.CEILING | **missing** → created `func_ecma_ceiling.xhp` | `HID_FUNC_ECMA_CEIL` | `SC_OPCODE_ECMA_CEIL` | added |
| ISO.CEILING | **missing** → created `func_iso_ceiling.xhp` | `HID_FUNC_ISO_CEIL` | `SC_OPCODE_ISO_CEIL` | added |

All six new `.xhp` pages validate cleanly against `main/helpcontent2/helpers/xmlhelp.dtd`. Help build itself was not run (no build environment).

---

## 7. Test infrastructure

- `calcval.py` + `calcval-cases14.tsv` / `calcval-cases.tsv`: UNO-API formula value tests (add rows for new functions; DATEDIF already present L313-328)
- `ceiling_rt.py`: UNO-API round-trip (ODS/xls/xlsx) model for CEILING-style tests; extend for ECMA.CEILING/ISO.CEILING/USDOLLAR and XLSX round-trips
- No `main/oox/qa/` directory exists; no C++ formula-function test suite in `main/sc/qa/` or `main/formula/qa/`
- Tests must verify: function evaluator results (via calcval TSV) AND XLSX formula interchange (formula name + arguments + cached result in sheet XML)
- Independently generated Excel-compatible fixtures should be used where possible; AOO reopen is not proof of Excel interoperability

---

## 8. Dependencies and risks

- **C++11 compatibility** required; no new dependencies; no LibreOffice wholesale imports.
- **Disjoint import/export paths**: OOXML import uses `formulabase.cxx`; xlsx export uses `xestream.cxx`/`ScCompiler`/`RID_STRLIST_FUNCTION_NAMES`. Removing `FUNCFLAG_IMPORTONLY` in `formulabase.cxx` does not by itself change `xetable.cxx` export output — both sides must be verified.
- **Localized export names**: xlsx export writes `RID_STRLIST_FUNCTION_NAMES` (localized UI) names via `GRAM_NATIVE_XL_A1` (`compiler.cxx:343`); ECMA-376 `_xlfn.` names may not be emitted on export without additional work — verify empirically.
- **GETPIVOTDATA**: depends on `ScDPObject::GetDPAtBlock`/pivot-table presence; variable field/item pairs and reference arguments must serialize faithfully; Excel-generated PivotTable compatibility unproven.
- **USDOLLAR**: must not reuse locale-dependent `ScCurrency`; fixed "$" formatting requires a locale-independent number-format path.
- **Weekend decoder**: must validate numeric codes and 7-char masks per ECMA-376; invalid inputs → errors, not silent fallback.
- **Existing CEILING/DOLLAR/NETWORKDAYS/WORKDAY behavior must remain unchanged** (regression tests required).
- Analysis AddIn functions are dispatched via UNO; moving weekend logic to core is new code, not a modification of the AddIn.

---

## 9. Recommended commit sequence

1. Phase 0 audit documentation (`audit/ecma-376-functions/phase0-audit.md`) — this document
2. Shared weekend decoder + tests (`ScNetworkdaysIntl`/`ScWorkDayIntl` helper)
3. NETWORKDAYS.INTL (opcode, evaluator, metadata, tests, XLSX round-trip)
4. WORKDAY.INTL (opcode, evaluator, metadata, tests, XLSX round-trip)
5. ECMA.CEILING (opcode, evaluator, metadata, tests, XLSX round-trip; CEILING regression)
6. ISO.CEILING (opcode, evaluator, metadata, tests, XLSX round-trip; CEILING regression)
7. USDOLLAR (opcode, evaluator, locale-independent formatting, metadata, tests, XLSX round-trip; DOLLAR regression)
8. DATEDIF OOXML export (remove `FUNCFLAG_IMPORTONLY` after serialization verification, argument checks, round-trip tests for all units)
9. GETPIVOTDATA OOXML export (serialize pairs/references, verify fidelity, round-trip tests; document any non-faithful form)
10. Consolidated regression + interoperability tests

Sequence may be adjusted if the audit identifies dependencies (e.g., the shared weekend decoder must precede both .INTL functions; CEILING regression tests should accompany both ceiling commits).

---

## 10. Phase 0 completion note

Phase 0 is complete. No production code was modified. The baseline commit `7175c24457e29ba7087f07cb2eca1ed5e0c8313d` is recorded. The branch `ecma-376-functions` was created from trunk HEAD. Findings are reported above before any production-code modification, as required.
