# D.5.7AF — Calc/Impress MCE Integration

Baseline: uncommitted D.5.7AE Writer repair (34 tests). This phase extends
MCE dispatch to Calc (XLSX) and Impress (PPTX) without restructuring AE.
**Not committed.** Combined tree: 38 modified files + 3 new files.

## Call graphs

### Calc (XLSX)
```
ExcelFilter (XmlFilterBase) → WorkbookFragment (FragmentHandler2)
  → WorksheetFragment (returns `this` for <worksheet>; FragmentHandler2 frame)
      createFastChildContext → FragmentHandler::createFastChildContext [FIXED: qualified token]
          └─ MceAlternateContext (delegate = fragment handler)
  → SheetDataContext etc. (ContextHandler2)
      ContextHandler2::createFastChildContext [NEW intercept]
          └─ MceAlternateContext (delegate = actual parent context)
  → legacy drawing part: vml::DrawingFragment (FragmentHandler2)
      → FragmentHandler intercept (same as above)
Namespace scope: FragmentHandler::maNamespaceStack (root frame) +
ContextHandler2Helper ElementInfo decls (all ContextHandler2 frames) +
FragmentBaseData shared stack (old-style frames).
Supported namespaces: spreadsheetml + drawingml (+vml/office) via
FragmentHandler2 override; combined set at ContextHandler2 intercept.
```

### Impress (PPTX)
```
PowerPointImport (XmlFilterBase) → PresentationFragmentHandler
  createFastChildContext → FragmentHandler [FIXED]; supported = ppt+dml
SlideFragmentHandler (per-slide fragment)
  createFastChildContext [NEW forwarding to FragmentHandler]
    → PPTShapeGroupContext (spTree) [NEW forwarding to ContextHandler]
        → ContextHandler::createFastChildContext [NEW intercept]
            └─ MceAlternateContext (delegate = actual parent)
    → PPTShapeContext / ShapeContext / ShapeGroupContext /
      PPTShapeGroupContext [NEW forwarding to ContextHandler intercept]
Namespace scope: FragmentHandler stack (sld root) + FragmentBaseData
shared stack (ContextHandler::startFastElement/endFastElement push/pop).
Supported namespaces: presentationml + drawingml (FragmentHandler
overrides); combined set at ContextHandler intercepts.
```

Bypasses remaining (fail-closed, documented): old-style contexts that
override `createFastChildContext` without delegating to a hooked base
and are not in the forwarding list (e.g. DrawingML geometry/color leaf
contexts, TextBodyContext internals) — unknown-token handling there
returns null/`this` per existing code; AlternateContent inside them is
dropped or passed through to that context's default handling. This was
not changed to avoid touching unrelated import behavior.

## Changes (AF increment over AE)

- `fragmenthandler.cxx`: qualified-token comparison
  (`NMSP_markupCompat | XML_AlternateContent`) + `setMarkupCompatNamespaceToken`;
  `pushNamespaces/popNamespaces` mirror into `FragmentBaseData::maNamespaceStack`.
- `fragmenthandler.hxx`: `FragmentBaseData::maNamespaceStack` (shared).
- `contexthandler2.cxx/.hxx`: `ElementInfo::maNamespaceDecls` captured in
  `implStartElement`; `collectNamespaceStack()`; interception at
  `ContextHandler2::createFastChildContext` entry (delegate = parent).
- `contexthandler.cxx/.hxx`: base `startFastElement/endFastElement` maintain
  shared stack; interception at `ContextHandler::createFastChildContext`;
  protected `getBaseData()` accessor.
- `fragmenthandler2.cxx`: supported namespaces += drawingml, vml, office.
- `presentationfragmenthandler.cxx`, `slidefragmenthandler.cxx`: supported
  namespaces += drawingml.
- `slidefragmenthandler.cxx`: forward to `FragmentHandler::createFastChildContext`.
- `shapecontext.cxx`, `shapegroupcontext.cxx`, `pptshapecontext.cxx`,
  `pptshapegroupcontext.cxx`: forward to `ContextHandler::createFastChildContext`.
- Exports for tests (`OOX_DLLPUBLIC`): FastTokenHandler, ExcelFilter,
  vml::Drawing, vml::DrawingFragment, vml::ShapeContainer,
  PowerPointImport, PPTShape, SlidePersist, SlideFragmentHandler.
- Tests: `oox/qa/gtest/mce_calc_impress_parser_test.cxx` (new, 12 tests),
  registered in `GoogleTest_oox_mce.mk` (+comphelper link, source include dirs).

## SAX shared-change re-review (Phase 6)

Tree-wide `getUnknownAttributes` consumers remain only MCE itself and
`FastSaxSerializer` (both audited in AE review). oox handlers receive
attributes via `oox::AttributeList`, which does not expose unknowns;
handlers query known tokens explicitly, so synthesized `xmlns`
declarations cannot become application data in Calc/Impress import.
No safer alternative mechanism exists in the parser (declarations were
previously invisible to handlers); the AE exposure is retained.

## Namespace scope / Ignorable (Phase 3)

- Ancestor + Choice-local declarations: covered for ContextHandler2
  frames (ElementInfo stack, root-first) and FragmentHandler frames
  (existing stack); old-style frames contribute via base
  start/end push/pop where they call the base implementation.
- Unbound prefix remains distinguishable (resolution returns empty →
  ineligible) ✔ tested (x14 cases).
- Nested AlternateContent independent state ✔ tested (both apps).
- Inherited `mc:Ignorable`: **not propagated** (documented limitation,
  unchanged from AE). Impact in oox paths is limited: unknown elements
  are already fail-closed (null context → subtree skipped), so Ignorable
  tolerance semantics are effectively subsumed. Follow-up if exact
  spec behavior is required.

## Tests (Phase 5)

Real FastParser (libfastsax via shared-lib factory) + production token
handler (`oox::core::FastTokenHandler`) + production handlers:

- Calc (6): eligible+Fallback, no-eligible→Fallback, nested,
  drawing-part root (worksheet legacy-drawing path), inherited xmlns,
  trailing content. Sink: `vml::Drawing` shape ids.
  *Limitation:* full worksheet import (WorksheetFragment) requires a
  spreadsheet document model (SFX bootstrap) unavailable in gtest;
  the production VML drawing fragment path referenced from worksheets
  is exercised instead. ContextHandler2 worksheet-level interception
  is code-identical to the Worker path tested via Writer/AE and the
  FragmentHandler2 path tested here, but worksheet-cell-level runtime
  behavior is **not** parser-test evidenced.
- Impress (6): eligible+Fallback, no-eligible→Fallback, nested,
  slide shape-tree context, inherited xmlns, trailing content.
  Sink: SlidePersist shape names.
- Writer (AE, unchanged): 10 tests in `writerfilter_mce`.
- Original router/processor suites: 24 tests in `oox_mce`.

Test infrastructure note: filters require a FastParser service and
zip-storage services absent from the bare bootstrap context; the test
provides a delegating service manager (shlib-loaded fastsax/xstor/
package2 factories) and primes filter storage via one `filter()` call
with a mock model and an empty zip stream.

## Build / results (Linux)

- Built: sax (AE), oox ✔, writerfilter ✔, `oox_mce` ✔, `writerfilter_mce` ✔.
- `oox_mce`: **36/36 pass** (24 original + 6 Calc + 6 Impress).
- `writerfilter_mce`: **10/10 pass** (AE Writer tests, unchanged).
- Clean-tree regeneration: same caveat as AE review (top-level gbuild
  CustomTarget blocked by pre-existing cppuhelper duplicate-clean-target
  corruption in this tree; recipes verified identical to
  `writerfilter/source/Makefile`). No generated files in patch.
  New oox-side inputs: none generated (namespaces/tokens already in
  committed `namespaces.txt`/`tokens.txt`).

## Evidence levels

| Path | Implemented | Built | Unit-tested | Parser-integration-tested | Runtime-tested (real app) |
|---|---|---|---|---|---|
| Writer DOCX | ✔ (AE) | ✔ | ✔ | ✔ | ✘ (FreeBSD R01 still pending) |
| Calc XLSX (VML drawing part) | ✔ | ✔ | ✔ | ✔ | ✘ |
| Calc XLSX (worksheet cells) | ✔ (same intercepts) | ✔ | ✔ | ✘ (needs SFX model) | ✘ |
| Impress PPTX (slide shapes) | ✔ | ✔ | ✔ | ✔ | ✘ |

No application-level runtime success is claimed from unit/parser tests.
Not committed.
