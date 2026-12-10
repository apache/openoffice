# D.5.7AG — MCE Test Fidelity Audit and R10 Regression

Branch `ms-odrawxml`, baseline commit `5675f4abd2` (AE+AF). No production
defect found in current code; no production change made in this phase
(one temporary defect injection for sensitivity, restored). **Not
committed** — proposed commit boundary at end.

## 1. Exact R10 case (verified, byte-identical)

- Fixture: `audit/ms-odrawxml-d5.7/fixtures/R10_empty_choice_content/`
  (unpacked) and `R10_empty_choice_content.docx`.
  Verified by script: `word/document.xml` inside the .docx is
  **byte-identical** (673 bytes) to the unpacked fixture.
- Containing part: `word/document.xml` (Writer DOCX main document part).
- Exact XML: eligible `mc:Choice Requires="w"` containing **only a
  comment** (`<!-- Empty Choice content -->`), followed by
  `mc:Fallback` containing paragraph `FALLBACK_SHOULD_NOT_APPEAR`,
  then paragraph `AFTER_EMPTY_CHOICE`. Root declares `xmlns:w`,
  `xmlns:mc`, `mc:Ignorable="w14 wp14"`.
- **Expected semantic output: `AFTER_EMPTY_CHOICE` present;
  `FALLBACK_SHOULD_NOT_APPEAR` absent.** (Corroborated by
  `SUMMARY.md` "No output, continues after" and
  `implementation-report.md:192`.)

### Discrepancy in the task statement (material)

The task states expected output "also includes
`ELIGIBLE_CHOICE_CONTENT`". That string **does not exist anywhere in
the R10 fixture** (verified in both unpacked XML and .docx binary);
the eligible Choice is empty by construction. No correct
implementation can produce it from this fixture. The Phase 5
requirement to assert its presence is therefore unsatisfiable as
written and was implemented instead as: exact fixture XML verbatim,
assert `AFTER_EMPTY_CHOICE` present + `FALLBACK_SHOULD_NOT_APPEAR`
absent. If the FreeBSD run referenced a *different* document than
this fixture, that document is not in this repository and needs to be
identified on the FreeBSD side.

## 2. Production trace (current code) — no defect established

Path: `WriterFilter::filter` → `OOXMLDocumentImpl::resolve` →
generated `getFastParser()` (mc registered since AE) →
`OOXMLFastDocumentHandler` → `w:body` context
(`OOXMLFastContextHandler`) → intercept at base
`createFastChildContext(mc:AlternateContent)` → `MceAlternateContext`
(delegate = body handler copy-chain parent; namespace stack =
ancestor chain incl. root `xmlns:w`).

Event trace with current `MceAlternateContext` code
(`oox/source/core/mcealternatecontext.cxx`):

1. `createFastChildContext(AlternateContent)` — installs MCE context.
2. `createFastChildContext(Choice)` → `implEvaluateChoice`:
   `Requires="w"` resolves via inherited root declaration to the
   supported wordprocessingml URI → eligible (index 0);
   `mbInSelectedBranch=true`, `mbSelectionMade=true` — set at
   evaluation time, independent of whether any child element follows.
3. No child elements (comment/whitespace only). `endFastElement(Choice)`:
   `wasSelected` → `mbInSelectedBranch=false`; **`mbSelectionMade`
   remains true** (never reset).
4. `createFastChildContext(Fallback)`: `mbSelectionMade` true →
   Fallback rejected (`mbInSelectedBranch=false`); its `w:p` child
   creation returns null → parser null-frame skip → suppressed.
5. `endFastElement(AlternateContent)` → STATE_DONE; following `w:p`
   dispatched to body handler normally → `AFTER_EMPTY_CHOICE` imports.

The four distinguished cases in current code: (1) eligible+empty →
selected, fallback suppressed (R10) ✔; (2) ineligible+empty → not
selected, later choices still evaluated ✔ (new test); (3) eligible
then eligible → first wins ✔; (4) none eligible → fallback selected ✔.
**No production defect was established in current code.** The
pre-AE FreeBSD R10 failure (documented in
`freebsd-runtime-failure-analysis.md` §5) had a different mechanism —
MCE was never installed at all (unknown-element copy-forward) — and
is fixed by AE. Whether the latest FreeBSD run that prompted this
task used a build containing AE's regenerated writerfilter artifacts
is unverifiable from this tree (see §3, item D).

## 3. Why the previous gtests missed R10 — precise path comparison

Running the exact R10 XML through the current Writer gtest harness
(`R10ExactEmptyEligibleChoice`, added this phase): **passes**
(`AFTER_EMPTY_CHOICE` present, fallback absent). Comparison of
execution paths:

| Aspect | gtest (`writerfilter_mce`) | Real Writer import |
|---|---|---|
| Parser | `FastSaxParser` (libfastsax, shlib-loaded) | `FastSaxParser` via generated `getFastParser()` — same implementation |
| Token handler | `OOXMLFastTokenHandler` (production) | same |
| Document handler | `OOXMLFastDocumentHandler(ctx, recordingStream, nullDoc)` | `OOXMLFastDocumentHandler(ctx, DomainMapper stream, OOXMLDocumentImpl)` — same class, different stream/doc objects |
| Parent contexts | Generated `OOXMLFastContextHandler` tree | identical |
| Namespace registration | Test replicates generated list manually | Generated from `model.xml` |
| MCE class | `MceAlternateContext` (liboox) | identical |
| Sink | Recording `writerfilter::Stream` (text append) | `dmapper::DomainMapper` → document model |

Material differences that hid the defect class:
- **A. No empty-Choice parser test existed.** All 10 pre-existing
  Writer parser tests used non-empty Choices. The one empty-Choice
  test (`MceAlternateContextTest.EmptyChoiceContent`) constructed the
  MCE context directly with bare tokens and synthetic calls — it
  verified state-machine logic that was always correct, while the
  production defect (pre-AE) was that the context was never reached.
  Category error: a unit test was implicitly treated as integration
  evidence (see §4).
- **B. Sink substitution.** Recording stream proves bytes reach the
  writerfilter Stream interface, not that DomainMapper/document-model
  import preserves them. Upstream MCE decisions are identical, so
  for *selection* defects the harness is faithful; for
  DomainMapper-level losses it is blind. (No such loss is established
  for R10.)
- **C. Manual namespace registration** in the harness can drift from
  generated registration; mitigated by copying the generated list
  (verified identical values).
- **D. Build-artifact divergence (UNVERIFIED HYPOTHESIS — not established).**
  The gtest binary links freshly rebuilt libs from this tree —
  including manually regenerated writerfilter CustomTarget outputs
  (namespace registration, gperf tokens). A FreeBSD build that did
  not regenerate those outputs (the known clean-build limitation:
  this tree's top-level gbuild CustomTarget path is broken
  pre-existing) would silently run with the old dispatch (unknown-
  element copy-forward → fallback leak + `AFTER_EMPTY_CHOICE`
  present). This exactly matches the reported FreeBSD symptom
  shape. Unverifiable here; **must be checked on the FreeBSD host**
  (confirm generated headers contain `NS_markupCompat` and the
  installed build is post-`5675f4abd2`).

## 4. Audit of existing tests

Categories: **1** production-path semantic, **2** partial
production-path, **3** isolated unit, **4** harness-only.
No category-4 tests found. Parser tests are category 2 (not 1)
because the sink is substituted (recording stream / plain-object
shape model instead of the application document model) and, for
Calc, only the VML drawing part is exercised.

### `oox_mce` — MceProcessorTest (10) — all Category 3
EmptyRequiresIsEligible, UnsupportedNamespaceRejected,
UnresolvedPrefixRejected, MultipleRequiredPrefixesAllMustBeSupported,
FirstEligibleChoiceWins, NoEligibleChoiceSelectsFallback,
NoEligibleChoiceNoFallbackReturnsNone, EligibleChoiceOverridesFallback,
ExtractNamespaceDeclarations, ExtractRequiresAttribute.
Input: direct `MceProcessor` calls with synthetic attribute lists.
Path: processor only (no parser/handlers). Assertions: eligibility
booleans/results on both sides where applicable. Limitation: no XML,
no SAX, no dispatch.

### `oox_mce` — MceAlternateContextTest (14) — all Category 3
EligibleChoiceSuppressesFallback, IneligibleThenEligibleChoice,
NoEligibleChoiceSelectsFallback, NoEligibleChoiceNoFallback,
MultipleEligibleChoicesFirstWins,
NestedAlternateContentInUnselectedBranchSuppressed,
NestedAlternateContentInSelectedBranchProcessed,
NestedAlternateContentInFallbackProcessed, EmptyChoiceContent,
CharactersAndWhitespaceBoundaries,
ContentAfterAlternateContentPreserved,
RejectedChoiceContentNotForwarded,
FallbackNotForwardedAfterChoiceSelected,
NestedAlternateContentIndependentSelection.
Input: direct method calls with bare local tokens + recording mock
delegate. Assertions: forwarded/not-forwarded content on the mock
(both directions verified). Limitations: bypasses SAX parser, token
resolution, namespace registration, and all dispatch; `AFTER_…`
content after AlternateContent is not asserted (parent-context
behavior, by design). **This suite passing pre-AE is the core
fidelity gap.**

### `writerfilter_mce` — MceWriterParserTest (10 pre-existing + 5 new) — Category 2
Pre-existing: R01EligibleChoiceSuppressesFallback,
NoEligibleChoiceSelectsFallback, FirstEligibleChoiceWins,
IneligibleThenEligibleChoice, NestedAlternateContentInSelectedBranch,
NestedAlternateContentInUnselectedBranchSuppressed,
AlternateContentInsideTableCell, NamespaceDeclaredOnChoiceItself,
InheritedFromBodyAncestor, OrdinaryContentAfterAlternateContent.
New (this phase): R10ExactEmptyEligibleChoice (verbatim fixture),
EmptyIneligibleThenEligibleChoice, NoEligibleNoFallback,
NestedAlternateContentInSelectedFallback, MultipleRequiresPrefixes.
Input: complete XML documents. Path: real FastSaxParser + production
token handler + production Writer handler tree; sink = recording
stream (substitution). Assertions: selected marker present AND
rejected marker absent in every test (verified per test).
Pre-existing limitation: no empty Choice at any position.

### `oox_mce` — MceCalcParserTest (6) — Category 2
EligibleChoiceSuppressesFallback, NoEligibleChoiceSelectsFallback,
NestedAlternateContent, AlternateContentInDrawingPart,
InheritedNamespaceDeclaration, OrdinaryContentAfterAlternateContent.
Path: ExcelFilter + vml::DrawingFragment + plain-object Drawing sink.
Limitations: VML drawing part only (not worksheet cells — needs SFX
model); mock-model filter priming (storage only, no document import).

### `oox_mce` — MceImpressParserTest (7) — Category 2
EligibleChoiceSuppressesFallback, NoEligibleChoiceSelectsFallback,
NestedAlternateContent, AlternateContentInSlideContext,
InheritedNamespaceDeclaration, OrdinaryContentAfterAlternateContent,
AlternateContentInTextBody (added in regression audit).
Path: PowerPointImport + SlideFragmentHandler/SlidePersist with
plain-object shape tree (no UNO draw page). Assertions: shape
names/text present + absent both directions.

## 5/6. New regression tests (this phase)

In `writerfilter_mce` (`mce_writer_parser_test.cxx`), all asserting
selected-present + rejected-absent + trailing-content:
- `R10ExactEmptyEligibleChoice` — verbatim fixture XML (see §1).
- `EmptyIneligibleThenEligibleChoice` — empty ineligible must not block.
- `NoEligibleNoFallback` — nothing emitted; trailing paragraph intact.
- `NestedAlternateContentInSelectedFallback`.
- `MultipleRequiresPrefixes` — bound+supported pair eligible;
  unbound prefix ineligible → Fallback.

Phase 6 mapping: (1) exact R10; (2) EmptyIneligible…; (3) existing
FirstEligibleChoiceWins; (4) existing NoEligibleChoiceSelectsFallback;
(5) NoEligibleNoFallback; (6) existing
NestedAlternateContentInSelectedBranch; (7)
NestedAlternateContentInSelectedFallback; (8) exact R10 (trailing
paragraph); (9) existing InheritedFromBodyAncestor +
NamespaceDeclaredOnChoiceItself; (10) MultipleRequiresPrefixes.
No redundant duplicates added.

## 7. Regression-sensitivity experiment (performed, restored)

Injection (temporary, in `MceAlternateContext::endFastElement`):
reset `mbSelectionMade=false` when a selected Choice ends — simulates
"empty eligible Choice not recorded as selection" (the outcome class
of the historical defect). Rebuilt liboox; `writerfilter_mce` relinked
manually (build.pl test-run step aborts the writerfilter prereq chain
when `oox_mce` tests fail, so the binary was linked directly).

Results with defect:
- `R10ExactEmptyEligibleChoice` **FAILED**:
  `stream text: FALLBACK_SHOULD_NOT_APPEAR\rAFTER_EMPTY_CHOICE`
  — byte-for-byte the reported FreeBSD symptom shape.
- `R01EligibleChoiceSuppressesFallback` **FAILED**: fallback leaked.
- Unit `EmptyChoiceContent` **FAILED** (also sensitive — confirming
  the unit test was never the gap; dispatch was).

Restored (injection removed, `mcealternatecontext.cxx` back to
committed state): full suites pass (see §9). Limitation: injection
reproduces the *outcome* (selection forgotten at Choice end), not
necessarily the historical pre-AE mechanism (dispatch never reached;
for empty Choice the outcomes coincide). It proves the new tests
detect the defect class at parser level.

## 8. Production correction

None. Phase 2 established no defect in current code for the exact
R10 document; the gtest path and production path share parser,
handlers, and MCE implementation for all decision-relevant behavior
(§3). The only divergence that can explain a FreeBSD-only failure
on this fixture is build-artifact staleness (§3D), which is a build
verification item, not a code change available here.

## 9. Actual build and test results (Linux, this tree)

- `oox_mce`: **37/37 pass** (24 unit + 6 Calc + 7 Impress).
- `writerfilter_mce`: **15/15 pass** (10 pre-existing + 5 new).
- Injection experiment: R10 + R01 + unit EmptyChoiceContent failed
  as expected; restored → all pass.

## 10. Real-document validation (Phase 9) — prepared, not executed here

No runnable application binary exists in this solver tree (no
`soffice`); application imports were **not** executed in this phase.
Prepared/identified instead:

- **Writer**: `fixtures/R01…R11*.docx` present and verified
  (R10 .docx byte-identical to unpacked XML). Expected outputs are
  recorded in `implementation-report.md:183-193` (per-fixture
  present/absent markers). FreeBSD execution of R01 (then R10) is
  the gating validation; on the FreeBSD host first confirm the
  build is post-`5675f4abd2` **and** that generated writerfilter
  artifacts contain `NS_markupCompat` (§3D).
- **Calc**: no .xlsx fixture exists in this repository
  (`audit/ms-odrawxml-d5.4R/` referenced by the task is absent here;
  R14/R16/R17 could not be inspected — do not assume their validity).
  The "unchanged Calc test spreadsheet" could not be located in this
  tree. Prepared specification for FreeBSD-side creation: XLSX with
  legacy drawing part (`xl/drawings/drawing1.vml`) containing
  `mc:AlternateContent` around `v:shape id="eligible"` (Choice
  Requires="v") vs `v:shape id="fallback"` (Fallback), worksheet
  referencing the drawing; expected: eligible shape present in
  imported document, fallback shape absent. Worksheet-cell-level AC
  (no drawing part) traced in AF audit but not parser-testable here.
- **Impress**: no .pptx fixture in repo. Prepared specification:
  PPTX slide with `mc:AlternateContent` in `p:spTree` around
  `p:sp` named `ELIGIBLE_SHAPE` (Choice Requires="p") vs
  `FALLBACK_SHAPE` (Fallback); expected: eligible shape present,
  fallback absent in imported presentation.

### Validation categories (separate, honest)

| Category | Status |
|---|---|
| Unit tests | Executed ✔ 24/24 |
| Parser integration tests | Executed ✔ Writer 15/15, Calc 6/6, Impress 7/7 |
| Actual Writer imports | **Not executed here** (docx fixtures ready; FreeBSD pending) |
| Actual Calc imports | **Not executed** (no fixture in repo; spec above) |
| Actual Impress imports | **Not executed** (no fixture in repo; spec above) |
| FreeBSD runtime validation | **Not executed in this phase** (prior results pre-date / are ambiguous re build identity, §3D) |

## Proposed commit boundary

Single commit: `main/oox/qa/gtest/mce_writer_parser_test.cxx` (+5 tests)
and this report. No production files. Suggested message:
"MCE tests: add exact R10 regression and Choice-selection coverage
(D.5.7AG)". Not committed pending review.
