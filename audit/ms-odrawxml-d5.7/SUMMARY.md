# D.5.7: Correct AlternateContent Branch Isolation - Summary

## Changes Made

### 1. State Machine Documentation
Created `/home/pedro/projects/aoo/audit/ms-odrawxml-d5.7/state-machine.md` documenting:
- Current state definitions (STATE_INITIAL, STATE_CHOICE_SCAN, STATE_CHOICE_SELECTED, STATE_FALLBACK_SELECTED, STATE_DONE)
- Current state transitions and their defects
- Corrected state machine design with proper per-branch tracking
- Key defects identified: unknown element forwarding, nested AlternateContent in unselected branches, ProcessContent overriding branch selection

### 2. Source Code Fixes

#### `main/oox/inc/oox/core/mcealternatecontext.hxx`
- Added `mnCurrentBranchIndex` field to track which Choice/Fallback branch is currently being processed
- Added `mbInFallback` field to track if inside Fallback element

#### `main/oox/source/core/mcealternatecontext.cxx`

**Fixed `startFastElement` (lines 66-133):**
- Track `mnCurrentBranchIndex` when entering Choice/Fallback
- Only set `mbInSelectedBranch = true` when actually inside the selected branch (Choice with matching index, or selected Fallback)
- Removed ProcessContent override for branch selection - ProcessContent only applies within selected branch for ignorable namespaces
- Elements in unselected branches are completely discarded

**Fixed `startUnknownElement` (lines 135-151):**
- Only forward unknown elements if `mbInSelectedBranch` is true
- Removed the bug where non-ignorable namespace elements in unselected branches were forwarded
- mc:Ignorable and mc:ProcessContent no longer override AlternateContent branch selection

**Fixed `endFastElement` (lines 153-185):**
- Properly reset `mbInSelectedBranch`, `mnCurrentBranchIndex`, `mbInFallback` when leaving Choice/Fallback/AlternateContent
- Only forward end events if inside selected branch

**Fixed `endUnknownElement` (lines 187-194):**
- Only forward if inside selected branch

**Fixed `createFastChildContext` (lines 198-243):**
- **Critical fix**: Return null context for nested AlternateContent when NOT in selected branch
- This prevents nested AlternateContent in unselected branches from independently selecting and forwarding content
- Removed ProcessContent override for child context creation

**Fixed `createUnknownChildContext` (lines 247-263):**
- Only forward if inside selected branch
- Removed Ignorable/ProcessContent overrides

**Fixed `implEvaluateChoice` (lines 306-354):**
- No longer sets `mbInSelectedBranch` prematurely
- Only records the selection (index and state)
- Actual branch entry tracking happens in `startFastElement`

**Fixed Constructor:**
- Initialize new fields `mnCurrentBranchIndex = -1`, `mbInFallback = false`

### 3. Regression Test Fixtures (11 tests)

Created in `/home/pedro/projects/aoo/audit/ms-odrawxml-d5.7/fixtures/`:

| Test | Description | Expected Behavior |
|------|-------------|-------------------|
| R01 | Eligible Choice, then Fallback | Only Choice content appears |
| R02 | Ineligible Choice, then eligible Choice | Only 2nd Choice content appears |
| R03 | No eligible Choice, then Fallback | Only Fallback content appears |
| R04 | No eligible Choice, no Fallback | No content from AlternateContent |
| R05 | Multiple eligible Choices | First eligible Choice wins |
| R06 | Unknown non-ignorable in unselected branch | Suppressed (not forwarded) |
| R07 | Nested AlternateContent in unselected Choice | Entirely suppressed |
| R08 | Nested AlternateContent in selected Choice | Processed normally (nested Choice selected) |
| R09 | Nested AlternateContent in Fallback | Processed when Fallback selected |
| R10 | Empty Choice content | No output, continues after |
| R11 | Characters/whitespace at boundaries | Only in selected branch |

### 4. Test Runner
Created `/home/pedro/projects/aoo/audit/ms-odrawxml-d5.7/run_tests.sh` to automate verification.

## Key Corrections

1. **Branch Selection vs Branch Entry**: Separated the decision of which branch is selected from the tracking of which branch we're currently inside. The `mbInSelectedBranch` flag is only true when actually inside the selected branch element.

2. **Complete Suppression**: Unselected branches (Choice or Fallback) now have ALL content suppressed - elements, unknown elements, characters, nested AlternateContent, everything.

3. **Nested AlternateContent Isolation**: A nested AlternateContent in an unselected branch returns a null context, preventing it from independently evaluating its own Choice/Fallback and leaking content.

4. **ProcessContent Scope**: `mc:ProcessContent` is now correctly scoped to only apply within the selected branch for elements in ignorable namespaces. It no longer overrides AlternateContent branch selection.

5. **End Event Balance**: End events are only forwarded if the corresponding start event was forwarded (i.e., we were in the selected branch).

## Build Status
Full build initiated in background (process `bgp_2304000dd00140STCbtQX24zN3`). The build will compile all modules including `oox` and `writerfilter`.

## Next Steps
1. Wait for build to complete
2. Run regression tests using `run_tests.sh` on Linux
3. Provide .docx fixtures to user for FreeBSD runtime testing (R01-R04, R14 priority)
4. Commit changes only after tests establish correct branch isolation

## Remaining Known Issues (Outside D.5.7 Scope)
- RC6b: `SlideFragmentHandler` missing base MCE interception (delegate chain change excluded)
- RC6: `PresentationFragmentHandler` missing `p:presentationPr` handling
- RC4/RC5: `w14`/`p14`/`x15` unsupported in `MceProcessor`
- RC7: Calc R15 delegate chain/token/namespace hypotheses