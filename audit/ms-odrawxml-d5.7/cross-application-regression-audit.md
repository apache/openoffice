# D.5.7AF Follow-up — Cross-Application Diff and Regression Audit

Scope per review: (1) old-style bypass contexts, (2) inherited
`mc:Ignorable` semantics, (3) namespace-stack lifecycle, plus shared SAX
re-check. No broad new implementation; fixes below are limited to
concrete defects found (passthrough leaks and namespace-stack pop
asymmetry). **Not committed.**

## 1. Bypass-context impact assessment

All 102 `createFastChildContext` definitions in `oox/source` were
classified by behavior on an unhandled (qualified mc) token:

| Class | Count (approx.) | Behavior on `mc:AlternateContent` | Disposition |
|---|---|---|---|
| Hooked via base (`ContextHandler2`, `FragmentHandler`/`FragmentHandler2`, forwarding overrides) | ~25 | MCE router installed, delegate = parent | Covered + tested |
| Passthrough (`return this` default) | ~45 | Both Choice and Fallback subtrees processed by the context → **fallback leak** | **Fixed in this audit** (forwarding added, see below), except geometry subtree (below) |
| Fail-closed (`return 0`/null default) | ~30 | Whole AlternateContent subtree dropped → **eligible content loss** if AC legal there | Fixed for plausible locations (table/text/shape-properties/diagram/color-adjacent); remaining are schema-closed leaf contexts (below) |

### Fixes applied in this audit (concrete defects)

Passthrough leaks closed by adding the standard 3-line base
interception forwarding (`ContextHandler::createFastChildContext`
first) to 35 definitions in: diagram (DataModelContext [AF],
DiagramDefinitionContext, LayoutNodeContext), fill (GradientFill,
BlipFill), graphic (OleObjectGraphicData), hyperlink, spDef, table
styles (5), text properties (Character/Paragraph/Field/ListStyle/
Spacing/TabStop), theme (FontScheme, ThemeElements), and the PPT
timing cluster (SlideTiming, CommonTimeNode, TimeNodeList via
parents, AnimVariant, CommonBehavior, Cond, CondList, BuildList,
CustomShow(List), SlideMasterTextStyles, SlideTransition,
SoundAction, TimeAnimValueList, TimeTargetElement), plus
ConnectorShape/GraphicShape (redundant with ShapeContext hook).

Fail-closed drops closed at plausible-content locations (AF):
TableContext/TableRow/TableCell (already passthrough, now hooked),
TextBodyContext, TextParagraphContext, ShapePropertiesContext,
LinePropertiesContext — plus AF's new parser test
`AlternateContentInTextBody` (Impress now 7 tests).

### Remaining exclusions with evidence

- **Geometry subtree** (`customshapegeometry.cxx`: custGeom/preset/avLst/
  pathLst contexts): content models are closed sequences
  (`CT_CustomGeometry`: avLst?, gd*, ahLst?, cxnLst?, rect?, pathLst?;
  `CT_Path2DList`: path+). AlternateContent substitution is not a
  schema-valid child there, and no known producer emits AC inside
  geometry definitions. Current behavior (passthrough/drop by context)
  can therefore only trigger on schema-invalid input. Excluded
  deliberately; if a producer example appears, forwarding is a
  3-line-per-context follow-up.
- **Color leaf contexts** (`ColorContext`, `clrSchemeContext`,
  `ColorValueContext`): return null (fail-closed). `solidFill` etc.
  are single-choice content models; MCE §9 permits AC substitution in
  choice groups in principle, but no known producer emits AC around
  color elements inside fill/line properties in XLSX/PPTX (AC around
  the *containing shape* is the observed pattern, covered). Residual
  risk: valid-in-spec but producer-unobserved; documented, not fixed.
- **Timing**: was passthrough (leak); now fixed by forwarding (above).
  No parser test for timing sink (observable state requires full
  animation model); forwarding is behavior-identical for non-AC tokens.
- **Special handlers** (encryption, filter detection, relations,
  docprops): single-purpose token sets; AC not legal in those parts.
  Untouched.

## 2. Inherited `mc:Ignorable` semantics

Supported today (all apps):
- `Ignorable`/`ProcessContent`/`MustUnderstand` attributes **on**
  `mc:AlternateContent`, `mc:Choice`, `mc:Fallback` themselves
  (`MceAlternateContext::startFastElement` → `processIgnorable` etc.).

Unsupported (documented limitation, unchanged):
- Ancestor `Ignorable` (e.g. on `w:document`, `x:worksheet`, `p:sld`):
  not propagated into the MCE context. Precise impact:
  - *Writer*: unknown elements in selected branches go through
    `OOXMLFastContextHandler::createUnknownChildContext`, which
    returns a stream-connected copy → known descendants are imported.
    For prefixes the document declares Ignorable, spec says content
    *may* be dropped; importing known descendants matches
    ProcessContent-like behavior and is the pre-existing Writer
    behavior for ALL unknown elements (not MCE-specific).
  - *Calc/Impress (oox)*: unknown elements return null contexts →
    subtrees dropped. For Ignorable-declared extension namespaces
    this matches the spec's permitted outcome. For namespaces NOT
    declared ignorable, dropping unknown subtrees is also the
    pre-existing oox behavior.
  - *ProcessContent inheritance*: descendants of unknown elements are
    processed in Writer (copy-forward) and dropped in oox — both
    pre-date MCE and are app-consistent; MCE selection itself
    (Choice/Fallback gating) is unaffected because gating happens at
    AlternateContent level, above the unknown handling.
  - *MustUnderstand*: no document rejection is implemented anywhere
    in the patch. A document listing an ununderstood namespace in
    `mc:MustUnderstand` should be rejected per spec; we instead
    process best-effort. This is a spec-compliance gap independent
    of the dispatch repair; no known R01–R11 fixture exercises it.
- Net: inherited-Ignorable does not affect Choice selection or
  fallback suppression (the R01 defect class). It affects only
  unknown-extension content surfacing, identically to pre-MCE
  behavior per application. Recorded as follow-up, not a blocker
  for the dispatch repair.

## 3. Namespace-stack lifecycle

Three mechanisms, reviewed together:

**Writer** (`OOXMLFastContextHandler::maMceNamespaceDecls` +
`mpParent` chain): per-handler own-element declarations captured in
startFast/startUnknown; collection walks the live parent chain at
interception. Sibling isolation is structural (per-instance member,
handlers are per-element). Rejected branches never construct child
handlers, so no state to restore. No defect found.

**Calc/Impress ContextHandler2** (`ElementInfo::maNamespaceDecls`):
pushed/popped centrally in `implStartElement/implEndElement`;
records push empty sets symmetrically. Restoration correct for all
ContextHandler2 frames including rejected subtrees (parser null-frame
skip does not call start/end on the MCE context for skipped elements,
and the MCE context's own push/pop is symmetric in its
start/endFastElement). No defect found.

**Calc/Impress FragmentBaseData shared stack** (old-style contexts):
push in `ContextHandler::startFastElement` + `FragmentHandler`
(mirrored), pop in base `endFastElement`.
**Defect found and fixed:** 24 `endFastElement` overrides in
ppt/drawingml/diagram/theme contexts did not call the base
implementation (13 empty bodies, 11 with logic), so each such element
leaked one stack entry — stale sibling-local declarations remained
visible to later siblings' `mc:Requires` resolution. Verified none of
the 24 classes override `startFastElement` (so base push always ran
and pop was simply missing); added the symmetric base call to all 24.
Residual under-collection (not leak): contexts overriding
`startFastElement` without calling base do not contribute their own
declarations; root/fragment-handler declarations (the overwhelmingly
common case) are always present via the FragmentHandler stack.
Residual leak risk: special handlers (encryption/filterdetect/
docprop/relations) excluded — AC cannot legally appear in those parts.

## 4. Shared SAX change re-check

Unchanged from AE review, re-verified for Calc/Impress:
`getUnknownAttributes` consumers tree-wide are only MCE and
`FastSaxSerializer`. oox handlers access attributes through
`oox::AttributeList`, which does not expose unknowns; Calc/Impress
handlers query known tokens by name, so synthesized `xmlns`
declarations cannot become application data. Serializer round-trip
now preserves declarations (improvement, no duplication).
No safer parser mechanism exists (declarations were previously
invisible to handlers); retained.

## 5. Test results (reported per binary, per review request)

- `oox_mce`: **37/37 pass** — 24 shared MCE unit/router tests +
  6 Calc parser tests + 7 Impress parser tests (added TextBody test).
- `writerfilter_mce`: **10/10 pass** — Writer parser tests (unchanged).

## 6. Evidence levels (unchanged overall)

| Path | Implemented | Built | Unit-tested | Parser-tested | Runtime-tested |
|---|---|---|---|---|---|
| Writer DOCX | ✔ | ✔ | ✔ | ✔ 10/10 | ✘ pending FreeBSD |
| Calc XLSX (VML drawing part) | ✔ | ✔ | ✔ | ✔ 6/6 | ✘ |
| Calc XLSX (worksheet cells) | ✔ (same intercepts) | ✔ | ✔ | ✘ needs SFX model | ✘ |
| Impress PPTX (slide shapes/text) | ✔ | ✔ | ✔ | ✔ 7/7 | ✘ |

Recommended next step remains: FreeBSD runtime validation (R01 DOCX
first, then XLSX/PPTX fixtures), then commit. Not committed.
