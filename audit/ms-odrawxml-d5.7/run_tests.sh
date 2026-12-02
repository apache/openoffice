#!/bin/bash
# D.5.7 Regression Test Runner
# Tests AlternateContent branch isolation

set -e

FIXTURES_DIR="/home/pedro/projects/aoo/audit/ms-odrawxml-d5.7/fixtures"
RESULTS_DIR="/home/pedro/projects/aoo/audit/ms-odrawxml-d5.7/results"

mkdir -p "$RESULTS_DIR"

# Function to extract text from docx using unzip and xmlstarlet
extract_text() {
    local docx="$1"
    local output="$2"
    unzip -p "$docx" word/document.xml 2>/dev/null | \
        xmllint --xpath '//w:t/text()' - 2>/dev/null | \
        sed 's/<[^>]*>//g' | tr -d '\n' > "$output"
}

# Function to run a test
run_test() {
    local test_name="$1"
    local expected_contains="$2"
    local expected_not_contains="$3"
    local docx="$FIXTURES_DIR/${test_name}.docx"
    local result_file="$RESULTS_DIR/${test_name}.txt"
    
    echo "Testing $test_name..."
    extract_text "$docx" "$result_file"
    
    local content=$(cat "$result_file")
    local pass=true
    
    if [ -n "$expected_contains" ]; then
        if [[ "$content" != *"$expected_contains"* ]]; then
            echo "  FAIL: Expected to contain '$expected_contains'"
            pass=false
        else
            echo "  PASS: Contains '$expected_contains'"
        fi
    fi
    
    if [ -n "$expected_not_contains" ]; then
        if [[ "$content" == *"$expected_not_contains"* ]]; then
            echo "  FAIL: Should not contain '$expected_not_contains'"
            pass=false
        else
            echo "  PASS: Does not contain '$expected_not_contains'"
        fi
    fi
    
    if [ "$pass" = true ]; then
        echo "  RESULT: PASS"
        echo "PASS" > "$RESULTS_DIR/${test_name}.result"
    else
        echo "  RESULT: FAIL"
        echo "FAIL" > "$RESULTS_DIR/${test_name}.result"
    fi
    
    echo "  Extracted text: $content"
    echo ""
}

echo "========================================"
echo "D.5.7 AlternateContent Branch Isolation Tests"
echo "========================================"
echo ""

# R01: Eligible Choice, then Fallback
run_test "R01_eligible_choice_then_fallback" "ELIGIBLE_CHOICE_CONTENT" "FALLBACK_CONTENT_SHOULD_NOT_APPEAR"

# R02: Ineligible Choice, then eligible Choice
run_test "R02_ineligible_then_eligible_choice" "ELIGIBLE_CHOICE_CONTENT" "INELIGIBLE_CHOICE_CONTENT_SHOULD_NOT_APPEAR"

# R03: No eligible Choice, then Fallback
run_test "R03_no_eligible_choice_then_fallback" "FALLBACK_CONTENT" "INELIGIBLE_CHOICE_CONTENT_SHOULD_NOT_APPEAR"

# R04: No eligible Choice, no Fallback
run_test "R04_no_eligible_choice_no_fallback" "" "INELIGIBLE_CHOICE_CONTENT_SHOULD_NOT_APPEAR"

# R05: Multiple eligible Choices - first wins
run_test "R05_multiple_eligible_choices" "FIRST_ELIGIBLE_CHOICE_CONTENT" "SECOND_ELIGIBLE_CHOICE_SHOULD_NOT_APPEAR"

# R06: Unknown non-ignorable in unselected branch
run_test "R06_unknown_non_ignorable_in_unselected" "ELIGIBLE_CHOICE_CONTENT" "UNKNOWN_CONTENT_SHOULD_NOT_APPEAR"

# R07: Nested AlternateContent in unselected Choice
run_test "R07_nested_in_unselected_choice" "ELIGIBLE_CHOICE_CONTENT" "NESTED_IN_UNSELECTED_SHOULD_NOT_APPEAR"

# R08: Nested AlternateContent in selected Choice
run_test "R08_nested_in_selected_choice" "SELECTED_CHOICE_CONTENT" "NESTED_FALLBACK_IN_SELECTED_SHOULD_NOT_APPEAR"
# Also verify nested content appears
run_test "R08_nested_in_selected_choice" "NESTED_IN_SELECTED_CONTENT" ""

# R09: Nested AlternateContent in Fallback (when Fallback selected)
run_test "R09_nested_in_fallback" "FALLBACK_CONTENT" "NESTED_FALLBACK_IN_FALLBACK_SHOULD_NOT_APPEAR"
run_test "R09_nested_in_fallback" "NESTED_IN_FALLBACK_CONTENT" ""

# R10: Empty Choice content
run_test "R10_empty_choice_content" "AFTER_EMPTY_CHOICE" "FALLBACK_SHOULD_NOT_APPEAR"

# R11: Characters and whitespace around branch boundaries
run_test "R11_characters_whitespace_boundaries" "ELIGIBLE_CHOICE_CONTENT" "SHOULD_NOT_APPEAR"
run_test "R11_characters_whitespace_boundaries" "SHOULD_APPEAR" ""
run_test "R11_characters_whitespace_boundaries" "AFTER_ALTERNATE_CONTENT" ""

echo "========================================"
echo "Test Summary"
echo "========================================"
for result in "$RESULTS_DIR"/*.result; do
    if [ -f "$result" ]; then
        test_name=$(basename "$result" .result)
        status=$(cat "$result")
        echo "$test_name: $status"
    fi
done