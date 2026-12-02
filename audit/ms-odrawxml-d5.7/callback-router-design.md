# D.5.7S — MCE Callback Router Design

**Objective**: Complete, source-grounded design for fixing Choice/Fallback dispatch in `MceAlternateContext`. No production changes.

---

## 1. Verified Fast-Parser Callback Sequence

**Source**: `main/sax/source/fastparser/fastparser.cxx:800–865`

### Element Start Flow
```
FastSaxParser encounters <element>
  │
  ├─ Known element (token != DONTKNOW):
  │    xParentContext = maContextStack.top()->mxContext
  │    xContext = xParentContext->createFastChildContext(token, xAttr)  [line 824]
  │    if (xContext.is()) {
  │        maContextStack.top()->mxContext = xContext        [line 831]
  │        xContext->startFastElement(token, xAttr)           [line 832]
  │    }
  │
  └─ Unknown element:
       xContext = xParentContext->createUnknownChildContext(ns, name, xAttr) [line 811]
       if (xContext.is()) {
           maContextStack.top()->mxContext = xContext         [line 817]
           xContext->startUnknownElement(ns, name, xAttr)     [line 818]
       }
```

### Element End Flow
```
FastSaxParser encounters </element>
  │
  ├─ Known element:
  │    xContext = maContextStack.top()->mxContext             [line 849]
  │    xContext->endFastElement(token)                        [line 854]
  │    popContext()                                           [line 863]
  │
  └─ Unknown element:
       xContext->endUnknownElement(ns, name)                  [line 856]
       popContext()
```

### Character Data Flow
```
FastSaxParser::callbackCharacters [line 868–880]
  xContext = maContextStack.top()->mxContext                  [line 871]
  xContext->characters(aChars)                                [line 874]
```

### Key Invariants
1. **Same context instance** receives `createFastChildContext`, `startFastElement`, children, `endFastElement`.
2. **Null return from `createFastChildContext`** = element and entire subtree skipped (no start, no children, no end).
3. **Context stack top** always receives `characters()` and child `createFastChildContext` calls.
4. **Delegate bypass**: If context A returns context B from `createFastChildContext`, B receives all subsequent callbacks for that element and its descendants. A is no longer on the stack for that subtree.

---

## 2. Current MCE Integration Points

### FragmentHandler (base)
```cpp
// main/oox/source/core/fragmenthandler.cxx:144–162
Reference<XFastContextHandler> FragmentHandler::createFastChildContext(sal_Int32 Element, ...) {
    if (Element == XML_AlternateContent) {
        MceAlternateContext* p = new MceAlternateContext(getFastContextHandler());
        p->pushNamespaces(Attribs);  // Push AlternateContent namespaces
        return p;  // MceAlternateContext becomes active context
    }
    return 0;
}
```

### FragmentHandler2 (Calc/Writer path)
```cpp
// main/oox/source/core/fragmenthandler2.cxx:62–73
Reference<XFastContextHandler> FragmentHandler2::createFastChildContext(sal_Int32 nElement, ...) {
    Reference<XFastContextHandler> xMce = FragmentHandler::createFastChildContext(nElement, rxAttribs);
    if (xMce.is()) return xMce;  // MCE intercepts first
    return implCreateChildContext(nElement, rxAttribs);  // Normal path
}
```

### OOXMLFastDocumentHandler (Writer path)
```cpp
// main/writerfilter/source/ooxml/OOXMLFastDocumentHandler.cxx:103–133
Reference<XFastContextHandler> OOXMLFastDocumentHandler::createFastChildContext(sal_Int32 Element, ...) {
    if (Element == oox::XML_AlternateContent) {
        // Creates delegate as copy of current context handler
        OOXMLFastContextHandler::Pointer_t pCtxHandler = getContextHandler();
        Reference<XFastContextHandler> xDelegate(new OOXMLFastContextHandler(*pCtxHandler.get()));
        MceAlternateContext* pMceCtx = new MceAlternateContext(xDelegate);
        pMceCtx->pushNamespaces(rAttribs);
        return pMceCtx;
    }
    return OOXMLFactory::getInstance()->createFastChildContextFromStart(getContextHandler().get(), Element);
}
```

**Invariant**: `MceAlternateContext` is created **only** for `XML_AlternateContent`. Its delegate is the context that would have handled the AlternateContent's content (FragmentHandler or OOXMLFastContextHandler).

---

## 3. Callback Ownership Table

| Element | `createFastChildContext` Receiver | Returns | `startFastElement` Receiver | Children Receiver | `endFastElement` Receiver | `characters()` Receiver |
|---------|-----------------------------------|---------|----------------------------|-------------------|---------------------------|-------------------------|
| `mc:AlternateContent` | Parent (FragmentHandler/DocumentHandler) | `MceAlternateContext` | `MceAlternateContext` | `MceAlternateContext` | `MceAlternateContext` | `MceAlternateContext` |
| `mc:Choice` | **`MceAlternateContext`** | **See design below** | **Design-dependent** | **Design-dependent** | **Design-dependent** | **Design-dependent** |
| `mc:Fallback` | **`MceAlternateContext`** | **See design below** | **Design-dependent** | **Design-dependent** | **Design-dependent** | **Design-dependent** |
| Ordinary in selected branch | `MceAlternateContext` | Delegate context | Delegate | Delegate | Delegate | Delegate |
| Nested `mc:AlternateContent` | `MceAlternateContext` | New `MceAlternateContext` | New `MceAlternateContext` | New `MceAlternateContext` | New `MceAlternateContext` | New `MceAlternateContext` |
| Ordinary in unselected branch | `MceAlternateContext` | **null** | (skipped) | (skipped) | (skipped) | (skipped) |

---

## 4. Explicit Context State Definition

### Required Concepts (Must Be Separable)

| Concept | Description | Current Field | Adequate? |
|---------|-------------|---------------|-----------|
| **Branch selection result** | Which branch won: none, Choice N, or Fallback | `maSelection` (enum + index) | **Yes** |
| **Current wrapper** | Which structural element we're in: AlternateContent, Choice N, Fallback, or none | `mnCurrentBranchIndex` + `mbInFallback` | **Partially** — needs wrapper type |
| **Wrapper selected?** | Is the current Choice/Fallback the selected branch? | Implicit in `mbInSelectedBranch` | **No** — conflated with "inside branch" |
| **Inside selected branch?** | Are we currently forwarding content to delegate? | `mbInSelectedBranch` | **No** — conflated with wrapper selection |
| **Selection made?** | Has ANY branch been selected for this AlternateContent? | **Missing** | **No** — **NEW FIELD REQUIRED** |
| **Nested context ownership** | Does parent wait while nested processes? | Implicit (stack) | **Yes** — parser stack handles this |

### Proposed State Fields
```cpp
// In MceAlternateContext:
enum WrapperType { WR_NONE, WR_CHOICE, WR_FALLBACK };

WrapperType          meCurrentWrapper;      // Which wrapper we're in (Choice N, Fallback, or none)
sal_Int32            mnCurrentChoiceIndex;  // If WR_CHOICE, which Choice (0-based)
MceProcessor::Selection maSelection;        // Final selection result (BRANCH_NONE/CHOICE/FALLBACK)
bool                 mbSelectionMade;       // TRUE once any branch selected (Choice or Fallback)
bool                 mbInSelectedBranch;    // TRUE only while inside the selected wrapper
bool                 mbInFallback;          // TRUE while inside Fallback element (redundant with WR_FALLBACK)
```

**State Separation Principle**:
- `maSelection` = **result** (immutable after set)
- `mbSelectionMade` = **gate** (prevents re-selection)
- `meCurrentWrapper` + `mnCurrentChoiceIndex` = **position** (where we are structurally)
- `mbInSelectedBranch` = **forwarding flag** (true iff position == selection)

---

## 5. Start/End Callback Symmetry Design

### Core Principle
**`MceAlternateContext` returns `this` for `XML_Choice` and `XML_Fallback`**. It receives all callbacks for the wrapper element and its content. It forwards to delegate **only** when `mbInSelectedBranch == true`.

### Callback Action Table

| Callback | Actions | Delegate Calls |
|----------|---------|----------------|
| `createFastChildContext(XML_Choice, Attribs)` | 1. `pushNamespaces(Attribs)`<br>2. `mnCurrentChoiceIndex = mnNextChoiceIndex`<br>3. `meCurrentWrapper = WR_CHOICE`<br>4. `implEvaluateChoice(Attribs)`<br>5. `bool selected = (maSelection == CHOICE && mnCurrentChoiceIndex == maSelection.mnChoiceIndex)`<br>6. `if (selected) { mbInSelectedBranch = true; mbSelectionMade = true; }`<br>7. `if (meState == STATE_INITIAL) meState = STATE_CHOICE_SCAN;`<br>8. `if (meState == STATE_CHOICE_SCAN && selected) meState = STATE_CHOICE_SELECTED;`<br>9. **Return `this`** | None (we handle it) |
| `startFastElement(XML_Choice, Attribs)` | 1. `processIgnorableAttribute(Attribs)`<br>2. `processProcessContent(Attribs)`<br>3. **No delegate call** (Choice element itself not forwarded) | None |
| `createFastChildContext(child, Attribs)` | 1. `pushNamespaces(Attribs)`<br>2. `if (child == XML_AlternateContent) { if (!mbInSelectedBranch) return null; return new nested MceAlternateContext(this); }`<br>3. `if (mbInSelectedBranch && mxDelegate) return mxDelegate->createFastChildContext(...)`<br>4. `return null` | Delegates only if `mbInSelectedBranch` |
| `startFastElement(child, Attribs)` | 1. `processIgnorableAttribute`<br>2. `processProcessContent`<br>3. `if (mbInSelectedBranch && mxDelegate) mxDelegate->startFastElement(...)` | **Only if `mbInSelectedBranch`** |
| `characters(chars)` | `if (mbInSelectedBranch && mxDelegate) mxDelegate->characters(chars)` | **Only if `mbInSelectedBranch`** |
| `endFastElement(child)` | `if (mbInSelectedBranch && mxDelegate) mxDelegate->endFastElement(child)` | **Only if `mbInSelectedBranch`** |
| `endFastElement(XML_Choice)` | 1. `if (meCurrentWrapper == WR_CHOICE && mnCurrentChoiceIndex == maSelection.mnChoiceIndex) mbInSelectedBranch = false;`<br>2. `meCurrentWrapper = WR_NONE`<br>3. `mnCurrentChoiceIndex = -1`<br>4. `popNamespaces()`<br>5. **No delegate call** | None |
| `createFastChildContext(XML_Fallback, Attribs)` | 1. `pushNamespaces(Attribs)`<br>2. `meCurrentWrapper = WR_FALLBACK`<br>3. `mnCurrentChoiceIndex = -1`<br>4. `mbInFallback = true`<br>5. `if (!mbSelectionMade) { maSelection = FALLBACK; mbInSelectedBranch = true; mbSelectionMade = true; meState = STATE_FALLBACK_SELECTED; }`<br>6. `else { mbInSelectedBranch = false; }`<br>7. **Return `this`** | None |
| `startFastElement(XML_Fallback, Attribs)` | 1. `processIgnorableAttribute`<br>2. `processProcessContent`<br>3. **No delegate call** | None |
| `endFastElement(XML_Fallback)` | 1. `mbInSelectedBranch = false`<br>2. `mbInFallback = false`<br>3. `meCurrentWrapper = WR_NONE`<br>4. `mnCurrentChoiceIndex = -1`<br>5. `popNamespaces()` | None |
| `endFastElement(XML_AlternateContent)` | 1. `meState = STATE_DONE`<br>2. `mbInSelectedBranch = false`<br>3. `popNamespaces()`<br>4. **No delegate call** | None |

### Symmetry Guarantees
| Wrapper | Delegate `start` Called? | Delegate `end` Called? | Balanced? |
|---------|--------------------------|------------------------|-----------|
| Selected Choice | For each child element | For each child element | **Yes** — same `mbInSelectedBranch` guard |
| Selected Fallback | For each child element | For each child element | **Yes** — same `mbInSelectedBranch` guard |
| Unselected Choice/Fallback | Never | Never | **Yes** — both suppressed |
| Choice/Fallback element itself | Never | Never | **Yes** — structural, not forwarded |
| Nested AlternateContent | New context handles | New context handles | **Yes** — separate context |

---

## 6. Namespace Lifetime Design

### Namespace Stack Protocol
```
pushNamespaces(Attribs) called in:
  - createFastChildContext(XML_AlternateContent)  [FragmentHandler line 156]
  - createFastChildContext(XML_Choice)            [MceAlternateContext design]
  - createFastChildContext(XML_Fallback)          [MceAlternateContext design]
  - createFastChildContext(ordinary)              [MceAlternateContext design, if selected]

popNamespaces() called in:
  - endFastElement(XML_AlternateContent)
  - endFastElement(XML_Choice)
  - endFastElement(XML_Fallback)
  - endFastElement(ordinary)   [via FragmentHandler::endFastElement -> popNamespaces]
```

### Scope Verification

| Element | Namespaces Pushed | Namespaces Popped | Requires Resolution Scope |
|---------|-------------------|-------------------|---------------------------|
| `mc:AlternateContent` | Yes (line 156) | At `endFastElement(AlternateContent)` | Ancestor of all Choices |
| `mc:Choice` (each) | Yes (in `createFastChildContext`) | At `endFastElement(Choice)` | **Its own declarations + ancestors** |
| Nested `mc:AlternateContent` | Yes (in its `createFastChildContext`) | At its `endFastElement` | Its own + all ancestors |
| Skipped Choice | **Never pushed** (returns null) | N/A | Not evaluated |

### `Requires` Prefix Resolution
**Location**: `implEvaluateChoice` [mcealternatecontext.cxx:306–354]

```cpp
// Builds prefix map from Choice element's attributes
aPrefixMap = MceProcessor::extractNamespaceDeclarations(rAttribs, aRequires);

// Adds ancestor declarations (current overrides ancestor)
for (auto it = maNamespaceStack.rbegin(); it != maNamespaceStack.rend(); ++it) {
    for (pair : *it) if (!already_in_aPrefixMap) aPrefixMap.push_back(pair);
}

// Resolves each prefix in aRequires via resolvePrefix() which searches stack
```

**Correctness**: 
- Choice's own `xmlns:` declarations pushed **before** `implEvaluateChoice` runs (in `createFastChildContext`).
- Ancestor stack includes AlternateContent and all outer elements.
- Prefix resolution searches from innermost to outermost — correct per XML Namespaces spec.

---

## 7. Fixture Traces

### R02: Ineligible Choice → Eligible Choice → Fallback
**Fixture**: Choice(w14) ineligible, Choice(w) eligible, Fallback present

| Step | Element | `maSelection` | `mbSelectionMade` | `mbInSelectedBranch` | Delegate Callbacks |
|------|---------|---------------|-------------------|----------------------|---------------------|
| 1 | AlternateContent | NONE | false | false | — |
| 2 | Choice #0 (w14) | NONE | false | false | — |
| 3 | Choice #0 content | NONE | false | false | **Suppressed** |
| 4 | /Choice #0 | NONE | false | false | — |
| 5 | Choice #1 (w) | CHOICE #1 | **true** | **true** | — |
| 6 | Choice #1 content | CHOICE #1 | true | **true** | **Forwarded** → `ELIGIBLE_CHOICE_CONTENT` |
| 7 | /Choice #1 | CHOICE #1 | true | false | — |
| 8 | Fallback | CHOICE #1 | true | false | — |
| 9 | Fallback content | CHOICE #1 | true | false | **Suppressed** |
| 10 | /Fallback | CHOICE #1 | true | false | — |
| 11 | /AlternateContent | CHOICE #1 | true | false | — |

**Result**: Only `ELIGIBLE_CHOICE_CONTENT` imported. ✓

---

### R05: Multiple Eligible Choices → Fallback
**Fixture**: Choice(w), Choice(w), Fallback

| Step | Element | `maSelection` | `mbSelectionMade` | `mbInSelectedBranch` | Delegate Callbacks |
|------|---------|---------------|-------------------|----------------------|---------------------|
| 1 | AlternateContent | NONE | false | false | — |
| 2 | Choice #0 (w) | CHOICE #0 | **true** | **true** | — |
| 3 | Choice #0 content | CHOICE #0 | true | **true** | **Forwarded** → `FIRST_ELIGIBLE_CHOICE_CONTENT` |
| 4 | /Choice #0 | CHOICE #0 | true | false | — |
| 5 | Choice #1 (w) | CHOICE #0 | true | false | — |
| 6 | Choice #1 content | CHOICE #0 | true | false | **Suppressed** |
| 7 | /Choice #1 | CHOICE #0 | true | false | — |
| 8 | Fallback | CHOICE #0 | true | false | — |
| 9 | Fallback content | CHOICE #0 | true | false | **Suppressed** |

**Result**: Only first eligible Choice content imported. ✓

---

### R08: Nested AlternateContent in Selected Choice
**Fixture**: Choice(w) selected, contains nested AlternateContent with Choice(w) and Fallback

| Step | Context | Element | Parent `mbInSelectedBranch` | Nested `maSelection` | Delegate Callbacks |
|------|---------|---------|----------------------------|----------------------|---------------------|
| 1 | Parent | AlternateContent | — | — | — |
| 2 | Parent | Choice #0 (w) | — | CHOICE #0 | — |
| 3 | Parent | Choice #0 content | **true** | — | **Forwarded** → `SELECTED_CHOICE_CONTENT` |
| 4 | Parent | createFastChildContext(nested Alt) | **true** | — | Returns **new MceAlternateContext** |
| 5 | Nested | AlternateContent | true | NONE | — |
| 6 | Nested | Choice #0 (w) | true | CHOICE #0 | — |
| 7 | Nested | Choice #0 content | true | CHOICE #0 | **Forwarded** → `NESTED_IN_SELECTED_CONTENT` |
| 8 | Nested | /Choice #0 | true | CHOICE #0 | — |
| 9 | Nested | Fallback | true | CHOICE #0 | — |
| 10 | Nested | Fallback content | true | CHOICE #0 | **Suppressed** (nested selection) |
| 11 | Nested | /Fallback | true | CHOICE #0 | — |
| 12 | Nested | /AlternateContent | true | CHOICE #0 | — |
| 13 | Parent | /Choice #0 | true | — | — |
| 14 | Parent | Fallback | false (selection made) | — | — |
| 15 | Parent | Fallback content | false | — | **Suppressed** |

**Result**: `SELECTED_CHOICE_CONTENT` + `NESTED_IN_SELECTED_CONTENT`. Parent Fallback suppressed. Nested Fallback suppressed. ✓

**Key**: Nested context created with `mbInSelectedBranch = parent.mbInSelectedBranch` but **fresh** `maSelection`, `mbSelectionMade`, `meCurrentWrapper`.

---

### R09: Nested AlternateContent in Selected Fallback
**Fixture**: Choice(w14) ineligible, Fallback selected, contains nested AlternateContent

| Step | Context | Element | Parent Selection | Nested Selection | Delegate Callbacks |
|------|---------|---------|------------------|------------------|---------------------|
| 1 | Parent | AlternateContent | — | — | — |
| 2 | Parent | Choice #0 (w14) | NONE | — | — |
| 3 | Parent | /Choice #0 | NONE | — | — |
| 4 | Parent | Fallback | **FALLBACK** | — | — |
| 5 | Parent | Fallback content | FALLBACK | — | **Forwarded** → `FALLBACK_CONTENT` |
| 6 | Parent | createFastChildContext(nested Alt) | **true** | — | Returns **new MceAlternateContext** |
| 7 | Nested | AlternateContent | true | NONE | — |
| 8 | Nested | Choice #0 (w) | true | CHOICE #0 | — |
| 9 | Nested | Choice #0 content | true | CHOICE #0 | **Forwarded** → `NESTED_IN_FALLBACK_CONTENT` |
| 10 | Nested | /Choice #0 | true | CHOICE #0 | — |
| 11 | Nested | Fallback | true | CHOICE #0 | — |
| 12 | Nested | Fallback content | true | CHOICE #0 | **Suppressed** |
| 13 | Nested | /AlternateContent | true | CHOICE #0 | — |
| 14 | Parent | /Fallback | FALLBACK | — | — |

**Result**: `FALLBACK_CONTENT` + `NESTED_IN_FALLBACK_CONTENT`. Nested Fallback suppressed. ✓

---

### R10: Empty Eligible Choice → Fallback
**Fixture**: Choice(w) empty, Fallback present

| Step | Element | `maSelection` | `mbSelectionMade` | `mbInSelectedBranch` | Delegate Callbacks |
|------|---------|---------------|-------------------|----------------------|---------------------|
| 1 | AlternateContent | NONE | false | false | — |
| 2 | Choice #0 (w) | CHOICE #0 | **true** | **true** | — |
| 3 | (no content) | CHOICE #0 | true | **true** | (nothing to forward) |
| 4 | /Choice #0 | CHOICE #0 | true | false | — |
| 5 | Fallback | CHOICE #0 | true | false | — |
| 6 | Fallback content | CHOICE #0 | true | false | **Suppressed** |
| 7 | /Fallback | CHOICE #0 | true | false | — |
| 8 | After AlternateContent | CHOICE #0 | true | false | **Forwarded** → `AFTER_EMPTY_CHOICE` |

**Result**: Empty Choice selected → Fallback suppressed. Trailing content appears. ✓

**Critical**: `mbSelectionMade=true` set at Choice selection (step 2), **not dependent on content**.

---

### R11: Selected Choice + Trailing Content + Whitespace
**Fixture**: Choice(w14) ineligible, Choice(w) selected with text, Fallback, trailing content

| Step | Element | `maSelection` | `mbSelectionMade` | `mbInSelectedBranch` | Delegate Callbacks |
|------|---------|---------------|-------------------|----------------------|---------------------|
| 1 | AlternateContent | NONE | false | false | — |
| 2 | Choice #0 (w14) | NONE | false | false | — |
| 3 | Choice #0 text/whitespace | NONE | false | false | **Suppressed** |
| 4 | /Choice #0 | NONE | false | false | — |
| 5 | Choice #1 (w) | CHOICE #1 | **true** | **true** | — |
| 6 | Choice #1 `w:p`/`w:t` | CHOICE #1 | true | **true** | **Forwarded** → `ELIGIBLE_CHOICE_CONTENT` |
| 7 | Choice #1 text `SHOULD_APPEAR` | CHOICE #1 | true | **true** | **Forwarded** → `SHOULD_APPEAR` |
| 8 | /Choice #1 | CHOICE #1 | true | false | — |
| 9 | Fallback | CHOICE #1 | true | false | — |
| 10 | Fallback text/content | CHOICE #1 | true | false | **Suppressed** |
| 11 | /Fallback | CHOICE #1 | true | false | — |
| 12 | /AlternateContent | CHOICE #1 | true | false | — |
| 13 | Trailing `w:p`/`w:t` | CHOICE #1 | true | false | **Forwarded** → `AFTER_ALTERNATE_CONTENT` |

**Result**: Selected Choice content + its character data + trailing content. Unselected Choice/Fallback text suppressed. ✓

---

## 8. Minimal Architecture Proposal

### Design: MCE Context Returns `this` for Choice/Fallback

**Core Change**: `createFastChildContext(XML_Choice)` and `createFastChildContext(XML_Fallback)` return `this` (the `MceAlternateContext` itself), not delegate or null.

**Why This Works**:
- Parser pushes `this` onto context stack → `this` receives ALL callbacks for wrapper and content
- `mbInSelectedBranch` gate controls delegate forwarding
- `mbSelectionMade` gate controls branch selection logic
- Nested AlternateContent creates **new** `MceAlternateContext` (separate instance)

### Context Ownership & Lifetime

```
Parser Stack (during R08 nested case):
┌─────────────────────────────────────┐
│ FragmentHandler / DocumentHandler   │  ← Root
├─────────────────────────────────────┤
│ MceAlternateContext (parent)        │  ← Created for outer AlternateContent
│   mbInSelectedBranch = true         │
│   mbSelectionMade = true            │
│   maSelection = CHOICE #0           │
├─────────────────────────────────────┤
│ MceAlternateContext (nested)        │  ← Created for inner AlternateContent
│   mbInSelectedBranch = true         │  (inherited from parent)
│   mbSelectionMade = false           │  (FRESH - independent selection)
│   maSelection = NONE                │
└─────────────────────────────────────┘
```

**Lifetime Rules**:
1. Parent `MceAlternateContext` created by `FragmentHandler` for outer `AlternateContent`.
2. Parent returns `this` for each `Choice`/`Fallback` → stays on stack for entire AlternateContent.
3. Nested `AlternateContent`: parent `createFastChildContext` creates **new** `MceAlternateContext(delegate=parent.mxDelegate)`.
   - New context pushed on stack.
   - Parent remains on stack below.
   - When nested ends, parser pops nested → parent resumes.
4. Delegate (`mxDelegate`) **never on parser stack** for AlternateContent content. It only receives forwarded callbacks.

### Delegate Forwarding Contract
```cpp
// In MceAlternateContext methods:
if (mbInSelectedBranch && mxDelegate.is()) {
    mxDelegate->startFastElement(...);   // Balanced by
    mxDelegate->endFastElement(...);     // same guard in endFastElement
    mxDelegate->characters(...);         // Characters forwarded
    mxDelegate->createFastChildContext(...);  // Child context creation forwarded
}
```

**Guarantee**: Every delegate `start` has matching `end` because both guarded by same `mbInSelectedBranch` condition, which only changes at wrapper boundaries (Choice/Fallback start/end).

---

## 9. Required Code Changes (Minimal)

### `main/oox/inc/oox/core/mcealternatecontext.hxx`
```cpp
// Add field:
bool mbSelectionMade;        // True once any branch selected
enum WrapperType { WR_NONE, WR_CHOICE, WR_FALLBACK } meCurrentWrapper;
```

### `main/oox/source/core/mcealternatecontext.cxx`

#### Constructor
```cpp
MceAlternateContext::MceAlternateContext(...) :
    ...
    mbSelectionMade(false),
    meCurrentWrapper(WR_NONE),
    mnCurrentChoiceIndex(-1)
{}
```

#### `createFastChildContext` — Core Rewrite
```cpp
Reference<XFastContextHandler> MceAlternateContext::createFastChildContext(
    sal_Int32 Element, const Reference<XFastAttributeList>& Attribs)
{
    pushNamespaces(Attribs);  // Always push for MCE elements

    if (Element == XML_AlternateContent) {
        // Nested AlternateContent: only if inside selected branch
        if (!mbInSelectedBranch) return nullptr;
        MceAlternateContext* p = new MceAlternateContext(mxDelegate);
        p->maNamespaceStack = maNamespaceStack;
        p->maIgnorableNamespaces = maIgnorableNamespaces;
        p->maProcessContentElements = maProcessContentElements;
        p->mbInSelectedBranch = mbInSelectedBranch;  // Inherit forwarding state
        // FRESH selection state:
        p->mbSelectionMade = false;
        p->maSelection.meResult = BRANCH_NONE;
        p->meCurrentWrapper = WR_NONE;
        return p;
    }

    if (Element == XML_Choice) {
        mnCurrentChoiceIndex = mnNextChoiceIndex;
        meCurrentWrapper = WR_CHOICE;
        implEvaluateChoice(Attribs);

        bool selected = (maSelection.meResult == BRANCH_CHOICE && 
                         maSelection.mnChoiceIndex == mnCurrentChoiceIndex);
        if (selected) {
            mbInSelectedBranch = true;
            mbSelectionMade = true;
        }
        if (meState == STATE_INITIAL) meState = STATE_CHOICE_SCAN;
        if (selected) meState = STATE_CHOICE_SELECTED;

        return this;  // KEY: return ourselves to handle Choice content
    }

    if (Element == XML_Fallback) {
        meCurrentWrapper = WR_FALLBACK;
        mnCurrentChoiceIndex = -1;
        mbInFallback = true;

        if (!mbSelectionMade) {
            maSelection.meResult = BRANCH_FALLBACK;
            maSelection.mnChoiceIndex = -1;
            mbInSelectedBranch = true;
            mbSelectionMade = true;
            meState = STATE_FALLBACK_SELECTED;
        } else {
            mbInSelectedBranch = false;
        }
        return this;  // KEY: return ourselves to handle Fallback content
    }

    // Ordinary element
    if (mbInSelectedBranch && mxDelegate.is())
        return mxDelegate->createFastChildContext(Element, Attribs);
    return nullptr;
}
```

#### `startFastElement` — Simplified
```cpp
void MceAlternateContext::startFastElement(sal_Int32 Element, ...) {
    processIgnorableAttribute(Attribs);
    processProcessContent(Attribs);

    if (Element == XML_Choice || Element == XML_Fallback || Element == XML_AlternateContent) {
        // Handled in createFastChildContext; nothing to do here
        return;
    }
    if (mbInSelectedBranch && mxDelegate.is())
        mxDelegate->startFastElement(Element, Attribs);
}
```

#### `endFastElement` — Symmetric
```cpp
void MceAlternateContext::endFastElement(sal_Int32 Element) {
    if (Element == XML_AlternateContent) {
        meState = STATE_DONE;
        mbInSelectedBranch = false;
        popNamespaces();
        return;
    }
    if (Element == XML_Choice) {
        if (meCurrentWrapper == WR_CHOICE && mnCurrentChoiceIndex == maSelection.mnChoiceIndex)
            mbInSelectedBranch = false;
        meCurrentWrapper = WR_NONE;
        mnCurrentChoiceIndex = -1;
        popNamespaces();
        return;
    }
    if (Element == XML_Fallback) {
        mbInSelectedBranch = false;
        mbInFallback = false;
        meCurrentWrapper = WR_NONE;
        mnCurrentChoiceIndex = -1;
        popNamespaces();
        return;
    }
    if (mbInSelectedBranch && mxDelegate.is())
        mxDelegate->endFastElement(Element);
}
```

#### Other Methods — Add `mbInSelectedBranch` Guard
- `startUnknownElement`: forward only if `mbInSelectedBranch`
- `endUnknownElement`: forward only if `mbInSelectedBranch`
- `createUnknownChildContext`: forward only if `mbInSelectedBranch`
- `characters`: forward only if `mbInSelectedBranch`

---

## 10. Open Questions & Unverified Assumptions

| # | Question | Assumption | Risk |
|---|----------|------------|------|
| 1 | Does returning `this` from `createFastChildContext` cause reentrancy issues? | Parser expects new context or delegate; returning same context is valid per UNO XFastContextHandler contract. | Low — standard SAX pattern |
| 2 | Will `mxDelegate->createFastChildContext` return a context that expects `mxDelegate` to stay on stack? | Delegate contexts are designed for normal parser stack; they receive balanced callbacks. | Medium — need to verify delegate doesn't cache parent context |
| 3 | Does `FragmentHandler::startFastElement`/`endFastElement` do anything besides namespace stack? | Only `pushNamespaces`/`popNamespaces` [fragmenthandler.cxx:122–136]. | Low |
| 4 | Does `OOXMLFastContextHandler` (Writer delegate) have state that breaks if not on stack? | It uses `ContextHandler2Helper` stack internally [contexthandler2.cxx]. Forwarded calls should work. | Medium — Writer path untested |
| 5 | Nested AlternateContent delegate = parent's `mxDelegate` (not parent). Is this correct? | Yes — nested content should go to same ultimate delegate (FragmentHandler/DocumentHandler). | Low |
| 6 | Does `processIgnorableAttribute`/`processProcessContent` need to run on Choice/Fallback? | Yes — they can appear on any element per MCE spec. Current code runs them in `startFastElement` for all elements. | Low |
| 7 | What about `ignorableWhitespace` and `processingInstruction`? | Not currently handled in MceAlternateContext. Should forward if `mbInSelectedBranch`. | Low — add guards |
| 8 | Does `mnNextChoiceIndex` increment correctly for multiple Choices? | Yes — `implEvaluateChoice` increments it for every Choice evaluated [line 348, 352]. | Low |

---

## 11. Source Reference Index

| Component | File | Key Lines |
|-----------|------|-----------|
| Fast parser core | `main/sax/source/fastparser/fastparser.cxx` | 800–865 |
| FragmentHandler MCE entry | `main/oox/source/core/fragmenthandler.cxx` | 144–162 |
| FragmentHandler2 MCE chain | `main/oox/source/core/fragmenthandler2.cxx` | 62–73 |
| Writer MCE entry | `main/writerfilter/source/ooxml/OOXMLFastDocumentHandler.cxx` | 103–133 |
| MceAlternateContext impl | `main/oox/source/core/mcealternatecontext.cxx` | 1–593 |
| MceAlternateContext header | `main/oox/inc/oox/core/mcealternatecontext.hxx` | 1–185 |
| ContextHandler2 base | `main/oox/source/core/contexthandler2.cxx` | 89–123 |
| Namespace stack ops | `main/oox/source/core/fragmenthandler.cxx` | 50–79 |

---

## 12. Summary

**Root Cause**: Current `MceAlternateContext` returns `null` for `Choice`/`Fallback` in `createFastChildContext`, so parser never calls `startFastElement` on it → `implEvaluateChoice` never runs → no branch selected → all content suppressed or leaked.

**Fix**: Return `this` for `Choice`/`Fallback`; move selection logic into `createFastChildContext`; use `mbSelectionMade` gate; forward to delegate only when `mbInSelectedBranch=true`.

**Scope**: 2 files (`mcealternatecontext.hxx`, `mcealternatecontext.cxx`), ~150 lines changed. No changes to `FragmentHandler`, `MceProcessor`, delegates, or nested context creation protocol beyond inheriting forwarding state.

**Verification**: Fixture traces R02, R05, R08, R09, R10, R11 all produce expected delegate callbacks with this design.