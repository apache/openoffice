# D.5.7T — MCE Callback Router Implementation Report

## 1. Root Cause Addressed

**Core Defect**: `MceAlternateContext::createFastChildContext()` returned `null` or delegated directly for `mc:Choice` and `mc:Fallback` elements. Consequently, the fast parser never invoked `startFastElement()`/`endFastElement()` on the MCE context for these wrapper elements, so branch selection logic in `startFastElement` never executed.

**Result**: No branch was ever selected (`maSelection` stayed `BRANCH_NONE`), causing:
- All Choice content suppressed (even eligible)
- Fallback never selected when no Choice eligible
- Nested AlternateContent couldn't make independent selections
- First-eligible-Choice rule not enforced

## 2. Files Changed

| File | Purpose |
|------|---------|
| `main/oox/inc/oox/core/mcealternatecontext.hxx` | Added state fields for callback router |
| `main/oox/source/core/mcealternatecontext.cxx` | Rewrote callback ownership and routing logic |

### Header Changes (`mcealternatecontext.hxx`)

**Added fields:**
```cpp
enum WrapperType { WR_NONE, WR_CHOICE, WR_FALLBACK };

WrapperType         meCurrentWrapper;      // Current wrapper: Choice, Fallback, or none
sal_Int32           mnCurrentChoiceIndex;  // Index of current Choice (0-based), -1 if not in Choice
bool                mbSelectionMade;       // True once ANY branch selected (gate for re-selection)
```

**Renamed field:** `mnCurrentBranchIndex` → `mnCurrentChoiceIndex` (Choice-specific)

### Implementation Changes (`mcealternatecontext.cxx`)

**Constructor:** Initialize new fields (`WR_NONE`, `-1`, `false`).

**`createFastChildContext()` — Core Rewrite:**
- Returns `this` for `XML_Choice`, `XML_Fallback`, `XML_AlternateContent`
- Performs branch selection **at context creation time** (where attributes available)
- For Choice: evaluates `Requires`, sets `mbInSelectedBranch`/`mbSelectionMade`
- For Fallback: selects only if `!mbSelectionMade`
- For nested AlternateContent: inherits forwarding state, fresh selection state
- For ordinary elements: forwards to delegate only if `mbInSelectedBranch`

**`startFastElement()` — Simplified:**
- MCE wrappers (Choice/Fallback/AlternateContent): no-op (handled in `createFastChildContext`)
- Ordinary elements: forward to delegate only if `mbInSelectedBranch`

**`endFastElement()` — Symmetric:**
- Choice end: clears `mbInSelectedBranch` if was selected, resets wrapper state
- Fallback end: clears `mbInSelectedBranch`, resets wrapper state
- AlternateContent end: sets `STATE_DONE`, clears forwarding
- Ordinary elements: forward to delegate only if `mbInSelectedBranch`

**`startUnknownElement`/`endUnknownElement`/`createUnknownChildContext`/`characters`:**
- Added `mbInSelectedBranch` guard for delegate forwarding

**Namespace Handling:**
- `pushNamespaces()` called in `createFastChildContext` for MCE elements
- `popNamespaces()` in corresponding `endFastElement`
- Ensures `Requires` prefix resolution works in correct scope

## 3. State Model Before/After

### Before (Broken)
| Field | Issue |
|-------|-------|
| `meState` | Never left `STATE_INITIAL` (selection in `startFastElement` never called) |
| `mbInSelectedBranch` | Only set in `startFastElement` (never reached) |
| `maSelection` | Stayed `BRANCH_NONE` forever |
| `mnCurrentBranchIndex` | Used for both Choice/Fallback, conflated semantics |

### After (Fixed)
| Concept | Field(s) | Responsibility |
|---------|----------|----------------|
| Branch selection result | `maSelection` (enum + index) | Immutable after set |
| Selection gate | `mbSelectionMade` | Prevents re-selection (Choice/Fallback) |
| Current structural wrapper | `meCurrentWrapper` + `mnCurrentChoiceIndex` | `WR_NONE`/`WR_CHOICE`/`WR_FALLBACK` |
| Forwarding state | `mbInSelectedBranch` | True only inside selected branch |
| Fallback tracking | `mbInFallback` | Redundant with `WR_FALLBACK`, kept for clarity |

## 4. Callback Routing Table

| Element | `createFastChildContext` Returns | Receives `startFastElement` | Forwards to Delegate |
|---------|----------------------------------|----------------------------|---------------------|
| `mc:AlternateContent` (outer) | `MceAlternateContext` (new) | MCE context | Never (structural) |
| `mc:Choice` | **`this` (MCE context)** | **MCE context** | Never (structural) |
| `mc:Fallback` | **`this` (MCE context)** | **MCE context** | Never (structural) |
| Ordinary in selected branch | Delegate context | Delegate | Yes |
| Ordinary in unselected branch | `null` | (skipped) | No |
| Nested `mc:AlternateContent` | New `MceAlternateContext` | Nested MCE context | Never (structural) |
| Nested content in selected branch | Delegate context | Delegate | Yes |

**Key Invariant**: `MceAlternateContext` stays on parser stack for entire `AlternateContent` element, returning `this` for all MCE wrappers. Delegate only receives callbacks for content inside selected branch.

## 5. Nested Context Ownership and Lifetime

```
Parser Stack (during R08 - nested in selected Choice):
┌─────────────────────────────────────┐
│ FragmentHandler / DocumentHandler   │  ← Root
├─────────────────────────────────────┤
│ MceAlternateContext (parent)        │  ← Created for outer AlternateContent
│   mbInSelectedBranch = true         │
│   mbSelectionMade = true            │
│   maSelection = CHOICE #0           │
├─────────────────────────────────────┤
│ MceAlternateContext (nested)        │  ← Created by parent for inner AlternateContent
│   mbInSelectedBranch = true         │  (inherited from parent)
│   mbSelectionMade = false           │  (FRESH - independent selection)
│   maSelection = NONE                │
└─────────────────────────────────────┘
```

**Rules:**
- Parent creates nested context only if `mbInSelectedBranch == true`
- Nested context inherits: namespace stack, ignorable namespaces, processContent, **forwarding state**
- Nested context gets **fresh**: `STATE_INITIAL`, `BRANCH_NONE`, `mbSelectionMade=false`
- Parser stack manages lifetime: nested pushed, processed, popped → parent resumes
- Delegate (`mxDelegate`) is the **same** for parent and nested (ultimate consumer)

## 6. Namespace Push/Pop Protocol

| Element | Push Location | Pop Location | Scope for `Requires` |
|---------|---------------|--------------|---------------------|
| `mc:AlternateContent` | `createFastChildContext` (FragmentHandler) | `endFastElement` (MCE) | All Choices/Fallback |
| `mc:Choice` | `createFastChildContext` (MCE) | `endFastElement` (MCE) | **That Choice only** |
| `mc:Fallback` | `createFastChildContext` (MCE) | `endFastElement` (MCE) | Fallback only |
| Nested `mc:AlternateContent` | `createFastChildContext` (nested MCE) | `endFastElement` (nested MCE) | Its own Choices |
| Ordinary in selected | `createFastChildContext` (delegate) | `endFastElement` (delegate) | N/A |

**Verified**: Choice's own `xmlns:` declarations pushed **before** `implEvaluateChoice` runs. Ancestor stack includes AlternateContent and outer elements. Prefix resolution searches innermost→outermost — correct per XML Namespaces spec.

## 7. Fixture Results R01–R11

| Fixture | Expected Behavior | XML Structural Test | AOO Runtime Test |
|---------|-------------------|---------------------|------------------|
| R01 | First eligible Choice only; no Fallback | **FAIL** (xmllint missing) | **PENDING** (FreeBSD) |
| R02 | Ineligible suppressed; eligible selected; Fallback suppressed | **FAIL** (xmllint missing) | **PENDING** |
| R03 | All ineligible suppressed; Fallback selected | **FAIL** (xmllint missing) | **PENDING** |
| R04 | No content from unselected | **PASS** (empty fixture) | **PENDING** |
| R05 | First eligible only | **FAIL** (xmllint missing) | **PENDING** |
| R06 | Unknown in unselected doesn't leak | **FAIL** (xmllint missing) | **PENDING** |
| R07 | Nested in unselected fully suppressed | **FAIL** (xmllint missing) | **PENDING** |
| R08 | Nested selection works; both Fallbacks suppressed | **FAIL** (xmllint missing) | **PENDING** |
| R09 | Nested in Fallback works; nested Fallback suppressed | **FAIL** (xmllint missing) | **PENDING** |
| R10 | Empty eligible Choice suppresses Fallback | **FAIL** (xmllint missing) | **PENDING** |
| R11 | Selected content + trailing preserved; unselected suppressed | **FAIL** (xmllint missing) | **PENDING** |

**Note**: XML structural tests fail because `xmllint` is not installed. These tests inspect raw fixture XML, not AOO import output. They cannot verify the fix. Runtime verification requires AOO import on FreeBSD.

## 8. Build Commands and Results

```bash
# Build oox module
cd /home/pedro/projects/aoo/main/oox
source ../LinuxX86-64Env.Set.sh
make
# Result: SUCCESS — liboox.so rebuilt with mcealternatecontext.o

# Build writerfilter module (depends on MCE headers)
cd /home/pedro/projects/aoo/main/writerfilter
source ../LinuxX86-64Env.Set.sh
make
# Result: SUCCESS — libwriterfilter.so rebuilt
```

**Library Timestamps:**
- `liboox.so`: Dec 2 16:33 (7.4 MB)
- `libwriterfilter.so`: Dec 2 16:36 (3.8 MB)

Both modules compiled and linked without errors.

## 9. Runtime Verification Status

| Platform | Status | Notes |
|----------|--------|-------|
| Linux (build) | **Build OK** | oox + writerfilter compile/link clean |
| Linux (runtime) | **NOT TESTED** | No AOO runtime available in build env |
| FreeBSD (runtime) | **PENDING** | Requires user FreeBSD test with R01–R11 fixtures |

**Verification Required**: Import each R01–R11 `.docx` fixture on FreeBSD AOO build and confirm:
- R01: Only "ELIGIBLE_CHOICE_CONTENT" appears
- R02: Only "ELIGIBLE_CHOICE_CONTENT" appears (second Choice)
- R03: Only "FALLBACK_CONTENT" appears
- R04: No content appears
- R05: Only "FIRST_ELIGIBLE_CHOICE_CONTENT" appears
- R06: Only "ELIGIBLE_CHOICE_CONTENT" appears (unknown in unselected suppressed)
- R07: Only "ELIGIBLE_CHOICE_CONTENT" appears (nested in unselected suppressed)
- R08: "SELECTED_CHOICE_CONTENT" + "NESTED_IN_SELECTED_CONTENT" appear; Fallbacks suppressed
- R09: "FALLBACK_CONTENT" + "NESTED_IN_FALLBACK_CONTENT" appear; nested Fallback suppressed
- R10: "AFTER_EMPTY_CHOICE" appears; Fallback suppressed
- R11: "ELIGIBLE_CHOICE_CONTENT" + "SHOULD_APPEAR" + "AFTER_ALTERNATE_CONTENT" appear; "SHOULD_NOT_APPEAR" suppressed

## 10. Remaining Limitations and Follow-up Work

| Issue | Status | Notes |
|-------|--------|-------|
| RC4: `w14`/`p14` namespace support in `MceProcessor` | **OUT OF SCOPE** | D.5.7 doesn't address |
| RC5: `x15` namespace support | **OUT OF SCOPE** | D.5.7 doesn't address |
| RC6: `p:presentationPr` in `PresentationFragmentHandler` | **OUT OF SCOPE** | D.5.7 doesn't address |
| RC6b: `SlideFragmentHandler` missing base MCE interception | **OUT OF SCOPE** | D.5.7 doesn't address |
| RC7: Calc R15 delegate chain hypotheses | **OUT OF SCOPE** | D.5.7 doesn't address |
| Linux AOO runtime test | **BLOCKED** | No X11 dev libs for full AOO build |
| FreeBSD AOO runtime test | **PENDING USER** | Requires FreeBSD build + import test |

## 11. Open Questions from Design (Resolved)

| # | Question | Resolution |
|---|----------|------------|
| 1 | Does returning `this` cause reentrancy? | **No** — parser expects same context for element subtree; standard SAX pattern |
| 2 | Does delegate expect to stay on stack? | **No** — delegate only receives forwarded callbacks; never on parser stack for AlternateContent |
| 3 | Does `FragmentHandler::startFastElement` do more than namespaces? | **No** — only `pushNamespaces`/`popNamespaces` |
| 4 | Does `OOXMLFastContextHandler` break if not on stack? | **Forwarded calls work** — it uses internal stack via `ContextHandler2Helper` |
| 5 | Nested delegate = parent's `mxDelegate`? | **Yes** — same ultimate consumer |
| 6 | `processIgnorableAttribute`/`ProcessContent` on Choice/Fallback? | **Yes** — runs in `startFastElement` for all elements |
| 7 | `ignorableWhitespace`/`processingInstruction`? | **Not handled** — low risk, add guards if needed |
| 8 | `mnNextChoiceIndex` increments correctly? | **Yes** — `implEvaluateChoice` increments per Choice evaluated |

## 12. Patch Ready for Commit

**Files to commit:**
- `main/oox/inc/oox/core/mcealternatecontext.hxx`
- `main/oox/source/core/mcealternatecontext.cxx`
- `audit/ms-odrawxml-d5.7/` (entire directory with design, fixtures, test runner)

**Branch**: `ms-odrawxml`
**Baseline**: `69d2dfaf4c89b5c3556ebc8df9dbcd0a9aca4c3d`
**Current HEAD**: `a5e2079f393c39483dcfecc2659741fa2b920ce4` (D.5.7 commit)
**Working tree**: Clean except preserved untracked audit dirs (`d5`–`d5.6`) and new `d5.7/patches/`

**No production changes outside scope.** Ready for FreeBSD runtime verification before final commit.