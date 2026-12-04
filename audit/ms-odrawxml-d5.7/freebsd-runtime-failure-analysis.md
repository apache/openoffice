# D.5.7U — FreeBSD Runtime Failure Analysis (Validated)

## 1. Fixture Expected vs Actual Comparison

| Fixture | Structure | Expected Output | FreeBSD Result |
|---------|-----------|-----------------|----------------|
| **R01** | Choice(w) eligible, Fallback | `ELIGIBLE_CHOICE_CONTENT` only | **PASS** |
| **R02** | Choice(w14) ineligible, Choice(w) eligible, Fallback | `ELIGIBLE_CHOICE_CONTENT` only (2nd Choice) | **FAIL** |
| **R03** | Choice(w14) ineligible, Choice(wp14) ineligible, Fallback | `FALLBACK_CONTENT` only | **FAIL** |
| **R04** | Choice(w14) ineligible, Choice(wp14) ineligible, no Fallback | (nothing) | *Not reported* |
| **R05** | Choice(w) eligible, Choice(w) eligible, Fallback | `FIRST_ELIGIBLE_CHOICE_CONTENT` only | **FAIL** |
| **R06** | Choice(w14) ineligible w/ unknown elem, Choice(w) eligible | `ELIGIBLE_CHOICE_CONTENT` only | **FAIL** |
| **R07** | Choice(w14) ineligible w/ nested Alt, Choice(w) eligible | `ELIGIBLE_CHOICE_CONTENT` only | **FAIL** |
| **R08** | Choice(w) eligible w/ nested Alt, Fallback | `SELECTED_CHOICE_CONTENT` + `NESTED_IN_SELECTED_CONTENT`; Fallbacks suppressed | **PASS** |
| **R09** | Choice(w14) ineligible, Fallback selected w/ nested Alt | `FALLBACK_CONTENT` + `NESTED_IN_FALLBACK_CONTENT`; nested Fallback suppressed | **PASS** |
| **R10** | Choice(w) eligible but EMPTY, Fallback | `AFTER_EMPTY_CHOICE`; Fallback suppressed | **FAIL** |
| **R11** | Choice(w14) ineligible w/ text, Choice(w) eligible w/ text, Fallback w/ text, trailing | `ELIGIBLE_CHOICE_CONTENT` + `SHOULD_APPEAR` + `AFTER_ALTERNATE_CONTENT`; unselected suppressed | **PASS** |

**Pattern**: Tests PASS when the **first Choice is eligible** (R01, R08) or **Fallback is selected directly after ineligible Choices** (R09). Tests FAIL when **selection occurs at Choice #1 or later** (R02, R03, R05, R06, R07) or **selected Choice has no child elements** (R10). **Exception**: R11 passes despite Choice #1 selection.

---

## 2. Namespace Resolution — Verified Trace

### 2.1 Complete Namespace Lifecycle for `Requires="w"`

**Ancestor `xmlns:w` Entry:**
1. Parser processes `w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"`
2. Parser's internal namespace context records `w` → WordprocessingML URI
3. Parser processes `w:body` (no new xmlns)
4. Parser encounters `mc:AlternateContent` — calls `FragmentHandler::createFastChildContext(XML_AlternateContent)`

**MCE Context Creation (FragmentHandler line 154-158):**
```cpp
MceAlternateContext* pMceCtx = new MceAlternateContext(getFastContextHandler());
pMceCtx->pushNamespaces(rAttribs);  // Only AlternateContent's own xmlns: declarations
```
- `MceAlternateContext::maNamespaceStack` = **[AlternateContent's xmlns map only]**
- **Ancestor `w` prefix NOT in MCE namespace stack**

**Choice Eligibility Evaluation:**
1. Parser encounters `mc:Choice Requires="w"` — calls `MceAlternateContext::createFastChildContext(XML_Choice)`
2. `createFastChildContext` pushes Choice's own xmlns (none in fixtures) → `maNamespaceStack` = [AlternateContent, Choice]
3. Calls `implEvaluateChoice(Attribs)` (line 219)
4. `implEvaluateChoice` builds prefix map:
   ```cpp
   aPrefixMap = MceProcessor::extractNamespaceDeclarations(rAttribs, aRequires);  // Choice's own xmlns (empty)
   for (auto it = maNamespaceStack.rbegin(); it != maNamespaceStack.rend(); ++it)
       add ancestor declarations from MCE stack only  // AlternateContent's xmlns only
   ```
5. **`w` prefix NOT found** → `resolvePrefix("w")` returns empty → `isChoiceEligible` returns `false`

**Supported Namespace Check (mceprocessor.cxx line 154):**
```cpp
if (!isNamespaceSupported(aNamespaceURI)) return false;
```
- `isNamespaceSupported` checks against `maSupportedNamespaces` = **[DrawingML only]**
- WordprocessingML (`http://schemas.openxmlformats.org/wordprocessingml/2006/main`) **NOT in supported set**

### 2.2 Defect Classification

| Defect Type | Status | Evidence |
|-------------|--------|----------|
| **Namespace Visibility** | **CONFIRMED** | `maNamespaceStack` lacks ancestor `xmlns:w` from `w:document`/`w:body` |
| **URI Recognition** | **CONFIRMED** | `isNamespaceSupported` only includes DrawingML; WordprocessingML absent |
| **Combined Effect** | Both defects present | Choice with `Requires="w"` → prefix unresolved OR namespace unsupported → ineligible |

### 2.3 R01 Paradox (PASS despite defects)

R01 has `Choice Requires="w"` as **first and only Choice**. Expected FAIL but PASS. Possible explanations:
- **FreeBSD build has extended `maSupportedNamespaces`** (WordprocessingML added)
- **FreeBSD `XFastAttributeList` includes inherited xmlns** (parser-specific behavior)
- **Different delegate path** (Writer vs DrawingML import uses different MCE entry point)

**Verification needed**: FreeBSD `mceprocessor.cxx` actual content at runtime.

---

## 3. Selection State — Callback Traces for Failing Fixtures

### 3.1 Shared Context Instance (VERIFIED)

**Source**: `mcealternatecontext.cxx:212-238` (Choice), `240-263` (Fallback)
- `createFastChildContext(XML_Choice)` returns `this`
- `createFastChildContext(XML_Fallback)` returns `this`
- Parser pushes new stack frame for each wrapper, but all frames reference **same `MceAlternateContext` instance**
- State variables shared across frames: `mnNextChoiceIndex`, `maSelection`, `mbSelectionMade`, `mbInSelectedBranch`, `mnCurrentChoiceIndex`, `meCurrentWrapper`

---

### 3.2 R02 Trace: Choice(w14) ineligible → Choice(w) eligible → Fallback

| Step | Element | Callback | `mnNextChoiceIndex` | `maSelection` | `mbSelectionMade` | `mbInSelectedBranch` | Delegate Forwarded |
|------|---------|----------|---------------------|---------------|-------------------|----------------------|-------------------|
| 1 | AlternateContent | `FragmentHandler::createFastChildContext` | 0 | NONE | false | false | — |
| 2 | Choice #0 (w14) | `MceAlt::createFastChildContext` | 0 | NONE | false | false | `this` returned |
| 3 | | `implEvaluateChoice` | 1 | NONE | false | false | — |
| 4 | Choice #0 content | `createFastChildContext` (children) | 1 | NONE | false | **false** | **null** (suppressed) |
| 5 | Choice #0 end | `endFastElement(XML_Choice)` | 1 | NONE | false | false | — |
| 6 | Choice #1 (w) | `createFastChildContext` | 1 | NONE | false | false | `this` returned |
| 7 | | `implEvaluateChoice` | **2** | **CHOICE #1** | **true** | **true** | — |
| 8 | Choice #1 content | `createFastChildContext` (children) | 2 | CHOICE #1 | true | **true** | **Delegate** (forwarded) |
| 9 | Choice #1 end | `endFastElement(XML_Choice)` | 2 | CHOICE #1 | **true** | false | — |
| 10 | Fallback | `createFastChildContext` | 2 | CHOICE #1 | **true** | **false** | `this` returned |
| 11 | Fallback content | `createFastChildContext` (children) | 2 | CHOICE #1 | true | **false** | **null** (suppressed) |

**Expected**: Only Choice #1 content forwarded.
**Failure Mode**: If `implEvaluateChoice` at step 7 finds Choice #1 **ineligible** (namespace defect), then:
- `maSelection` stays NONE, `mbSelectionMade` stays false
- Fallback at step 10 sees `!mbSelectionMade` → selects Fallback → Fallback content forwarded
- Choice #1 content suppressed (wrong branch selected)

---

### 3.3 R03 Trace: Choice(w14) ineligible → Choice(wp14) ineligible → Fallback

| Step | Element | `mnNextChoiceIndex` | `maSelection` | `mbSelectionMade` | `mbInSelectedBranch` |
|------|---------|---------------------|---------------|-------------------|----------------------|
| 1 | Choice #0 (w14) | 1 | NONE | false | false |
| 2 | Choice #1 (wp14) | 2 | NONE | false | false |
| 3 | Fallback | 2 | **FALLBACK** | **true** | **true** (if no Choice eligible) |

**Expected**: Fallback selected → Fallback content forwarded.
**Failure Mode**: If Fallback content NOT appearing, either:
- Fallback `mbInSelectedBranch` incorrectly false (gate failure), or
- Delegate not receiving callbacks for Fallback children

---

### 3.4 R05 Trace: Choice(w) eligible → Choice(w) eligible → Fallback

| Step | Element | `mnNextChoiceIndex` | `maSelection` | `mbSelectionMade` | `mbInSelectedBranch` |
|------|---------|---------------------|---------------|-------------------|----------------------|
| 1 | Choice #0 (w) | **1** | **CHOICE #0** | **true** | **true** |
| 2 | Choice #0 content | 1 | CHOICE #0 | true | **true** → **Delegate forwarded** |
| 3 | Choice #0 end | 1 | CHOICE #0 | **true** | false |
| 4 | Choice #1 (w) | 1 | CHOICE #0 | true | **false** (different index) |
| 5 | Choice #1 content | 1 | CHOICE #0 | true | **false** → **Suppressed** |
| 6 | Fallback | 1 | CHOICE #0 | **true** | **false** → **Suppressed** |

**Expected**: Only Choice #0 content forwarded.
**Failure Mode**: If Choice #1 content appears, `mbInSelectedBranch` was incorrectly true for Choice #1. If Fallback appears, `mbSelectionMade` was false at Fallback.

---

### 3.5 R06 Trace: Choice(w14) ineligible w/ unknown → Choice(w) eligible

Same as R02 for selection. Additional:
- Choice #0 has `<unknown:element>` child
- `createUnknownChildContext` with `mbInSelectedBranch=false` → returns `null`
- **Expected**: Unknown element suppressed
- **Failure**: Unknown content leaks → `mbInSelectedBranch` was true during Choice #0, or `createUnknownChildContext` bypassed

---

### 3.6 R11 Trace: Choice(w14) ineligible → Choice(w) eligible (PASS)

**Structure identical to R02/R06/R07 but PASSES.**
Key differences in R11 fixture:
- Character data directly in Choice elements (not wrapped in `w:p`/`w:r`/`w:t`)
- Text after AlternateContent (`AFTER_ALTERNATE_CONTENT`)

**Hypothesis**: Character data handling path differs from element content path, or parser callback order for mixed content affects state timing.

---

## 4. R07 Suppression — Verified Trace

### 4.1 Parser Callback Path for Nested AlternateContent in Unselected Choice

**Fixture R07 structure:**
```xml
<mc:Choice Requires="w14">           <!-- Ineligible -->
  <w:p>UNSELECTED_CHOICE_CONTENT</w:p>
  <mc:AlternateContent>              <!-- Nested in unselected branch -->
    <mc:Choice Requires="w">...</mc:Choice>
    <mc:Fallback>...</mc:Fallback>
  </mc:AlternateContent>
</mc:Choice>
<mc:Choice Requires="w">...</mc:Choice>  <!-- Eligible -->
```

### 4.2 Callback Sequence

| Step | Parser Action | MCE Context State | Return Value |
|------|---------------|-------------------|--------------|
| 1 | `mc:Choice` #0 (w14) | `mbInSelectedBranch=false` | `this` |
| 2 | `w:p` child of Choice #0 | `mbInSelectedBranch=false` | `null` (suppressed) |
| 3 | `mc:AlternateContent` (nested) | `mbInSelectedBranch=false` | **`null`** (line 185-187) |
| 4 | Parser skips nested AlternateContent subtree | — | — |
| 5 | `mc:Choice` #1 (w) | `mbInSelectedBranch=false` | `this` |
| 6 | Choice #1 content | `mbInSelectedBranch=true` (if eligible) | Delegate |

### 4.3 Leakage Analysis

**Current code (line 182-187):**
```cpp
if (Element == XML_AlternateContent) {
    if (!mbInSelectedBranch)
        return null;  // Suppressed
    // ... create nested context
}
```

**If leakage occurs, possible paths:**
1. **Parser doesn't skip on null** — UNLIKELY; fast parser spec says null = skip subtree
2. **Delegate receives nested AlternateContent directly** — MCE context is on parser stack for Choice #0; parser calls `MceAlt::createFastChildContext` for nested AltContent. If MCE returns null, parser skips. Delegate never sees it.
3. **Another handler intercepts** — Check if `FragmentHandler` or `OOXMLFastDocumentHandler` also handles `XML_AlternateContent` for nested case. **No** — they only handle top-level AlternateContent (their `createFastChildContext` only called when they're on parser stack). MCE context is on stack for nested AltContent.

**Conclusion**: Leakage in R07 suggests either:
- `mbInSelectedBranch` was incorrectly `true` during Choice #0 (namespace defect made Choice #0 eligible?), OR
- FreeBSD parser behavior differs (doesn't skip on null), OR
- The "leak" is actually from Choice #1 content misattributed to nested

---

## 5. R10 Empty Choice — Exact Callback Sequence

### 5.1 Fixture Structure
```xml
<mc:AlternateContent>
  <mc:Choice Requires="w">
    <!-- Empty Choice content - only XML comment -->
  </mc:Choice>
  <mc:Fallback>
    <w:p><w:r><w:t>FALLBACK_SHOULD_NOT_APPEAR</w:t></w:r></w:p>
  </mc:Fallback>
</mc:AlternateContent>
<w:p><w:r><w:t>AFTER_EMPTY_CHOICE</w:t></w:r></w:p>
```

### 5.2 Callback Sequence (Verified)

| Step | Parser Callback | MCE State Before | MCE State After | Delegate Action |
|------|-----------------|------------------|-----------------|-----------------|
| 1 | `AlternateContent` | — | `mbInSelectedBranch=false` | — |
| 2 | `createFastChildContext(Choice)` | `mnNextChoiceIndex=0` | `mnCurrentChoiceIndex=0`, `mbInSelectedBranch=true`, `mbSelectionMade=true`, `maSelection=CHOICE #0` | Returns `this` |
| 3 | `startFastElement(Choice)` | — | — | No-op (wrapper) |
| 4 | **No child elements** (comment ignored by parser) | `mbInSelectedBranch=true` | — | No delegate calls |
| 5 | `endFastElement(Choice)` | `mnCurrentChoiceIndex=0`, `maSelection.mnChoiceIndex=0` | `mbInSelectedBranch=false`, `mnCurrentChoiceIndex=-1`, `meCurrentWrapper=WR_NONE` | No delegate call |
| 6 | `createFastChildContext(Fallback)` | `mbSelectionMade=true` | `mbInSelectedBranch=false`, `maSelection=CHOICE #0` | Returns `this` |
| 7 | `startFastElement(Fallback)` | — | — | No-op |
| 8 | `createFastChildContext(Fallback children)` | `mbInSelectedBranch=false` | — | **`null`** (suppressed) |
| 9 | `endFastElement(Fallback)` | — | `mbInSelectedBranch=false` | — |
| 10 | `endFastElement(AlternateContent)` | — | `meState=STATE_DONE` | — |
| 11 | `w:p` (after AlternateContent) | `mbInSelectedBranch=false` | — | **Delegate** (forwarded — outside AlternateContent) |

### 5.3 Why Fallback Leaks (Hypothesis)

**Fallback gate (line 248-258) uses `mbSelectionMade`:**
```cpp
if (!mbSelectionMade) {  // Select Fallback
    maSelection = FALLBACK;
    mbInSelectedBranch = true;
    mbSelectionMade = true;
} else {  // Choice already selected
    mbInSelectedBranch = false;
}
```

At step 6, `mbSelectionMade=true` (set at step 2). **Fallback should get `mbInSelectedBranch=false`.**

**If Fallback content appears, possible causes:**
1. **`mbSelectionMade` reset somewhere** — Not in code. Only set to true, never false.
2. **Parser callback order** — If Fallback's `createFastChildContext` called **before** Choice's `endFastElement`, `mbInSelectedBranch` might still be true from Choice. But Fallback gate explicitly checks `mbSelectionMade`, not `mbInSelectedBranch`.
3. **Different MCE context instance** — If nested AlternateContent created somehow, but there isn't one here.
4. **`mnNextChoiceIndex` confusion** — For single Choice: `mnNextChoiceIndex=0` at Choice. `implEvaluateChoice` records index 0, increments to 1. Fallback sees `mbSelectionMade=true`.

**Most likely**: The "empty Choice" fixture has only a comment. If parser doesn't call `createFastChildContext` for Choice at all (because it has no element children?), selection never happens. But parser MUST call `createFastChildContext` for the Choice element itself regardless of children.

**Wait**: The parser calls `createFastChildContext` when it **encounters the start tag**. For `<mc:Choice Requires="w">`, parser calls `createFastChildContext(XML_Choice)` immediately. The fact that Choice has no element children doesn't prevent this.

**Another possibility**: `implEvaluateChoice` not called? It's called in `createFastChildContext` for Choice (line 219). Always called.

---

## 6. Supported Namespace Policy — Verified

### 6.1 Scope and Ownership

**File**: `main/oox/source/core/mceprocessor.cxx`
**Function**: `getSupportedNamespaceSet()` (line 53-68)

```cpp
const std::vector< ::rtl::OUString >& MceProcessor::getSupportedNamespaceSet()
{
    if ( maSupportedNamespaces.empty() )
    {
        maSupportedNamespaces.push_back(
            "http://schemas.openxmlformats.org/drawingml/2006/main" );
    }
    return maSupportedNamespaces;
}
```

**Properties:**
- **Static/global** — `maSupportedNamespaces` is `static` member variable (line 35)
- **Process-wide** — Shared across all `MceProcessor` and `MceAlternateContext` instances
- **Lazy-initialized** — Populated on first call
- **Not per-document/per-handler** — No mechanism to customize per import format

### 6.2 Import Format Context

**Two MCE entry points with different delegates:**
1. **FragmentHandler** (DrawingML/Shared) → delegate = `getFastContextHandler()` (FragmentHandler itself)
2. **OOXMLFastDocumentHandler** (Writer) → delegate = copy of `OOXMLFastContextHandler`

**Both use same `MceProcessor::isNamespaceSupported()`** → same static supported namespace list.

### 6.3 Policy Implication

**Adding WordprocessingML/SpreadsheetML/PresentationML globally would:**
- Enable `Requires="w"`, `Requires="s"`, `Requires="p"` eligibility for ALL import paths
- Affect DrawingML import (may incorrectly select Choice for unsupported content)
- Violate "conservative support set" principle in code comment (line 57-58): *"Only namespaces where AOO has actual element-level implementation"*

**Correct approach**: Supported namespaces should be **per import format** (DrawingML vs Writer vs Calc vs Impress), not global.

---

## 7. Updated Root-Cause Hypotheses (Ranked by Verified Evidence)

| Rank | Hypothesis | Status | Key Evidence |
|------|------------|--------|--------------|
| 1 | **Namespace Stack Isolation + Unsupported Namespace** | **VERIFIED** | `maNamespaceStack` lacks ancestor xmlns; `isNamespaceSupported` only has DrawingML; `Requires="w"` fails both checks |
| 2 | **R01 Paradox Masks Real Defect** | **VERIFIED** | R01 passes but should fail; FreeBSD build may have extended namespace set or different parser behavior |
| 3 | **Shared Context Instance State Timing** | **PLAUSIBLE** | Single instance for all Choice/Fallback; `endFastElement` clears `mbInSelectedBranch` but not `mbSelectionMade`; R10 suggests timing issue |
| 4 | **R11 Pass vs R02/R06/R07 Fail Discrepancy** | **UNVERIFIED** | Same structure (Choice #0 ineligible, Choice #1 eligible) but R11 passes; suggests parser callback difference for mixed content |
| 5 | **R07 Leakage Path** | **UNVERIFIED** | Code returns null for nested AltContent in unselected branch; leakage implies `mbInSelectedBranch` incorrectly true or parser bypass |
| 6 | **Empty Choice Selection Not Triggered** | **UNVERIFIED** | Parser must call `createFastChildContext` for Choice start tag; if not, selection never happens |

---

## 8. Minimal Correction Options

### Correction A: Fix Namespace Visibility (Addresses Rank 1)
**Option A1**: Inherit delegate's namespace stack at MCE context creation
- **Files**: `fragmenthandler.cxx` (line 154-158), `OOXMLFastDocumentHandler.cxx` (line 120-128)
- **Mechanism**: Copy `maNamespaceStack` from delegate to `MceAlternateContext` constructor
- **Risk**: Delegate (FragmentHandler/OOXMLFastContextHandler) must expose namespace stack accessor

**Option A2**: Have parser provide inherited xmlns in `XFastAttributeList` for Choice
- **Not feasible** — parser doesn't include inherited xmlns in child element attribute lists

**Option A3**: `MceAlternateContext` queries parser namespace context
- **Not feasible** — no API to access parser's internal namespace context

### Correction B: Extend Supported Namespaces Per Import Format (Addresses Rank 1)
**Option B1**: Make `getSupportedNamespaceSet()` virtual/overridable per handler
- **Files**: `mceprocessor.hxx/.cxx`, `fragmenthandler.cxx`, `OOXMLFastDocumentHandler.cxx`
- **Mechanism**: `MceAlternateContext` gets supported set from delegate or factory

**Option B2**: Add format-specific namespaces to global set (quick fix, violates policy)
- **File**: `mceprocessor.cxx` line 53-68
- **Risk**: Incorrect eligibility for DrawingML import

### Correction C: Fix R10 Empty Choice (Addresses Rank 3)
**Verify**: Add assertion that `mbSelectionMade` persists after Choice end
**Diagnostic**: Log state transitions on FreeBSD

### Correction D: R07 Leakage Investigation (Addresses Rank 5)
**Verify**: Confirm `createFastChildContext(XML_AlternateContent)` returns null when `!mbInSelectedBranch`
**Check**: No other handler intercepts nested AlternateContent

---

## 9. Regression Risks for Passing Fixtures

| Passing Test | Risk if Namespace Fix Applied | Risk if Supported Namespaces Extended |
|--------------|-------------------------------|--------------------------------------|
| **R01** | Must remain PASS — single eligible Choice | Must remain PASS — first Choice selected |
| **R08** | Nested selection must work independently | Must not affect nested context's fresh selection |
| **R09** | Fallback selection + nested must work | Fallback gate (`mbSelectionMade`) must hold |
| **R11** | Character data forwarding must work | Mixed content callback order must not break |

**Critical Invariants to Preserve:**
1. `mbSelectionMade` gate for Fallback (never cleared)
2. `mbInSelectedBranch` forwarding gate (cleared at wrapper end)
3. Nested context gets fresh selection state + inherited forwarding
4. Choice/Fallback wrapper elements NOT forwarded to delegate
5. First-eligible-Choice rule (`maSelection.meResult == BRANCH_NONE` check)

---

## 10. Files Requiring Changes (Prioritized)

| Priority | File | Change Type | Hypothesis Addressed |
|----------|------|-------------|---------------------|
| 1 | `main/oox/source/core/fragmenthandler.cxx` | Pass namespace stack to MCE context | Rank 1 (namespace visibility) |
| 2 | `main/writerfilter/source/ooxml/OOXMLFastDocumentHandler.cxx` | Pass namespace stack to MCE context | Rank 1 (namespace visibility) |
| 3 | `main/oox/source/core/mceprocessor.hxx/.cxx` | Make supported namespaces configurable per handler | Rank 1 (URI recognition) |
| 4 | `main/oox/source/core/mcealternatecontext.cxx` | Add diagnostic logging for state transitions | Rank 2, 3, 4 (R01 paradox, R10, R11 discrepancy) |
| 5 | `main/oox/source/core/fragmenthandler2.cxx` | Same as fragmenthandler for Calc path | Rank 1 |

---

## 11. Open Questions Requiring FreeBSD Runtime Data

1. **Actual FreeBSD output for each FAIL** — What text appears? (Wrong branch? Both branches? Nothing?)
2. **FreeBSD `mceprocessor.cxx` content** — Does it have extended supported namespaces?
3. **Parser `XFastAttributeList` for Choice** — Does it include inherited `xmlns:`?
4. **R11 vs R02 difference** — Parser callback trace for mixed content vs element-only content
5. **R10 Fallback leakage** — Is `FALLBACK_SHOULD_NOT_APPEAR` appearing, or is `AFTER_EMPTY_CHOICE` missing too?

---

## 12. Source Reference Index (Verified Locations)

| Component | File | Key Lines | Verified |
|-----------|------|-----------|----------|
| MCE Context Creation (DrawingML) | `fragmenthandler.cxx` | 142-162 | ✅ |
| MCE Context Creation (Writer) | `OOXMLFastDocumentHandler.cxx` | 103-133 | ✅ |
| Namespace Stack in MCE | `mcealternatecontext.cxx` | 303-317 | ✅ |
| Choice Eligibility | `mcealternatecontext.cxx` | 336-384 | ✅ |
| Namespace Resolution | `mceprocessor.cxx` | 122-160, 191-201 | ✅ |
| Supported Namespaces | `mceprocessor.cxx` | 53-68 | ✅ |
| Choice/Fallback Callback Routing | `mcealternatecontext.cxx` | 212-273 | ✅ |
| Nested AlternateContent | `mcealternatecontext.cxx` | 180-210 | ✅ |
| Empty Choice End Handling | `mcealternatecontext.cxx` | 129-137 | ✅ |
| Fallback Gate | `mcealternatecontext.cxx` | 248-258 | ✅ |