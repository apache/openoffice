# MCE AlternateContent State Machine — D.5.7 Analysis

## Current State Definitions (from mcealternatecontext.hxx:103-110)

| State | Description |
|-------|-------------|
| `STATE_INITIAL` | Before any Choice/Fallback seen |
| `STATE_CHOICE_SCAN` | Scanning Choice branches |
| `STATE_CHOICE_SELECTED` | An eligible Choice was selected |
| `STATE_FALLBACK_SELECTED` | Fallback was selected |
| `STATE_DONE` | AlternateContent ended |

## Current State Transitions (from mcealternatecontext.cxx)

### AlternateContent Start (Constructor)
```
STATE_INITIAL
  mnNextChoiceIndex = 0
  mbHasFallback = false
  mbInSelectedBranch = false
  maSelection = {BRANCH_NONE, -1}
```

### First Eligible Choice (implEvaluateChoice, lines 328-338)
```
STATE_INITIAL or STATE_CHOICE_SCAN
  → if (maSelection.meResult == BRANCH_NONE && isChoiceEligible())
      maSelection = {BRANCH_CHOICE, mnNextChoiceIndex}
      meState = STATE_CHOICE_SELECTED
      mbInSelectedBranch = true
      ++mnNextChoiceIndex
  → else if (!isChoiceEligible())
      ++mnNextChoiceIndex
      meState = STATE_CHOICE_SCAN (implicit)
```

### Subsequent Choice Elements (implEvaluateChoice)
```
STATE_CHOICE_SCAN or STATE_CHOICE_SELECTED
  → if (maSelection.meResult == BRANCH_NONE && isChoiceEligible())
      // First eligible - same as above
  → else
      // Already selected or not eligible - just increment index
      ++mnNextChoiceIndex
```

### Fallback Selection (startFastElement, lines 86-99)
```
STATE_INITIAL or STATE_CHOICE_SCAN
  → mbHasFallback = true
  → if (meState == STATE_CHOICE_SCAN && maSelection.meResult == BRANCH_NONE)
      // No eligible Choice found
      maSelection = {BRANCH_FALLBACK, -1}
      meState = STATE_FALLBACK_SELECTED
      mbInSelectedBranch = true
  → else
      // Choice already selected - Fallback ignored
      (no state change)
```

### Choice/Fallback End (endFastElement, lines 163-168)
```
Element == XML_Choice or XML_Fallback
  → mbInSelectedBranch = false
  → popNamespaces()
```

### AlternateContent End (endFastElement, lines 156-162)
```
Element == XML_AlternateContent
  → meState = STATE_DONE
  → mbInSelectedBranch = false
  → popNamespaces()
```

### Nested AlternateContent (createFastChildContext, lines 191-210)
```
Creates new MceAlternateContext with:
  - Inherited namespace stack
  - Inherited ignorable namespaces
  - Inherited process content elements
  - Fresh state: STATE_INITIAL, mnNextChoiceIndex=0, mbHasFallback=false, mbInSelectedBranch=false
  - New Selection {BRANCH_NONE, -1}
```

## Critical Defects Identified

### Defect 1: Unknown Element Forwarding (Lines 128-152)
```cpp
void startUnknownElement(Namespace, Name, Attribs)
{
    if (mbInSelectedBranch && mxDelegate.is())
        forward to delegate;

    // BUG: Outside selected branch, forwards if namespace NOT ignorable
    if (isIgnorableNamespace(Namespace) && !isProcessContentElement(Namespace, Name))
        return; // Skip

    if (mxDelegate.is())
        forward to delegate;  // LEAKS content from unselected branch!
}
```
**Problem**: Elements from unselected branches with non-ignorable namespaces are forwarded to the delegate. This violates branch isolation.

### Defect 2: Nested AlternateContent in Unselected Branch (Lines 191-210)
```cpp
createFastChildContext(XML_AlternateContent, Attribs)
{
    // BUG: Creates nested context WITHOUT checking mbInSelectedBranch
    MceAlternateContext* pMceCtx = new MceAlternateContext(mxDelegate);
    pMceCtx->maNamespaceStack = maNamespaceStack;  // inherit
    pMceCtx->maIgnorableNamespaces = maIgnorableNamespaces;
    pMceCtx->maProcessContentElements = maProcessContentElements;
    // ... fresh state initialized
    return pMceCtx;  // Can independently select and forward!
}
```
**Problem**: A nested AlternateContent inside an unselected branch creates its own context that can independently evaluate Choice/Fallback and forward content to the delegate.

### Defect 3: ProcessContent Overrides Branch Selection (Lines 108-123, 212-226, 241-250)
```cpp
// In startFastElement, createFastChildContext, createUnknownChildContext:
if (isProcessContentElement(ns, name) && mxDelegate.is())
    forward/delegate;  // Ignores mbInSelectedBranch!
```
**Problem**: `mc:ProcessContent` is meant to allow processing of specific elements *within ignorable namespaces*, not to override AlternateContent branch selection.

### Defect 4: Missing State for "Inside Choice/Fallback but Not Selected"
The current `mbInSelectedBranch` flag doesn't distinguish between:
- Inside the selected branch (should forward)
- Inside an unselected Choice (should suppress)
- Inside an unselected Fallback (should suppress)
- Outside any branch (inside AlternateContent but before first Choice)

### Defect 5: End Element Balance
When a branch is not selected, its `startFastElement`/`startUnknownElement` are suppressed (good), but the corresponding `endFastElement`/`endUnknownElement` are also suppressed (lines 170-180). This is correct IF the delegate never saw the start. However, if a nested context was created (Defect 2), it may have forwarded starts and expects ends.

## Corrected State Machine Design

### Additional State Needed
```
STATE_IN_CHOICE       // Inside a Choice element (selected or not)
STATE_IN_FALLBACK     // Inside Fallback element (selected or not)
```

Or better: Track branch selection per-branch rather than global `mbInSelectedBranch`.

### Correct Branch Selection Logic
1. **AlternateContent starts**: `STATE_INITIAL`, no branch selected
2. **Each Choice**: Evaluate eligibility
   - If no branch selected yet AND eligible → select this Choice, enter `STATE_CHOICE_SELECTED`
   - If already selected OR not eligible → remain in scanning, suppress this Choice
3. **Fallback**: 
   - If no branch selected → select Fallback, enter `STATE_FALLBACK_SELECTED`
   - If already selected → suppress Fallback
4. **Inside selected branch**: Forward all events to delegate
5. **Inside unselected branch**: Suppress ALL events (including unknown elements, ProcessContent, nested AlternateContent)
6. **Nested AlternateContent**: Only create/forward if currently in selected branch; otherwise return null context

### Correct State Transitions

| Current State | Event | Condition | Next State | Action |
|---------------|-------|-----------|------------|--------|
| INITIAL | Choice | eligible | CHOICE_SELECTED | select branch, mbInSelectedBranch=true |
| INITIAL | Choice | not eligible | CHOICE_SCAN | suppress |
| CHOICE_SCAN | Choice | eligible (first) | CHOICE_SELECTED | select branch, mbInSelectedBranch=true |
| CHOICE_SCAN | Choice | not eligible | CHOICE_SCAN | suppress |
| CHOICE_SELECTED | Choice | any | CHOICE_SELECTED | suppress |
| CHOICE_SELECTED | Fallback | - | CHOICE_SELECTED | suppress |
| CHOICE_SCAN | Fallback | - | FALLBACK_SELECTED | select fallback, mbInSelectedBranch=true |
| INITIAL | Fallback | - | FALLBACK_SELECTED | select fallback, mbInSelectedBranch=true |
| FALLBACK_SELECTED | any | - | FALLBACK_SELECTED | suppress (no more branches) |
| *SELECTED | Choice/Fallback start | - | IN_BRANCH | mbInSelectedBranch=true, push ns |
| *SELECTED | Choice/Fallback end | - | *SELECTED | mbInSelectedBranch=false, pop ns |
| *SELECTED | AlternateContent end | - | DONE | mbInSelectedBranch=false, pop ns |
| *NOT_SELECTED | Choice/Fallback start | - | IN_BRANCH (unselected) | mbInSelectedBranch=false, push ns |
| *NOT_SELECTED | Choice/Fallback end | - | *NOT_SELECTED | pop ns |
| *NOT_SELECTED | AlternateContent end | - | DONE | pop ns |

### Key Correction: Per-Branch Tracking
Instead of single `mbInSelectedBranch`, track:
- `mbInSelectedBranch` = currently inside the selected branch (forward events)
- `mnSelectedChoiceIndex` = index of selected Choice (-1 for Fallback)
- `mnCurrentBranchIndex` = index of current Choice being processed (0-based)
- `mbInFallback` = currently inside Fallback element

Or simpler: The branch is "selected" if:
- We're inside a Choice element AND its index == mnSelectedChoiceIndex
- We're inside Fallback AND mnSelectedChoiceIndex == -1 (Fallback selected)
- Otherwise branch is unselected → suppress all events

## Files to Modify

1. `main/oox/inc/oox/core/mcealternatecontext.hxx` - Add state tracking fields
2. `main/oox/source/core/mcealternatecontext.cxx` - Fix all SAX callbacks

## Regression Test Matrix (D.5.7)

| Test ID | Description | Expected |
|---------|-------------|----------|
| R01 | Eligible Choice, then Fallback | Only Choice content |
| R02 | Ineligible Choice, then eligible Choice | Only 2nd Choice content |
| R03 | No eligible Choice, then Fallback | Only Fallback content |
| R04 | No eligible Choice, no Fallback | No content |
| R05 | Multiple eligible Choices | First eligible only |
| R06 | Unknown non-ignorable in unselected branch | Suppressed |
| R07 | Nested AlternateContent in unselected Choice | Suppressed entirely |
| R08 | Nested AlternateContent in selected Choice | Processed normally |
| R09 | Nested AlternateContent in Fallback | Processed if Fallback selected |
| R10 | Empty Choice content | No output |
| R11 | Characters/whitespace at boundaries | Only in selected branch |