# Apache OpenOffice — Excel PivotTable / DataPilot Interoperability Audit

**Branch:** `ecma-376-functions`
**HEAD commit:** `7175c24457` (configure: raise GTK2 minimum to 2.18)
**Working tree:** Has pre-existing uncommitted ECMA-376 function changes (14 modified + 12 new files). **All preserved — no modifications, resets, stashes, or commits made during this audit.**
**Audit type:** Read-only source audit. No production code modified. No runtime verification performed (no build environment available).

---

## 1. Phase 0 — Baseline and Source Inventory

### 1.1 Repository state

| Item | Value |
|------|-------|
| Branch | `ecma-376-functions` |
| HEAD | `7175c24457` |
| Working tree | Dirty: ECMA-376 function implementation changes present (see `git status`) |
| Pre-existing changes | Preserved untouched |

### 1.2 Source inventory — OOXML PivotTable import (`main/oox/source/xls/`)

| File | Classes | Role | Lines |
|------|---------|------|-------|
| `pivotcachebuffer.cxx` | `PivotCache`, `PivotCacheBuffer`, `PivotCacheField`, `PivotCacheItem` | Pivot cache definition + source resolution + cache records | 1560 |
| `pivotcachefragment.hxx` | `PivotCacheDefinitionFragment` | SAX handler for pivotCacheDefinition parts | (header) |
| `pivottablebuffer.cxx` | `PivotTable`, `PivotTableField`, `PivotTableFilter`, `PivotTableBuffer` | Pivot table definition → DataPilot conversion | 1562 |
| `pivottablefragment.hxx` | `PivotTableFragment`, `PivotTableFieldContext`, `PivotTableFilterContext` | SAX handler for pivotTable parts | (header) |
| `workbookfragment.cxx` | `WorkbookFragment` | Registers pivotCache relationships (cacheId → fragment path) | 763 |
| `worksheetfragment.cxx` | `WorksheetFragment` | Imports PivotTableFragment per pivotTable relation on a sheet | — |
| `workbookhelper.cxx` | `WorkbookHelper` | Holds `mxPivotCaches`/`mxPivotTables`; calls `finalizeImport()` on both | — |

### 1.3 Source inventory — DataPilot core (`main/sc/source/core/data/`)

| File | Classes | Role |
|------|---------|------|
| `dpobject.cxx` | `ScDPObject` | DataPilot object; `GetDPAtBlock()`, `GetPivotData()`, `ParseFilters()` |
| `dpoutput.cxx` | `ScDPOutput` | DataPilot output/result generation; `GetPivotData()` |
| `dpcachetable.cxx` | `ScDPCacheTable` | Cache table / source data |
| `dpgroup.cxx` | `ScDPGroupDateFilter` | Date/numeric grouping |
| `dpsdbtab.cxx` | — | Database/source table support |
| `documen3.cxx` | `ScDocument` | `GetDPAtCursor()`, `GetDPAtBlock()` |

### 1.4 UNO DataPilot interfaces

| Interface | Role |
|-----------|------|
| `com.sun.star.sheet.XDataPilotTablesSupplier` | Provides `getDataPilotTables()` |
| `com.sun.star.sheet.XDataPilotTables` | `createDataPilotDescriptor()`, `insertNewByName()` |
| `com.sun.star.sheet.XDataPilotDescriptor` | DataPilot configuration (source range, properties) |
| `com.sun.star.sheet.XDataPilotTable` | Inserted/editable DataPilot table |
| `com.sun.star.sheet.XDataPilotField` | Individual field orientation/aggregation |

### 1.5 Legacy BIFF import (NOT OOXML — separate code path)

| File | Classes | Role |
|------|---------|------|
| `main/sc/source/filter/excel/xipivot.cxx` | `XclImpPivotCache`, `XclImpPivotTable`, `XclImpPTField` | Legacy BIFF (`.xls`) pivot table import |

### 1.6 XLSX export — NONE FOUND

Searched `main/sc/source/filter/excel/xestream.cxx`, `xetable.cxx`, `xeformula.cxx`, and all of `main/oox/` for pivot table export/write code. **Zero matches.** There is no XLSX export path for pivot tables. Confirmed by grepping for `writePivot`, `exportPivot`, `PivotTable`, `DataPilot` in the Excel export filter files — no results.

### 1.7 Existing tests and fixtures

| Item | Path | Notes |
|------|------|-------|
| DataPilot QA tests | `main/sc/qa/complex/dataPilot/` | `CheckDataPilot.java`, interface test wrappers; UNO-API level, not OOXML round-trip |
| GETPIVOTDATA test | `test/odf-validate/getpivotdata_rt.py` | Created during ECMA-376 work; parser/export test only (no real PivotTable) |
| PivotTable OOXML fixtures | None found | No `.xlsx` pivot table test fixtures in `test/` |

---

## 2. Phase 1 — OOXML Package Import

### 2.1 Relationship graph resolution

The import follows this chain:

```
xl/workbook.xml
  └─ <pivotCaches><pivotCache r:id="rIdN" cacheId="1"/>
       └─ xl/_rels/workbook.xml.rels
            └─ Relationship rIdN → xl/pivotTables/pivotTable1.xml (or pivotCache)

xl/worksheets/sheet1.xml
  └─ (no direct pivot table element; pivot tables are separate parts)
       └─ xl/worksheets/_rels/sheet1.xml.rels
            └─ Relationship rIdM → xl/pivotTables/pivotTable1.xml

xl/pivotTables/pivotTable1.xml
  └─ <pivotTableDefinition cacheId="1" ...>
       └─ xl/pivotTables/_rels/pivotTable1.xml.rels
            └─ Relationship → xl/pivotCache/pivotCacheDefinition1.xml

xl/pivotCache/pivotCacheDefinition1.xml
  └─ <cacheSource><worksheetSource ref="..." sheet="..."/>
       or <cacheSource><externalSource .../>
xl/pivotCache/pivotCacheRecords1.xml
```

### 2.2 Entry points

**Workbook level** (`workbookfragment.cxx`):
- `WorkbookFragment::importPivotCache()` (line 326) — reads `pivotCache` element's `r:id` and `cacheId` attributes
- `WorkbookFragment::importPivotCacheDefFragment()` (line 353) — **lazy registration only**: stores `cacheId → fragment path` mapping via `getPivotCaches().registerPivotCacheFragment()`. Does NOT import the fragment yet.
- `WorkbookFragment::finalizeImport()` (line 647 via `workbookhelper.cxx`) — calls `getPivotTables().finalizeImport()` and `getPivotCaches().finalizeImport()`

**Worksheet level** (`worksheetfragment.cxx`):
- Line 477-479 — gets all relations of type `pivotTable`, imports a `PivotTableFragment` for each

**Pivot table level** (`pivottablebuffer.cxx`):
- `PivotTableBuffer::finalizeImport()` (line 1554) — iterates all tables, calls `PivotTable::finalizeImport()`
- `PivotTable::finalizeImport()` (line 1353) — creates the DataPilot object (see Section 3)

**Pivot cache level** (`pivotcachebuffer.cxx`):
- `PivotCacheBuffer::importPivotCacheFragment()` (line 1483) — lazy import: on first call for a cacheId, creates `PivotCache`, imports `PivotCacheDefinitionFragment` for the registered fragment path, returns the cache. Subsequent calls return the cached object (shared cache support).
- `PivotCache::finalizeImport()` (line 1210) — resolves source range by source type

### 2.3 Cache ID and relationship ID resolution

| Step | Mechanism | File:Line |
|------|-----------|-----------|
| cacheId → fragment path | `PivotCacheBuffer::registerPivotCacheFragment(nCacheId, fragmentPath)` | `workbookfragment.cxx:356`, `pivotcachebuffer.cxx:1456` |
| Fragment path → import | `importOoxFragment(new PivotCacheDefinitionFragment(...))` | `pivotcachebuffer.cxx:1506` |
| cacheId → PivotCache object | `maCaches` map keyed by cacheId | `pivotcachebuffer.cxx:1495` |
| Shared cache | Multiple pivotTables referencing same cacheId return same `PivotCache*` | `pivotcachebuffer.cxx:1494-1496` |

### 2.4 Multiple caches / multiple PivotTables

- **Multiple caches supported:** `maCaches` is a map keyed by `sal_Int32` cacheId; multiple distinct cacheIds can coexist.
- **Multiple PivotTables per cache supported:** `importPivotCacheFragment()` returns the same `PivotCache*` for repeated calls with the same cacheId (`pivotcachebuffer.cxx:1494-1496`).
- **PivotTable → cache linkage:** `maDefModel.mnCacheId` set from `cacheId` attribute (`pivottablebuffer.cxx:1044`); resolved at `finalizeImport()` via `importPivotCacheFragment(maDefModel.mnCacheId)` (`pivottablebuffer.cxx:1357`).

### 2.5 Missing/invalid/dangling relationship handling

| Scenario | Handling | File:Line | Assessment |
|----------|----------|-----------|------------|
| Unknown cacheId (no fragment path registered) | `importPivotCacheFragment()` returns `0` (null) | `pivotcachebuffer.cxx:1500-1501` | Graceful — pivot table import fails silently at `finalizeImport()` |
| Invalid cacheId (-1) | `registerPivotCacheFragment` asserts `nCacheId >= 0` | `pivotcachebuffer.cxx:1458` | Debug assert only; release builds may proceed with invalid id |
| Missing sheet for internal source | `prepareSourceDataSheet()` creates dummy "DPCache_<name>" sheet | `pivotcachebuffer.cxx:1399-1403` | Graceful degradation |
| External source without relation | `finalizeExternalSheetSource()` checks `bHasRelation`; no sheet prepared if missing | `pivotcachebuffer.cxx:1412-1420` | Graceful — no source data |
| `mbInvalid` flag on cache definition | Read but not acted upon in finalizeImport | `pivotcachebuffer.cxx:1058` | Partially consumed |

### 2.6 Cache records

- `PivotCache::importPCRecord()` (line 1295) reads individual cache records during fragment import
- Records are written to cells via `writeSourceDataCell()` (line 1284) when materializing a dummy source sheet
- **For internal worksheet sources:** cache records are NOT written to cells — the source range points to the original worksheet data
- **For external/deleted sources:** cache records ARE written to a new "DPCache_<name>" sheet (`prepareSourceDataSheet()` + `importPCRecord`)

### 2.7 Element consumption classification

| Element | Status | Notes |
|---------|--------|-------|
| `pivotCaches` / `pivotCache` (workbook.xml) | Fully consumed | Registered as lazy fragment (workbookfragment.cxx:326-357) |
| `pivotTableDefinition` (pivotTable.xml) | Fully consumed | `importPivotTableDefinition()` reads 34 attributes (pivottablebuffer.cxx:1031-1081) |
| `location` | Fully consumed | `importLocation()` sets destination range (line 1083-1090) |
| `rowFields` / `colFields` / `pageFields` / `dataFields` | Fully consumed | Import methods at lines 1093-1125 |
| `pivotField` (field name, axis, subtotal) | Fully consumed | `PivotTableField::importPivotField()` (line 326) |
| `items` / `item` | Fully consumed | `PivotTableField::importItem()` (line 361) |
| `pivotTableStyle` | Read, stored | Not applied to DataPilot (style names not mapped) |
| `cacheSource` / `worksheetSource` | Fully consumed | `importWorksheetSource()` (pivotcachebuffer.cxx:1076) |
| `cacheSource` / `externalSource` | Partially consumed | Source type read; external consolidation/scenario NOT supported (pivotcachebuffer.cxx:1247-1253) |
| `cacheRecords` | Fully consumed | Records imported to dummy sheet if external |
| `missingItemsLimit`, `refreshOnLoad`, `enableRefresh` | Read, stored | `mbRefreshOnLoad`, `mbEnableRefresh` in `maDefModel` (line 1060-1062) |
| `rowGrandTotals` / `colGrandTotals` | Consumed | Applied via `PROP_RowGrand`/`PROP_ColGrand` (line 1382-1383) |
| Calculated fields / items | Unknown / not audited | Not seen in import code reviewed |
| Conditional formatting in pivot | Ignored | No handling found |

---

## 3. Phase 2 — DataPilot Conversion

### 3.1 Conversion entry point

`PivotTable::finalizeImport()` (`pivottablebuffer.cxx:1353`) creates a **real, editable DataPilot object**:

1. Validates destination location range (line 1355)
2. Resolves pivot cache via `importPivotCacheFragment(maDefModel.mnCacheId)` (line 1357)
3. Checks `mpPivotCache->isValidDataSource()` and non-empty name (line 1358)
4. Clears destination area (lines 1361-1369)
5. Creates `XDataPilotDescriptor` via `xDPTables->createDataPilotDescriptor()` (line 1376)
6. Sets source range from `mpPivotCache->getSourceRange()` (line 1377)
7. Sets tag (line 1378)
8. Sets global properties: `PROP_ColumnGrand`, `PROP_RowGrand`, `PROP_ShowFilterButton=false`, `PROP_DrillDownOnDoubleClick` (lines 1381-1385)
9. Finalizes all fields (finds field names, creates grouping fields) (line 1388)
10. Converts row fields (line 1391-1393), column fields (1395-1398), page fields (1400-1403), hidden fields (1406-1413)
11. Converts data fields with aggregation functions (line 1415-1418)
12. Finalizes filters (line 1420-1421)
13. Inserts via `xDPTables->insertNewByName(maDefModel.maName, aPos, mxDPDescriptor)` (line 1431)

### 3.2 Source range and source type

| Source type | Supported? | Handling | File:Line |
|-------------|------------|----------|-----------|
| Internal worksheet | Yes | Resolves to original worksheet cell range | `finalizeInternalSheetSource()` (pivotcachebuffer.cxx:1368) |
| External worksheet | Partial | Materializes cache records into new "DPCache_<sheet>" sheet | `finalizeExternalSheetSource()` (line 1412) |
| Consolidation | No | `break` — no handling | `finalizeImport()` (line 1249-1250) |
| Scenario | No | `break` — no handling | `finalizeImport()` (line 1251-1252) |
| Defined name / table | Yes (internal only) | Resolved via `getDefinedNames()` / `getTables()` | `finalizeInternalSheetSource()` (line 1374-1389) |

### 3.3 Field conversion matrix

| Excel concept | DataPilot equivalent | Status | File:Line |
|--------------|---------------------|--------|-----------|
| Row fields | `DataPilotFieldOrientation_ROW` | Fully converted | `convertRowField()` (pivottablebuffer.cxx:592) |
| Column fields | `DataPilotFieldOrientation_COLUMN` | Fully converted | `convertColField()` (line 597) |
| Page/filter fields | `DataPilotFieldOrientation_PAGE` | Fully converted | `convertPageField()` (line 607) |
| Hidden fields | `DataPilotFieldOrientation_HIDDEN` | Fully converted | `convertHiddenField()` (line 602) |
| Data fields | `DataPilotFieldOrientation_DATA` | Fully converted | `convertDataField()` (line 656) |
| Aggregation function (SUM, COUNTA, etc.) | `GeneralFunction` | Mapped via `setBiffSubtotal()` | `convertDataField()` (line 688) |
| Grand totals | `PROP_RowGrand`/`PROP_ColGrand` | Applied (line 1382-1383) | — |
| Filter button | `PROP_ShowFilterButton=false` | Hardcoded false | `finalizeImport()` (line 1384) |
| Drill down | `PROP_DrillDownOnDoubleClick` | From `mbEnableDrill` | `finalizeImport()` (line 1385) |
| Date/numeric grouping | `ScDPGroupDateFilter` | Supported | `finalizeDateGroupingImport()` (line 1441) |
| Parent grouping | `finalizeParentGroupingImport()` | Supported | `pivottablebuffer.cxx:1447` |
| Filters (Top10, etc.) | `PivotTableFilter::finalizeImport()` | Supported | `pivottablebuffer.cxx:954` |

### 3.4 Features with no DataPilot equivalent

| Feature | What AOO does | File:Line |
|---------|---------------|-----------|
| `pivotTableStyle` | Read into `maDefModel.maPivotTableStyle`, not applied | `pivottablebuffer.cxx:1041` |
| `showError` / `errorCaption` | Read, stored | `maDefModel.mbShowError` / `maErrorCaption` (line 1051, 1038) |
| `showMissing` / `missingCaption` | Read, stored | `maDefModel.mbShowMissing` / `maMissingCaption` (line 1052, 1039) |
| `subtotalHiddenItems` | Read, stored | `maDefModel.mbSubtotalHiddenItems` (line 1063) |
| `fieldPrintTitles` / `itemPrintTitles` | Read, stored | Lines 1066-1067 |
| `mergeItem`, `showEmptyRow/Col` | Read, stored | Lines 1068-1071 |
| `fieldListSortAsc`, `customListSort` | Read, stored | Lines 1072-1073 |
| `applyNumFmt`/`applyFont`/`applyAlignment`/etc. | Read, stored | Lines 1074-1080 |
| `dataCaption`, `grandTotalCaption`, etc. | Read, stored | Lines 1033-1037 |

### 3.5 Object classification

| Scenario | Result | Classification |
|----------|--------|----------------|
| Excel PivotTable with internal worksheet source | Real editable DataPilot object at destination range | **Real editable DataPilot object** |
| Excel PivotTable with external source | DataPilot object with source data materialized to "DPCache_<sheet>" sheet | **Real editable DataPilot object** (source data copied) |
| Excel PivotTable with consolidation/scenario source | Import fails (no DataPilot created) | **Not imported** |
| Missing/invalid cache relationship | No DataPilot created | **Partially reconstructed / lost** |

---

## 4. Phase 3 — Refresh and Source Data

### 4.1 Refresh support

| Question | Answer | Evidence |
|----------|--------|----------|
| Original source range associated? | Yes — `mxDPDescriptor->setSourceRange(mpPivotCache->getSourceRange())` | `pivottablebuffer.cxx:1377` |
| Refresh reads current worksheet data? | Source range points to original worksheet; refresh would re-read from that range | Source range preserved (line 1377) |
| External connections supported? | Partial — external sheet source materialized to dummy sheet; no live external connection | `finalizeExternalSheetSource()` (line 1412) |
| Refresh alters/discards config? | No evidence in import code that refresh modifies configuration | Source-level assessment |
| Multiple PivotTables sharing cache? | Same `PivotCache*` shared; each creates its own DataPilot | `importPivotCacheFragment()` (line 1494-1496) |
| Source range changes? | DataPilot bound to source range at import; no mechanism detected to track source range changes | Source-level assessment |

### 4.2 Refresh settings consumed

| Attribute | Consumed? | File:Line |
|-----------|-----------|-----------|
| `refreshOnLoad` | Read into `maDefModel.mbRefreshOnLoad` | `pivotcachebuffer.cxx:1060` |
| `enableRefresh` | Read into `maDefModel.mbEnableRefresh` | `pivotcachebuffer.cxx:1062` |
| `saveData` | Read into `maDefModel.mbSaveData` | `pivotcachebuffer.cxx:1059` |
| `optimizeMemory` | Read into `maDefModel.mbOptimizeMemory` | `pivotcachebuffer.cxx:1061` |

**Assessment:** Refresh settings are read and stored but it is unclear from source review whether they are applied to the DataPilot descriptor properties. The `mxDPDescriptor` properties set (lines 1381-1385) do not include refresh-related properties. This is **source-level uncertainty** — runtime verification needed.

---

## 5. Phase 4 — XLSX Export and Preservation

### 5.1 Export support determination

**No XLSX export support for pivot tables exists.** Verified by searching:

| File | Pivot table references | Result |
|------|----------------------|--------|
| `main/sc/source/filter/excel/xestream.cxx` | 0 | No export |
| `main/sc/source/filter/excel/xetable.cxx` | 0 | No export |
| `main/sc/source/filter/excel/xeformula.cxx` | 0 | No export |
| All of `main/oox/source/xls/` | Import only (`pivotcachebuffer.cxx` `writeSource*` methods write to sheet during import, not export) | Import only |

The `writeSourceHeaderCells()`/`writeSourceDataCell()` methods in `pivotcachebuffer.cxx` (lines 1271-1293) write cache data to worksheet cells **during import** (to materialize external/deleted sources), not during export.

### 5.2 Round-trip scenarios

| Scenario | Export support | Assessment |
|----------|---------------|------------|
| 1. Open and immediately save without editing | **No pivot table data exported** | Visible cell values are saved (as ordinary cells), but no `pivotTableDefinition`, `pivotCacheDefinition`, or `pivotCacheRecords` parts are emitted |
| 2. Open, edit the DataPilot, save | **No pivot table exported** | Same as above — edits to DataPilot are lost on XLSX save |
| 3. Open, refresh the DataPilot, save | **No pivot table exported** | Same as above |

**Conclusion:** AOO does NOT export PivotTables to XLSX. Opening an Excel PivotTable and saving as XLSX produces a file with the **cached cell values only** — no pivot table structure, no cache, no relationships. This is **not round-trip compatible**.

---

## 6. Phase 5 — GETPIVOTDATA

### 6.1 Evaluator implementation

`ScInterpreter::ScGetPivotData()` (`main/sc/source/core/tool/interpr2.cxx:3543`):

**Argument forms:**
- **New syntax (Excel 2007+):** `GETPIVOTDATA(data_field, pivot_table, [field1, item1, ...])` — 2-30 params, even count, first param = data field name (string), second = reference
- **Old syntax:** `GETPIVOTDATA(pivot_table, constraint_string)` — 2 params, first = reference

**Key behavior:**
1. Validates even param count (line 3552)
2. Detects old syntax: 2 params where first is a ref (line 3556-3562)
3. New syntax: parses field/item string pairs (line 3573-3584); `mbValIsStr = sal_True` — **string values only**, no numeric constraint support (comment at line 3579)
4. Pops reference (single or double) → `ScRange aBlock` (lines 3590-3605)
5. **`pDok->GetDPAtBlock(aBlock)`** — finds the real DataPilot object at the given range (line 3609)
6. If no DP object → `failed` → error (line 3610-3611)
7. Old syntax: `pDPObj->ParseFilters()` (line 3616); New syntax: first param = data field name (line 3620)
8. `pDPObj->GetPivotData(aTarget, aFilters)` — actual data retrieval (line 3622)
9. Returns string or double result (lines 3624-3627)

### 6.2 Pivot table identification

- Uses `ScDocument::GetDPAtBlock()` (`documen3.cxx:228`) to locate `ScDPObject` at the reference range
- **Comment in code** (`interpr2.cxx:3506-3508`): "MS Excel docs claim to use the 'most recent' which is not exactly the same as what we do in ScDocument::GetDPAtBlock"

### 6.3 Error handling

| Condition | Result |
|-----------|--------|
| Odd param count | `goto failed` → error |
| Wrong param types | `goto failed` → error |
| No DataPilot at reference | `goto failed` → error (`NULL == pDPObj`) |
| ParseFilters fails | `goto failed` → error |
| GetPivotData fails | `goto failed` → error |

### 6.4 OOXML formula representation

- **Import:** Registered in `formulabase.cxx` with `FUNCFLAG_IMPORTONLY | FUNCFLAG_PARAMPAIRS` (BIFF id 358). Import-only flag restricts export-filter registration.
- **Export:** No XLSX export path for GETPIVOTDATA specifically (no pivot table export at all). The function name would be emitted via the standard opcode→name symbol map if export existed.

### 6.5 Parser/export vs calculation distinction

| Aspect | Status |
|--------|--------|
| Formula parser recognizes GETPIVOTDATA | Yes (OOXML import table) |
| Formula evaluator computes result | Yes, but **only if a real DataPilot object exists at the reference** |
| XLSX export of formula | No pivot table export; formula name export depends on general symbol map |
| Calculation against imported Excel PivotTable | Works **if** import created a real DataPilot object (which it does for internal/external worksheet sources) |

---

## 7. Phase 6 — Test Matrix Proposal

| # | Fixture | Verifies | Import | Usability | Calc | Refresh | Preservation |
|---|---------|----------|--------|-----------|------|---------|--------------|
| 1 | Basic Excel PivotTable, worksheet source | Import creates DataPilot | ✅ | ✅ | — | — | — |
| 2 | Multiple row and column fields | Field orientation conversion | ✅ | ✅ | — | — | — |
| 3 | Multiple data fields, various aggregation | Data field + aggregation mapping | ✅ | — | ✅ | — | — |
| 4 | Filters / page fields | Page field conversion | ✅ | ✅ | — | — | — |
| 5 | Date grouping | `finalizeDateGroupingImport` | ✅ | — | — | — | — |
| 6 | Numeric grouping | Grouping fields | ✅ | — | — | — | — |
| 7 | Subtotals and grand totals | `PROP_RowGrand`/`PROP_ColGrand` | ✅ | — | — | — | — |
| 8 | Multiple PivotTables, one cache | Shared `PivotCache*` | ✅ | — | — | — | — |
| 9 | Multiple independent caches | Multiple cacheIds | ✅ | — | — | — | — |
| 10 | Refresh after source data change | Refresh path | — | — | — | ✅ | — |
| 11 | GETPIVOTDATA vs imported PivotTable | `GetDPAtBlock` + `GetPivotData` | — | — | ✅ | — | — |
| 12 | External data source | Dummy sheet creation | ✅ | — | — | — | — |
| 13 | Open/save without editing | XLSX export | — | — | — | — | ❌ (no export) |
| 14 | Edit/save | XLSX export after edit | — | — | — | — | ❌ (no export) |
| 15 | Refresh/save | XLSX export after refresh | — | — | — | — | ❌ (no export) |

---

## 8. Known Data-Loss Risks

| Risk | Severity | Details |
|------|----------|---------|
| **No XLSX export of pivot tables** | Critical | Saving an imported Excel PivotTable as XLSX loses ALL pivot table structure — only cached cell values remain. Applies to all three scenarios (open/save, edit/save, refresh/save). |
| Consolidation/scenario sources not supported | Medium | PivotTables based on consolidation or scenario sources fail to import (no DataPilot created). |
| External connections | Medium | External sheet sources are materialized to a static "DPCache_<sheet>" sheet — no live connection, no refresh from external source. |
| `pivotTableStyle` lost | Low | Style name read but not applied to DataPilot. |
| Calculated fields/items | Unknown | Not seen in import code reviewed — may be lost. |
| Refresh settings applicability | Uncertain | `refreshOnLoad`/`enableRefresh` read but unclear if applied to DataPilot descriptor. |

---

## 9. Runtime Verification Requirements

The following cannot be determined from source review alone and require a build environment + Excel-created test files:

1. **Import:** Open an Excel-created `.xlsx` with a PivotTable; verify a real editable DataPilot object appears (not just static values).
2. **Field orientation:** Verify row/column/page/data fields appear with correct orientations in the DataPilot layout dialog.
3. **Aggregation:** Verify SUM/COUNTA/AVERAGE etc. produce correct results.
4. **GETPIVOTDATA calculation:** Verify `GETPIVOTDATA("Sales", $A$3, "Region", "North")` returns correct value against imported PivotTable.
5. **Refresh:** Modify source data, refresh DataPilot, verify results update.
6. **Export:** Save as XLSX; inspect `xl/pivotTables/` and `xl/pivotCache/` parts — confirm they are **absent** (confirming no export).
7. **Multiple caches:** Verify two PivotTables with different sources both import correctly.
8. **Shared cache:** Verify two PivotTables sharing one cache both import and reference the same source.

---

## 10. Confidence Levels

| Conclusion | Confidence | Basis |
|------------|------------|-------|
| OOXML PivotTable import creates real editable DataPilot objects | High | Source code trace: `createDataPilotDescriptor()` + `insertNewByName()` (`pivottablebuffer.cxx:1376,1431`) |
| No XLSX export of pivot tables | High | Zero pivot table references in all Excel export filter source files |
| Cache ID → fragment path → lazy import works | High | Clear code path (`workbookfragment.cxx:356` → `pivotcachebuffer.cxx:1506`) |
| Shared caches supported | High | `maCaches` map returns same object for repeated cacheId (`pivotcachebuffer.cxx:1494-1496`) |
| External sources materialized to dummy sheet | High | `prepareSourceDataSheet()` creates "DPCache_<sheet>" sheet (`pivotcachebuffer.cxx:1422-1438`) |
| Consolidation/scenario sources unsupported | High | Explicit `break` with no handling (`pivotcachebuffer.cxx:1249-1253`) |
| GETPIVOTDATA requires real DataPilot at reference | High | `GetDPAtBlock()` returns NULL → error (`interpr2.cxx:3609-3611`) |
| Refresh settings applied to DataPilot | Low | Settings read but not clearly applied to descriptor properties |
| Calculated fields/items supported | Unknown | Not found in reviewed import code |

---

## 11. Summary

**AOO can import Excel OOXML PivotTables as real, editable DataPilot objects** for worksheet-based and external sheet-based sources. The import path is complete: workbook.xml `pivotCache` relationships are registered lazily, worksheet-level `pivotTable` relations trigger `PivotTableFragment` import, and `PivotTable::finalizeImport()` converts the definition into a `com.sun.star.sheet.XDataPilotTable` via `insertNewByName()`.

**However, there is NO XLSX export support for pivot tables.** Opening an Excel PivotTable and saving as XLSX produces only the cached cell values — all pivot table structure, cache definitions, and relationships are lost. This affects all three scenarios (open/save, edit/save, refresh/save) equally.

**GETPIVOTDATA** has a working evaluator that operates on real DataPilot objects via `GetDPAtBlock()`, but its usefulness depends entirely on successful PivotTable import.

**Confidence:** High for import architecture and export absence; low-to-medium for refresh settings applicability and calculated field support (require runtime verification).
