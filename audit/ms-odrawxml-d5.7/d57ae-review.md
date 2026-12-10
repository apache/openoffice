# D.5.7AE Review — Writer MCE Dispatch Repair (pre-commit)

Status: **not committed**. Working tree: 15 modified files, 2 new files
(`writerfilter/GoogleTest_writerfilter_mce.mk`,
`oox/qa/gtest/mce_writer_parser_test.cxx`).

## 1. SAX parser change (`sax/source/fastparser/fastparser.cxx:743-775`)

Change: `xmlns[:prefix]` declarations are now also added via
`FastAttributeList::addUnknown("http://www.w3.org/2000/xmlns/", "xmlns[:prefix]", uri)`
in addition to parser-internal registration.

Consumer audit (tree-wide `getUnknownAttributes`):
- **Writer factory** (`OOXMLFactory::attributes`): iterates only known-token
  attribute map; unknown attributes are never queried or forwarded. Safe.
- **oox handlers**: `oox::AttributeList` does not expose unknown attributes
  at all. Safe.
- **`FastSaxSerializer`** (`sax/source/tools/fastserializer.cxx:238`): writes
  all unknown attributes verbatim. Previously xmlns declarations were
  dropped on parse→serialize round-trips; now they are preserved as
  `xmlns[:prefix]="uri"` — correct XML, no duplication (serializer does not
  emit declarations separately). Behavior change confined to round-trip
  fidelity (improvement); programmatic serializer use unaffected (fabricated
  attribute lists contain no synthesized xmlns entries).
- **MCE** (`MceProcessor::extractNamespaceDeclarations`): sole new consumer;
  matches on Name (`xmlns` / `xmlns:` prefix), handles both forms.

Lifecycle:
- `FastAttributeList::clear()` (`fastattribs.cxx:67-72`) clears both known
  and unknown lists; called at every `callbackStartElement` (`:716`).
  Per-element scope verified — no sibling leak. Handlers must not retain
  the list reference beyond the element (pre-existing contract; MCE and
  Writer handlers copy out immediately).
- Ordering: xmlns unknowns are appended before regular unknowns (first
  loop). Only consumers are MCE (order-insensitive except duplicate
  prefixes, impossible per XML well-formedness) and serializer
  (attribute order insignificant; declarations now precede other unknowns).
- Duplicates: expat namespace mode rejects duplicate xmlns declarations;
  parser-internal `DefineNamespace` behavior unchanged.
- Default vs prefixed: both exposed consistently as described above;
  extraction maps default to `("", uri)`, prefixed to `(prefix, uri)`.

Residual SAX risk: **low**. The main semantic change is serializer
round-trips now retain declarations. Any downstream exact-output filter
comparing serialized XML byte-for-byte would see added xmlns attributes
(correct but different). No such consumer found in-tree.

## 2. Clean-build regeneration

Manual regeneration commands were compared line-by-line against
`writerfilter/source/Makefile` recipes (lines 100-136, 197-204):

| Output | Recipe | Match |
|---|---|---|
| namespacesmap.xsl | `perl namespace_preprocess.pl namespaces.txt` (197-198) | identical |
| model_preprocessed.xml | `xsltproc namespacesmap.xsl model.xml` (203-204) | identical |
| OOXMLnamespaceids.hxx | `xsltproc namespaceids.xsl model_preprocessed.xml` (131-132) | identical |
| OOXMLFactory_generated.cxx/.hxx | factoryimpl/factoryinc.xsl (110-114) | identical |
| ooxml/resourceids.hxx | resourceids.xsl (128-129) | identical |
| ooxml/OOXMLFastTokens.hxx | token.tmp←tokens.txt sed; token.xml cat; fasttokens.xsl (100-108) | identical |
| gperffasttoken.hxx | `xsltproc gperffasttokenhandler.xsl \| tr -d '\r' \| gperf -I -t -E -S1 -c -G -LC++` (134-136) | identical flags |

Generated results verified: `NS_markupCompat = 2228224` (34<<16, from
committed `oox/source/token/namespaces.txt`), factory registers the mc
namespace, gperf contains `AlternateContent/Choice/Fallback/Requires`.

Token consistency: oox and writerfilter local tokens are both generated
from the same delivered `tokens.txt`; verified equal values
(AlternateContent=39, Choice=82, Fallback=146, Requires=329). The
`Requires` insertion preserves alignment because both sides regenerate
from the one delivered file (Package outdir dep, Package_writerfilter_generated.mk:33).

**Limitation found:** this tree's top-level gbuild is broken pre-existing
(`GNUmakefile: Corrupted module target stack!` from duplicate Clean target
in `cppuhelper/Library_cppuhelper.mk:48,53` — unrelated to this patch).
Consequently the CustomTarget cannot be driven end-to-end here; outputs
were regenerated with the exact Makefile recipes (above) instead.
Recommend performing one true clean gbuild CustomTarget run in a healthy
tree (e.g. FreeBSD build host) before commit. No generated files are in
the patch — committed inputs are `model.xml`, `gperffasttokenhandler.xsl`,
`tokens.txt` only.

**Module-cycle fix (deviation from Phase 5 letter):** the parser test
initially lived in `oox_mce`, creating an oox↔writerfilter module cycle
(writerfilter prereq-builds oox before its own CustomTarget/lib exist).
Clean-tree dmake builds fail at the test link/header. Resolution: test
source stays in `oox/qa/gtest/`, but the target is registered in the
writerfilter module (`GoogleTest_writerfilter_mce`, +Module registration),
downstream of both libs. `oox_mce` mk is back to its original form.
Evidence: failed clean-regen attempt reproduced the ordering error; after
restructure both suites build and pass (below). Test no longer includes
the non-delivered generated `OOXMLnamespaceids.hxx`; NS constants are
test-local copies sourced from `oox/source/token/namespaces.txt`
(documented in-file) to avoid the cross-module CustomTarget dependency.

## 3. MCE semantics notes (unchanged scope)

- Ancestor `mc:Ignorable` is still not propagated into `MceAlternateContext`
  (only the AlternateContent element's own attributes are pushed).
  `Requires` resolution is independent and now correct. Tracked follow-up.
- oox `FragmentHandler` bare-token comparison (Calc/Impress) untouched,
  per scope. Tracked follow-up. Note the SAX xmlns exposure benefits it
  if/when fixed (same extraction path).

## 4. Test results after restructure (Linux)

- `oox_mce`: **24/24 pass** (unchanged original suites).
- `writerfilter_mce` (new): **10/10 pass**, incl. R01
  (`ELIGIBLE_CHOICE_CONTENT` present, `FALLBACK_CONTENT_SHOULD_NOT_APPEAR`
  absent) through real FastParser + production Writer handler tree.
- Diagnostics: `MCE_DIAGNOSTICS=1` R01 parse emits 41 trace lines
  (previously empty).

## 5. Remaining pre-commit steps (recommended)

1. Clean gbuild CustomTarget run in a healthy tree (see §2 limitation).
2. FreeBSD 15.1 runtime R01 DOCX validation (actual installation path).
3. Decide on `mc:Ignorable` ancestor follow-up scheduling (§3).

No commit made.
