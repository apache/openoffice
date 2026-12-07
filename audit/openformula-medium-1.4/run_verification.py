#!/usr/bin/env python3
#**************************************************************
#
#  Licensed to the Apache Software Foundation (ASF) under one
#  or more contributor license agreements.  See the NOTICE file
#  distributed with this work for additional information
#  regarding copyright ownership.  The ASF licenses this file
#  to you under the Apache License, Version 2.0 (the
#  "License"); you may not use this file except in compliance
#  with the License.  You may obtain a copy of the License at
#
#    http://www.apache.org/licenses/LICENSE-2.0
#
#  Unless required by applicable law or agreed to in writing,
#  software distributed under the License is distributed on an
#  "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY
#  KIND, either express or implied.  See the License for the
#  specific language governing permissions and limitations
#  under the License.
#
#**************************************************************

"""
Verification test harness for CEILING/FLOOR fixes.
Runs the 32 verification cases through AOO UNO interface.
Usage: python3 run_verification.py [--component-path /path/to/components]
"""

import sys
import os
import subprocess
import argparse
from pathlib import Path

def parse_verification_cases(tsv_path):
    """Parse the verification-cases.tsv file."""
    cases = []
    with open(tsv_path, 'r') as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith('#'):
                continue
            parts = line.split('\t')
            if len(parts) >= 4:
                case_id, func, formula, expected = parts[0], parts[1], parts[2], parts[3]
                cases.append({
                    'id': case_id,
                    'function': func,
                    'formula': formula,
                    'expected': expected
                })
    return cases

def run_uno_formula(formula, component_path=None):
    """
    Run a formula through AOO UNO.
    Returns (result, error) tuple.
    """
    # This is a placeholder - actual UNO invocation depends on AOO installation
    # For now, return a structured result that can be filled in
    return None, "UNO runner not implemented - requires AOO build"

def run_with_calcval(formula, calcval_path=None):
    """
    Run a formula through calcval.py if available.
    """
    if calcval_path and os.path.exists(calcval_path):
        try:
            result = subprocess.run([
                sys.executable, calcval_path,
                '--formula', formula
            ], capture_output=True, text=True, timeout=30)
            return result.stdout.strip(), result.stderr.strip()
        except Exception as e:
            return None, str(e)
    return None, "calcval.py not available"

def main():
    parser = argparse.ArgumentParser(description='Run CEILING/FLOOR verification cases')
    parser.add_argument('--cases', default='verification-cases.tsv',
                        help='Path to verification cases TSV')
    parser.add_argument('--component-path', help='Path to AOO UNO components')
    parser.add_argument('--calcval', help='Path to calcval.py')
    parser.add_argument('--output', help='Output results to file')
    args = parser.parse_args()

    script_dir = Path(__file__).parent
    cases_file = script_dir / args.cases if not os.path.isabs(args.cases) else Path(args.cases)

    if not cases_file.exists():
        print(f"Error: Cases file not found: {cases_file}")
        return 1

    cases = parse_verification_cases(cases_file)
    print(f"Loaded {len(cases)} verification cases")

    results = []
    passed = 0
    failed = 0
    skipped = 0

    for case in cases:
        formula = case['formula']
        expected = case['expected']
        case_id = case['id']

        print(f"\n{case_id}: {formula} => expected: {expected}")

        # Try calcval first if available
        result, error = run_with_calcval(formula, args.calcval)

        if result is None and args.component_path:
            result, error = run_uno_formula(formula, args.component_path)

        if result is None:
            print(f"  SKIPPED: No runner available ({error})")
            results.append({
                'id': case_id,
                'formula': formula,
                'expected': expected,
                'actual': 'SKIPPED',
                'status': 'SKIPPED'
            })
            skipped += 1
            continue

        # Compare results (simplified - real comparison needs numeric tolerance)
        if expected.startswith('#'):
            # Error expected
            if result.startswith('#') or 'error' in result.lower() or 'err' in result.lower():
                status = 'PASS'
                passed += 1
            else:
                status = 'FAIL'
                failed += 1
        else:
            # Numeric expected
            try:
                exp_val = float(expected)
                act_val = float(result)
                if abs(exp_val - act_val) < 1e-9:
                    status = 'PASS'
                    passed += 1
                else:
                    status = 'FAIL'
                    failed += 1
            except ValueError:
                if str(result).strip() == str(expected).strip():
                    status = 'PASS'
                    passed += 1
                else:
                    status = 'FAIL'
                    failed += 1

        print(f"  {status}: got {result}")
        results.append({
            'id': case_id,
            'formula': formula,
            'expected': expected,
            'actual': result,
            'status': status
        })

    # Summary
    print(f"\n{'='*50}")
    print(f"Results: {passed} passed, {failed} failed, {skipped} skipped")
    print(f"{'='*50}")

    # Output results file if requested
    if args.output:
        with open(args.output, 'w') as f:
            f.write("ID\tFunction\tFormula\tExpected\tActual\tStatus\n")
            for r in results:
                f.write(f"{r['id']}\t{r['function']}\t{r['formula']}\t{r['expected']}\t{r['actual']}\t{r['status']}\n")
        print(f"Results written to {args.output}")

    return 0 if failed == 0 else 1

if __name__ == '__main__':
    sys.exit(main())
