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
Build Large Group function inventory using the Medium audit's function-inventory.tsv
as the authoritative source for group classifications.
"""

import csv
import re
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[2]

# Read Medium audit's function inventory
func_groups = {}
with open(ROOT / "audit" / "openformula-medium-1.4" / "function-inventory.tsv", 'r') as f:
    reader = csv.reader(f, delimiter='\t')
    header = next(reader)
    for row in reader:
        if len(row) >= 13:
            func_name = row[0]
            notes = row[12] if len(row) > 12 else ''
            # Extract group from notes
            group = 'Unknown'
            if 'Group: Small' in notes:
                group = 'Small'
            elif 'Group: Medium' in notes:
                group = 'Medium'
            elif 'Group: Large' in notes:
                group = 'Large'
            func_groups[func_name] = group

print(f"Total functions with group info: {len(func_groups)}")

# Count by group
from collections import Counter
group_counts = Counter(func_groups.values())
for g, c in group_counts.items():
    print(f"  {g}: {c}")

# Read full function inventory for source details
all_funcs = {}
with open(ROOT / "odf_docs" / "openformula-functions.tsv", 'r') as f:
    reader = csv.reader(f, delimiter='\t')
    header = next(reader)
    for row in reader:
        if row and row[0] not in ['!', '#NAME!', '%', '&', '(', ')', '*', '+', '-', '/', ':', ';',
                                   '<', '<=', '<>', '=', '>', '>=', '^', '{', '|', '}', '~',
                                   'AND', 'OR', 'NOT', 'XOR', 'NA', 'TRUE', 'FALSE', 'PI', 'NEG',
                                   'CURRENT', 'Function', 'ZellError',
                                   'LEGACY.CHIDIST', 'LEGACY.CHIINV', 'LEGACY.CHITEST',
                                   'LEGACY.FDIST', 'LEGACY.FINV', 'LEGACY.NORMSDIST', 'LEGACY.NORMSINV',
                                   'COM.MICROSOFT.BAHTTEXT', 'ORG.OPENOFFICE.ERRORTYPE', 'ORG.OPENOFFICE.STYLE',
                                   'MVALUE']:
            all_funcs[row[0]] = {
                'Function': row[0],
                'StandardName': row[1],
                'ODFVersion': row[2],
                'Opcode': row[3],
                'OpcodeValue': row[4],
                'ImplPath': row[5],
                'CompilerMapping': row[6],
                'Resource': row[7],
                'Status': row[8],
                'Notes': row[9] if len(row) > 9 else ''
            }

# Merge: use group from Medium audit, fallback to Large for unknown
output_rows = []
for func_name in sorted(all_funcs.keys()):
    info = all_funcs[func_name]
    group = func_groups.get(func_name, 'Large')  # Default to Large if not in Medium audit

    # Extract ODF section from notes
    odf_section = ''
    notes = info['Notes']
    if '§' in notes:
        match = re.search(r'§([\d.]+)', notes)
        if match:
            odf_section = match.group(1)

    # Parse implementation path and symbol
    impl_path = info['ImplPath']
    impl_symbol = ''
    if ':' in impl_path:
        parts = impl_path.split(':')
        impl_path = parts[0]
        impl_symbol = parts[1] if len(parts) > 1 else ''
    elif '(' in impl_path:
        parts = impl_path.split('(')
        impl_path = parts[0]
        impl_symbol = parts[1].rstrip(')')

    output_rows.append([
        info['Function'],
        group,
        odf_section,
        impl_path,
        impl_symbol,
        info['CompilerMapping'],
        '',  # addin_registration
        '',  # parameter_audit
        '',  # conversion_audit
        '',  # error_audit
        '',  # array_applicability
        '',  # complex_applicability
        '',  # existing_tests
        '',  # help
        'IMPLEMENTED_UNREVIEWED' if info['Status'] in ('FULL', 'IMPLEMENTED', 'MAPPING') else 'NOT_IMPLEMENTED',
        f"Group: {group}; {notes}"
    ])

# Write inventory
with open(ROOT / "audit" / "openformula-large-1.4" / "large-function-inventory.tsv", 'w', newline='') as f:
    writer = csv.writer(f, delimiter='\t')
    writer.writerow([
        'function', 'group', 'odf_section', 'implementation_path',
        'implementation_symbol', 'parser_mapping', 'addin_registration',
        'parameter_audit', 'conversion_audit', 'error_audit',
        'array_applicability', 'complex_applicability',
        'existing_tests', 'help', 'status', 'notes'
    ])
    writer.writerows(output_rows)

# Summary
groups = Counter(row[1] for row in output_rows)
print(f"\nTotal functions in inventory: {len(output_rows)}")
for g, c in groups.items():
    print(f"  {g}: {c}")

# List Large-only functions
large_only = [r[0] for r in output_rows if r[1] == 'Large']
print(f"\nLarge-only functions ({len(large_only)}):")
for f in large_only:
    print(f"  {f}")
