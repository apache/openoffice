# D.5.7AD — R01 Failure and Missing MCE Diagnostics: Source-Level Call-Path Audit

**Scope:** Source audit only. No production code modified, no rebuild, no new
FreeBSD run requested. Process environment, loaded libraries, and stderr
redirection are taken as verified (per tasking) and are not re-examined.

**R01 fixture:** `fixtures/R01_eligible_choice_then_fallback/word/document.xml`
— `w:document[w:body[mc:AlternateContent[mc:Choice[Requires=w]>w:p>…ELIGIBLE_CHOICE_CONTENT,
mc:Fallback>w:p>…FALLBACK_CONTENT_SHOULD_NOT_APPEAR]]]`, with `xmlns:mc` and
`mc:Ignorable` on `w:document`.

**Observed (given):** imported document contains **both** texts;
`/tmp/mce.trace` is **empty** despite `MCE_DIAGNOSTICS=1`.

---

## 1. Executive finding (confirmed by source trace)

In the Writer DOCX import path, **`MceAlternateContext` is never constructed
for R01, and neither instrumented diagnostic site is ever reached.** The
fallback text does not leak *through* the MCE router — the MCE router is not
in the call path at all. Three independent breaks, each sufficient alone,
keep it out of the path:

1. **Dispatch location.** The Writer MCE interception lives only in
   `OOXMLFastDocumentHandler::createFastChildContext`
   (`main/writerfilter/source/ooxml/OOXMLFastDocumentHandler.cxx:159-186`).
   The SAX parser calls the *document* handler's `createFastChildContext`
   only for the root element, or when the parent frame has no context
   (`main/sax/source/fastparser/fastparser.cxx:823-826`). For every nested
   element the parent is an `OOXMLFastContextHandler` (generated context
   tree), which has **no MCE interception**. R01's `mc:AlternateContent`
   parent is the `w:body` context handler — the document handler is never
   consulted.
2. **Namespace token.** The Writer FastParser never registers the
   markup-compatibility namespace. Registration is generated from
   `//namespace-alias` entries in
   `main/writerfilter/source/ooxml/model.xml:23-35` (13 namespaces: xml,
   relationships, office, theme, wordprocessingDrawing, drawingml, vml,
   picture, vml_wordprocessingDrawing, wordprocessingml, math, schemaLibrary,
   sprm — **no markup-compatibility**), emitted by
   `main/writerfilter/source/ooxml/factoryimpl.xsl:321-350`
   (`getFastParser`). `GetNamespaceToken(mc-URL)` therefore returns
   `FastToken::DONTKNOW`, `GetTokenWithPrefix` returns `DONTKNOW`
   (`fastparser.cxx:298-305`), and the parser takes its **unknown-element**
   branch (`fastparser.cxx:801-819`) — `createUnknownChildContext`, never
   `createFastChildContext` — for `AlternateContent`, `Choice`, and
   `Fallback` alike.
3. **Token comparison.** Even if (2) were fixed, the check
   `Element == oox::XML_AlternateContent` compares the full namespaced token
   against the bare local token `39`. A namespaced token is
   `NS_mc | 39 ≠ 39` (namespace tokens are `≥ 0x10000`,
   `offapi/com/sun/star/xml/sax/FastToken.idl:48`). The comparison can only
   succeed for a token with namespace 0, which the parser never produces for
   a prefixed element.

Consequence for the unknown-element path (the path actually taken):
`OOXMLFastContextHandler::createUnknownChildContext`
(`OOXMLFastContextHandler.cxx:286-304`) returns
`new OOXMLFastContextHandler(*this)` — a fully stream-connected copy
(copy ctor at `OOXMLFastContextHandler.cxx:148-167` copies `mpStream`,
`mpParserState`, `mnTableDepth`). Both `mc:Choice` and `mc:Fallback`
subtrees therefore forward their known `w:p/w:r/w:t` descendants to the
DomainMapper stream identically. **Both texts appearing is the deterministic
result of this code path.**

The empty trace is fully explained by the above: the constructor trace
(`mcealternatecontext.cxx:88`) and every other `MceAlternateContext` trace,
plus the single Writer-handler trace (`OOXMLFastDocumentHandler.cxx:162-169`),
are in code that does not execute during Writer DOCX import of R01. Per
tasking, this is **not** treated as evidence that MCE is globally disabled;
it is evidence that the Writer dispatch never reaches the instrumented code.

---

## 2. Trace instrumentation audit

### 2.1 Diagnostic implementation

`main/oox/source/core/mcealternatecontext.cxx:883-936`:

- `isDiagnosticsEnabled()` (`:883-887`): process-lifetime
  `static bool const bEnabled = (std::getenv("MCE_DIAGNOSTICS") != nullptr);`
  — evaluated once, on first call. Any non-null value (`1`, `0`, empty)
  enables. **Silent-suppression caveat:** if the variable were set *after*
  the first diagnostic query in the process, it would be ignored for the
  process lifetime. (Given `MCE_DIAGNOSTICS=1` is verified present in the
  R01 run's environment, this is not the operative cause here; noted for
  completeness.)
- `trace()` (`:894-905`): if disabled, return; else `vfprintf(stderr,…)`,
  newline, `fflush(stderr)`. No other suppression.
- `traceContext()` (`:907-920`), `traceNsStack()` (`:922-936`): same guard,
  direct `fprintf(stderr,…)` + `fflush`.

All `MceAlternateContext` diagnostic call sites are therefore conditional on
`isDiagnosticsEnabled()` *inside* the helpers (call sites themselves are
unconditional). The one Writer-handler site
(`OOXMLFastDocumentHandler.cxx:162-169`) checks
`MceAlternateContext::isDiagnosticsEnabledPublic()` (`mcealternatecontext.cxx:889-892`)
explicitly before `fprintf(stderr,…)` + `fflush`.

### 2.2 Per-function inventory — `mcealternatecontext.cxx`

| Function (lines) | Trace/traceContext/traceNsStack sites | Conditional? | Early return before later sites? | On Writer DOCX path? |
|---|---|---|---|---|
| Ctor (`:66-93`) | 1 (`:88` CONSTRUCTOR) | Via helper | No (end of ctor) | **No** — never constructed (§1) |
| `startFastElement` (`:101-136`) | 4 (`:106,120,127,135`) | Via helper | Returns at `:121` (wrapper) and `:129` (forward) — entry trace at `:106` always executes first | No (instance never exists) |
| `startUnknownElement` (`:138-161`) | 3 (`:144,152,160`) | Via helper | Returns at `:154` after traces | No |
| `endFastElement` (`:163-220`) | 7 + 3 (`:165,170,177,184,189,194,200,206,213,218`) | Via helper | Per-branch returns (`:178,195,207`) all preceded by traces | No |
| `endUnknownElement` (`:222-241`) | 3 (`:226,234,239`) | Via helper | No | No |
| `createFastChildContext` (`:245-395`) | 14 + 6 (`:261,263,270,294,296,305,307,323,328,340,341,347,349,364,369,373,374,381,384,391` + ctx) | Via helper | Returns (`:272` null, `:300` nested, `:342/:375` this, `:386` delegate child, `:394` null) each preceded by traces | No |
| `createUnknownChildContext` (`:399-427`) | 4 (`:407,415,417,424`) | Via helper | Returns preceded by traces | No |
| `characters` (`:429-444`) | 3 (`:431,436,442`) | Via helper | No | No |
| `implEvaluateChoice` (`:481-625`) | 13 + 2 + 1 (`:485,486,494,495,500,525,530,568,573,579,585,592,607,612,619,624`) | Via helper | No early return | No |
| `pushNamespaces/popNamespaces/resolvePrefix/processIgnorable/processProcessContent/isIgnorable*/isProcess*` (`:448-477,637-699,702-840`) | 0 | — | — | n/a (no diagnostics) |

### 2.3 Writer handler — `OOXMLFastDocumentHandler.cxx`

| Site | Lines | Conditional? | Early return before it? | On Writer DOCX path for R01? |
|---|---|---|---|---|
| `[MCE-TRACE] Writer handler createFastChildContext(AlternateContent)…` | `:162-169` | Explicit `isDiagnosticsEnabledPublic()` | Guard at `:150-155` returns `NULL` for dummy handlers — but only *after* the diagnostics block is skipped-over for the AltContent case? No: guard is *before* the `Element==XML_AlternateContent` block, so a dummy handler returns before tracing. For a real handler the guard passes. | **No** — reached only if `createFastChildContext` is invoked *on the document handler* with token `39` (§1 breaks 1–3) |

Note the ordering defect at `:150-169`: for a document handler created via
`createUnknownChildContext` (`:191-199`, `mpStream=mpDocument=0`), *any*
`createFastChildContext` returns `NULL` at `:154` before the MCE block. That
handler type is produced only for unknown *root-level* elements; irrelevant
to R01 but relevant to any fix placed in the document handler.

**Silent suppression in the diagnostic implementation itself:** none found
beyond the one-time static env caching (§2.1). If either instrumented site
executed with `MCE_DIAGNOSTICS` set at process start, output would appear.
The empty trace therefore localizes the failure to *reachability*, not to
the tracing code.

---

## 3. Writer import dispatch (actual DOCX path)

Entry: `WriterFilter::filter`
(`main/writerfilter/source/filter/ImportFilter.cxx:47,62-127`) — for
`writer_MS_Word_2007[_Template]` builds a `dmapper::DomainMapper` stream +
`OOXMLDocumentFactory::createDocument` → `OOXMLDocumentImpl::resolve`
(`OOXMLDocumentImpl.cxx:328-368`):

```
OOXMLDocumentImpl::resolve(Stream&)
  ├─ resolveFastSubStream(SETTINGS|THEME|FONTTABLE|STYLES|NUMBERING)   :349-353
  │     each: new OOXMLFastDocumentHandler, setFastDocumentHandler, parseStream  :86-121
  └─ xParser = mpStream->getFastParser()          (generated; §1 break 2)
     new OOXMLFastDocumentHandler(xContext,&rStream,this)               :341-345
     xParser->setFastDocumentHandler / setTokenHandler(OOXMLFastTokenHandler)
     xParser->parseStream(document.xml)                                 :362
        └─ sax FastSaxParser (main/sax/source/fastparser/fastparser.cxx)
```

Per-element dispatch in `FastSaxParser::callbackStartElement` (`:699-840`):

- known token (`:821-833`): `parentContext ? parent->createFastChildContext(token,attrs)
  : documentHandler->createFastChildContext(token,attrs)`; non-null result
  becomes the frame context and receives `startFastElement`.
- unknown token (`:801-819`): same shape via `createUnknownChildContext` /
  `startUnknownElement`. (Parser defect noted: `aElementName` is built from
  the *prefix*, `:807` — `OUString(pPrefix, nPrefixLen)` — so unknown-element
  handlers receive name `"mc"`, not `"AlternateContent"`. Writer handlers
  ignore the name, so this is inert today; it would sabotage any
  name-based unknown-element interception.)
- null child context (`:706-711` on the *next* element, and omission of
  `startFastElement` at `:829-833`): the frame's `mxContext` stays null;
  **the whole subtree is skipped** — `callbackStartElement` returns
  immediately for descendants, `callbackCharacters` drops text
  (`:868-880`), `callbackEndElement` is a no-op for null frames (`:842-865`).
  Namespace definitions inside a skipped subtree are also not processed.
- non-null child context: children dispatch to it; `endFastElement` /
  `endUnknownElement` dispatched on the frame context at pop (`:848-856`).

Writer-side handlers below the root:

- `OOXMLFastDocumentHandler::createFastChildContext` (`:144-189`): MCE branch
  (`:159-186`), else `OOXMLFactory::createFastChildContextFromStart(getContextHandler(), Element)` (`:188`).
- `getContextHandler()` (`:129-142`): lazily creates the single root
  `OOXMLFastContextHandler`, sets stream/document/forwardEvents.
- `OOXMLFastContextHandler::createFastChildContext` (`OOXMLFastContextHandler.cxx:257-276`)
  → `lcl_createFastChildContext` (`:278-284`) →
  `OOXMLFactory::createFastChildContext(this, Element)` (`OOXMLFactory.cxx:256-280`)
  → generated `createFastChildContextFromFactory` switch. **No MCE check.**
- Overrides that bypass/special-case the base `lcl_` dispatch:
  `OOXMLFastContextHandlerTable::createFastChildContext` (`:1532-1543`, calls
  base — covered by a base-entry hook), `…Shape::lcl_createFastChildContext`
  (`:1931-1970`, namespace switch: w/vml/office → factory, else shape
  context), `…Wrapper::lcl_createFastChildContext` (`:2091-2139`).
  `createUnknownChildContext` overrides exist only in Shape (`:1972-1985`:
  delegates to shape context, returns null if none) and Wrapper
  (`:2032-2047`); the base (`:286-304`) returns a stream-connected copy.
  Generated code contains no `createUnknownChildContext` overrides.
- Alternate handler implementations for DOCX: none. The doctok (binary DOC)
  path (`ImportFilter.cxx:129-135`) is a different format. All OOXML
  substreams (settings/styles/…/document) reuse `OOXMLFastDocumentHandler` +
  the same generated `getFastParser()` — the §1 breaks apply uniformly;
  `AlternateContent` in styles/settings parts would bypass identically.
- Comparison path (oox, for contrast): XLSX/PPTX/DrawingML use
  `oox::core::FragmentHandler`, which *is* typically the parent context
  (`getFastContextHandler()` defaults), so its interception point is
  structurally reachable there — subject to the analogous bare-token
  comparison at `fragmenthandler.cxx:152` (see §7, related observation).

---

## 4. `MceAlternateContext` construction sites

Complete enumeration (`grep "new.*MceAlternateContext"`, tree-wide):

| # | Site | Delegate passed | Reached in Writer DOCX import? |
|---|---|---|---|
| 1 | `writerfilter/source/ooxml/OOXMLFastDocumentHandler.cxx:176` | `new OOXMLFastContextHandler(*pCtxHandler)` — a **copy of the root** context handler (`getContextHandler()`, `:171-175`), *not* a copy of the actual parent element handler. Also `initNamespaceStack(maNamespaceStack)` (`:178`; this stack is only pushed in the document handler's own `startFastElement:68-72`, which the parser never calls for descendants — effectively empty), `setSupportedNamespaces(wordprocessingml)` (`:179-180,:119-127`), `pushNamespaces(rAttribs)` (`:182`). Returns `Reference<XFastContextHandler>(pMceCtx)` (`:183-184`) — note: raw-pointer conversion, unlike site 2's `UNO_QUERY` form. | **No** — inside the dead branch (§1). Even if reached, its delegate would be the root handler copy, losing the true parent context chain. |
| 2 | `oox/source/core/fragmenthandler.cxx:154-165` | `getFastContextHandler()` (the FragmentHandler itself); `initNamespaceStack`, `setSupportedNamespaces` (DrawingML default `:171-179`), `pushNamespaces`; returned via `OWeakObject`→`UNO_QUERY` conversion. Called from `FragmentHandler2::createFastChildContext` (`fragmenthandler2.cxx:62-73`) and `PresentationFragmentHandler` (`presentationfragmenthandler.cxx:311-317`). | No — oox (Calc/Impress/DrawingML) path, not Writer. |
| 3 | `oox/source/core/mcealternatecontext.cxx:277` (nested) | Parent's `mxDelegate`, with inherited namespace/ignorable/processContent/supported state and fresh selection state (`:278-292`). | Only if an outer `MceAlternateContext` existed — it doesn't in Writer import. |
| 4 | `oox/qa/gtest/mce_alternatecontext_test.cxx:67` | Recording mock delegate | Test only. **The unit tests construct the context directly and call its methods with bare tokens — they exercise none of the parser/registration/dispatch path audited here and do not validate Writer integration.** |

No factory, registry service, or alternate implementation constructs
`MceAlternateContext` for Writer. There is exactly one Writer construction
site, and it is unreachable for nested `mc:AlternateContent`.

---

## 5. R01 callback sequence — actual vs intended

### 5.1 Actual (Writer DOCX, current code)

| # | XML event | Parser decision | Handler invoked | Result |
|---|---|---|---|---|
| 1 | `w:document` | known `NS_w\|OOXML_document` | `OOXMLFastDocumentHandler::createFastChildContext` (`:188` → factory) → document FastContextHandler; `startFastElement` on it | Normal |
| 2 | `w:body` | known | body handler `createFastChildContext` → factory | Normal |
| 3 | `mc:AlternateContent` | **unknown** (mc ns unregistered → DONTKNOW) | body handler `createUnknownChildContext(mcURL,"mc",attrs)` → base impl returns stream-connected copy; `startUnknownElement` no-op | Copy becomes frame context |
| 4 | `mc:Choice Requires="w"` | **unknown** | copy `createUnknownChildContext` → another copy; `Requires` attribute never read | Copy becomes frame context |
| 5 | `w:p/w:r/w:t` in Choice | known | copy `createFastChildContext(w:p)` → factory paragraph handlers → DomainMapper stream | `ELIGIBLE_CHOICE_CONTENT` imported |
| 6 | `mc:Fallback` | **unknown** | body handler (popped frame) `createUnknownChildContext` → copy | Copy becomes frame context |
| 7 | `w:p/w:r/w:t` in Fallback | known | as #5 | `FALLBACK_CONTENT_SHOULD_NOT_APPEAR` imported |
| 8 | `mc:AlternateContent` end | unknown end | `endUnknownElement` no-op on copy | — |

No `MceAlternateContext` call, no diagnostic, occurs anywhere in this
sequence. Text arriving via steps 5/7 is indistinguishable from ordinary
body content downstream — hence both strings in the document.

### 5.2 Intended (if `MceAlternateContext` were installed as the AlternateContent frame context)

Parser: `createFastChildContext(NS_mc\|AlternateContent)` on the *body*
handler must return the MCE context; parser calls its
`startFastElement(AlternateContent)` (no-op wrapper, `:118-122`). Then:

- `mc:Choice`: MCE `createFastChildContext:303-343` evaluates `Requires`
  (`implEvaluateChoice:481-625`), sets `mbInSelectedBranch/mbSelectionMade`
  if first eligible, **returns `this`** → parser frame for Choice points at
  the same MCE instance; `startFastElement(Choice)` no-op.
- Choice children: `createFastChildContext(non-MCE)` forwards to delegate
  only if `mbInSelectedBranch` (`:379-387` includes the crucial
  `return xChild` — the delegate's context becomes the child's frame);
  otherwise returns **null** (`:393-394`) → parser null-frame skip (§3):
  subtree never reaches the delegate. This is the exact point where
  Fallback content must be rejected in the eligible-Choice case.
- `mc:Fallback`: `createFastChildContext:345-376` — if `mbSelectionMade`
  (eligible Choice seen) → `mbInSelectedBranch=false`, returns `this`;
  its children then hit the null return above and are skipped. If no
  Choice was eligible → Fallback selected, children forwarded.
- Ends: `endFastElement(Choice/Fallback/AlternateContent)` (`:168-208`)
  clears forwarding flags; parser pops frames back to the body handler.

The MCE context's own routing is coherent *given* installation; unit tests
confirm this segment in isolation (site 4, §4). The production failure is
entirely upstream of it: installation, namespace registration, and token
matching (§1), plus — for a future fix — ancestor `xmlns` visibility
(§6.2) and delegate correctness (§4 site 1 caveat).

---

## 6. Proposed minimal fix (PROPOSAL — not implemented, for review)

Clearly separated from confirmed findings above. A coherent minimal change
must address all three §1 breaks plus the two noted companions; fixing any
subset leaves R01 failing (e.g. registration alone → token compare fails;
compare alone → still unknown-element dispatch; both alone → hook still in
the document handler, never consulted for body descendants).

1. **Register the namespace.** Add a `markup-compatibility` namespace-alias
   to `writerfilter/source/ooxml/model.xml` (new `NS_mc`-style id), so the
   generated `getFastParser()` registers it and generated
   `OOXMLnamespaceids.hxx` gains the token. (Codegen-affecting; verify the
   model→generated pipeline rather than hand-editing generated files.)
2. **Intercept at the real dispatch point.** In
   `OOXMLFastContextHandler::createFastChildContext` (entry, before
   `lcl_createFastChildContext` dispatch — this covers Table's override,
   which delegates to base, and Shape/Wrapper `lcl_` overrides), test
   `Element == (NS_mc | OOXML_AlternateContent)` using *writerfilter*
   constants. On match, construct `MceAlternateContext` with delegate =
   `new OOXMLFastContextHandler(this)` (copy of the *actual parent*
   handler — not the document handler's root copy), call
   `setSupportedNamespaces({wordprocessingml})`, push the element's own
   declarations, return it. Add the diagnostic trace at this site (existing
   `MceAlternateContext` traces then fire unchanged).
   - The existing `OOXMLFastDocumentHandler` branch (`:159-186`) should be
     removed or left harmless; it can only fire for a root-level
     `AlternateContent`, which is not valid DOCX body content.
   - Rejected alternative: intercepting `createUnknownChildContext` by
     namespace URL. Works without registration, but the parser passes the
     element *prefix* as the name (`fastparser.cxx:807`), forcing
     URL-only matching and leaving `Choice`/`Fallback` (also unknown) to be
     handled by generic copies *inside* the MCE context via
     `createUnknownChildContext:399-427`, which keys off `mbInSelectedBranch`
     but cannot evaluate `Requires`. Fragile; registration (1) is cleaner.
3. **Ancestor namespace visibility (required companion).** `Requires="w"`
   must resolve `w` declared on `w:document`. The parser strips `xmlns`
   from attribute lists (into its internal prefix map, `fastparser.cxx:733-766`)
   and exposes no inherited-namespace API; `XFastAttributeList` for
   `mc:Choice` carries only its own attributes. The MCE context therefore
   needs an ancestor stack maintained by the Writer handler tree (e.g.
   push/pop in `OOXMLFastContextHandler::startFastElement/endFastElement`,
   mirroring `OOXMLFastDocumentHandler:68-103`), or another source of
   in-scope declarations. Without this, Choice eligibility evaluation will
   fail closed (unresolved prefix → ineligible → Fallback selected) even
   after (1)–(2). This needs a design decision; it is **not** settled by
   the minimal hook.
4. **Characters/text directly under Choice/Fallback** are handled by
   `MceAlternateContext::characters:429-444` forwarding — no change needed.
   **`mc:Ignorable` on ancestors** (R01 root: `Ignorable="w14 wp14"`) is
   processed only from attributes of elements the MCE context itself sees
   (`startFastElement:109-113`); ancestor `Ignorable` handling is out of
   R01's critical path (w14/wp14 elements are not selected-branch content
   here) but should be noted for R06-class fixtures.

Validation after any implementation: rebuild writerfilter+oox, run R01 on
Linux first — expect trace lines from §2.2 and only
`ELIGIBLE_CHOICE_CONTENT` in output — then the full R01–R11 fixture set,
since (3) affects all `Requires` resolution.

---

## 7. Remaining uncertainty

- **Prior report discrepancy.** `freebsd-runtime-failure-analysis.md` (§1)
  records R01 as **PASS** on FreeBSD. That contradicts both the current
  observation (both texts present) and the deterministic source trace in
  §5.1. The prior PASS claim is unexplained by this audit (different
  fixture/build/data lineage is possible) and should not be relied upon;
  the current source + current observation agree with each other.
- **Build/binary identity** on FreeBSD is taken as verified per tasking and
  was not rechecked. The §5.1 conclusion is conditional on the deployed
  build matching this tree's dispatch/registration code; given the premise,
  no residual doubt remains for R01.
- **Concrete generated subclasses** for `w:body`/`w:p` contexts were traced
  at base-class level. Shape/Wrapper `createUnknownChildContext` overrides
  (§3) mean `AlternateContent` *inside a shape/drawing context* follows a
  different (shape-context-delegating, possibly null-returning) path; R01
  is body-level and unaffected, but a fix must be regression-checked
  against shape-nested fixtures (R08-class).
- **Related observation (oox path, not Writer-verified here):** by the same
  token arithmetic, `FragmentHandler::createFastChildContext`
  (`fragmenthandler.cxx:152`) compares the full token to bare
  `XML_AlternateContent (39)` while the sax parser produces
  `NMSP_markupCompat(34<<16) | 39`. Source inspection suggests the oox
  interception is likewise unreachable, but runtime confirmation was out of
  scope for this Writer audit and is not claimed as established.
- **Unit-test coverage gap (statement of fact, §4 site 4):** the gtest
  suite instantiates `MceAlternateContext` directly with bare tokens and
  mock delegates; it passes while the production Writer path never reaches
  the class. Any future validation must include a parser-driven test
  (real `FastSaxParser` + real token handler), not only direct-call tests.

---

## 8. Source index

| Component | Location |
|---|---|
| Writer filter entry | `writerfilter/source/filter/ImportFilter.cxx:47,99-127` |
| Document resolve / parser setup | `writerfilter/source/ooxml/OOXMLDocumentImpl.cxx:86-121,328-368` |
| Writer MCE branch (unreachable for R01) | `writerfilter/source/ooxml/OOXMLFastDocumentHandler.cxx:144-199` |
| Writer dispatch to factory | `OOXMLFastDocumentHandler.cxx:188`; `OOXMLFastContextHandler.cxx:257-304` |
| Namespace registration (generated from model) | `writerfilter/source/ooxml/model.xml:23-35`; `factoryimpl.xsl:321-350` |
| SAX parser dispatch, null-skip semantics | `sax/source/fastparser/fastparser.cxx:699-880` |
| MCE context + diagnostics | `oox/source/core/mcealternatecontext.cxx` (traces §2.2; impl `:883-936`) |
| oox construction sites | `oox/source/core/fragmenthandler.cxx:142-179`; `fragmenthandler2.cxx:62-73` |
| R01 fixture | `audit/ms-odrawxml-d5.7/fixtures/R01_eligible_choice_then_fallback/word/document.xml` |
