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
Generate initial function inventory for Medium Group audit.
"""
import csv
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[2]

# Read Small Group functions
small_group_funcs = set()
with open(ROOT / "odf_docs" / "openformula-small-group-1.4.tsv", 'r') as f:
    reader = csv.reader(f, delimiter='\t')
    for row in reader:
        if row and row[0].startswith('SG-FN'):
            small_group_funcs.add(row[2])

print(f"Small Group functions: {len(small_group_funcs)}")

# Read full function inventory
funcs = []
with open(ROOT / "odf_docs" / "openformula-functions.tsv", 'r') as f:
    reader = csv.reader(f, delimiter='\t')
    header = next(reader)
    for row in reader:
        if row:
            funcs.append({
                'Function': row[0],
                'StandardName': row[1],
                'ODFVersion': row[2],
                'Opcode': row[3],
                'OpcodeValue': row[4],
                'SourceFile_Implementation': row[5],
                'SourceFile_CompilerMapping': row[6],
                'SourceFile_Resource': row[7],
                'Status': row[8],
                'Notes': row[9] if len(row) > 9 else ''
            })

print(f"Total functions: {len(funcs)}")

# Mark Small Group
for f in funcs:
    f['IsSmallGroup'] = f['Function'] in small_group_funcs

small_count = sum(1 for f in funcs if f['IsSmallGroup'])
print(f"Small Group in inventory: {small_count}")

# Write initial inventory with required columns
with open(ROOT / "audit" / "openformula-medium-1.4" / "function-inventory.tsv", 'w', newline='') as f:
    writer = csv.writer(f, delimiter='\t')
    writer.writerow([
        'function', 'odf_section', 'implementation_path', 'implementation_symbol',
        'parser_mapping', 'addin_registration', 'parameter_audit', 'conversion_audit',
        'error_audit', 'existing_tests', 'help', 'status', 'notes'
    ])

    for func in funcs:
        # Determine ODF section from notes or known mappings
        odf_section = ''
        notes = func['Notes']
        if '§' in notes:
            # Extract section reference
            import re
            match = re.search(r'§([\d.]+)', notes)
            if match:
                odf_section = match.group(1)

        # Determine group
        if func['IsSmallGroup']:
            group = 'Small'
        elif func['Function'] in ['SKEWP', 'MMULT', 'MDETERM', 'MINVERSE', 'TRANSPOSE', 'MUNIT', 'SUMPRODUCT',
                                   'LINEST', 'LOGEST', 'TREND', 'GROWTH', 'FREQUENCY', 'FORECAST',
                                   'SKEW', 'KURT', 'AVEDEV', 'STANDARDIZE', 'DEVSQ', 'TRIMMEAN',
                                   'MEDIAN', 'MODE', 'LARGE', 'SMALL', 'PERCENTILE', 'PERCENTRANK',
                                   'QUARTILE', 'RANK', 'CONFIDENCE', 'FTEST', 'TRIMMEAN',
                                   'CORREL', 'COVAR', 'PEARSON', 'RSQ', 'STEYX', 'SLOPE', 'INTERCEPT',
                                   'BETADIST', 'BETAINV', 'CHISQDIST', 'CHISQINV', 'NORMDIST', 'NORMINV',
                                   'TDIST', 'TINV', 'FDIST', 'FINV', 'FISHER', 'FISHERINV', 'GAMMADIST',
                                   'GAMMAINV', 'EXPONDIST', 'POISSON', 'WEIBULL', 'NEGBINOMDIST',
                                   'CRITBINOM', 'BINOMDIST', 'LOGNORMDIST', 'LOGINV', 'ZTEST', 'TTEST',
                                   'HYPGEOMDIST', 'GAMMA', 'GAMMALN', 'PHI', 'GAUSS', 'ERF', 'ERFC',
                                   'BESSELI', 'BESSELJ', 'BESSELK', 'BESSELY',
                                   'CEILING', 'FLOOR', 'MROUND', 'ROUND', 'ROUNDUP', 'ROUNDDOWN',
                                   'EVEN', 'ODD', 'INT', 'TRUNC', 'MOD', 'GCD', 'LCM', 'POWER', 'SQRT',
                                   'SUMX2MY2', 'SUMX2PY2', 'SUMXMY2', 'SUMSQ', 'SUM', 'PRODUCT',
                                   'MIN', 'MAX', 'AVERAGE', 'AVERAGEA', 'AVERAGEIF', 'AVERAGEIFS',
                                   'STDEV', 'STDEVA', 'STDEVP', 'STDEVPA', 'VAR', 'VARA', 'VARP', 'VARPA',
                                   'HARMEAN', 'GEOMEAN', 'SKEWP',
                                   'LOOKUP', 'VLOOKUP', 'HLOOKUP', 'MATCH', 'INDEX', 'OFFSET', 'INDIRECT',
                                   'AREAS', 'ROW', 'COLUMN', 'ROWS', 'COLUMNS', 'SHEET', 'SHEETS',
                                   'ADDRESS', 'CHOOSE', 'IF', 'IFNA', 'IFERROR',
                                   'TEXT', 'FIXED', 'DOLLAR', 'VALUE', 'NUMBERVALUE', 'CLEAN', 'TRIM',
                                   'PROPER', 'UPPER', 'LOWER', 'REPLACE', 'SUBSTITUTE', 'SEARCH', 'SEARCHB',
                                   'FIND', 'FINDB', 'LEFT', 'LEFTB', 'RIGHT', 'RIGHTB', 'MID', 'MIDB', 'LEN', 'LENB',
                                   'CONCATENATE', 'REPT', 'EXACT', 'CODE', 'CHAR', 'UNICHAR', 'UNICODE',
                                   'JIS', 'ASC', 'ARABIC', 'ROMAN', 'BASE', 'DECIMAL',
                                   'CONVERT', 'EUROCONVERT', 'BAHTTEXT',
                                   'DATE', 'TIME', 'NOW', 'TODAY', 'DATEVALUE', 'TIMEVALUE', 'DAY', 'MONTH', 'YEAR',
                                   'HOUR', 'MINUTE', 'SECOND', 'WEEKDAY', 'WEEKNUM', 'ISOWEEKNUM', 'EASTERSUNDAY',
                                   'DAYS', 'DAYS360', 'EDATE', 'EOMONTH', 'WORKDAY', 'NETWORKDAYS', 'YEARFRAC',
                                   'CELL', 'INFO', 'TYPE', 'ISBLANK', 'ISERR', 'ISERROR', 'ISEVEN', 'ISODD',
                                   'ISFORMULA', 'ISLOGICAL', 'ISNA', 'ISNONTEXT', 'ISNUMBER', 'ISREF', 'ISTEXT',
                                   'ERROR.TYPE', 'ERRORTYPE', 'N', 'NA', 'T',
                                   'BITAND', 'BITOR', 'BITXOR', 'BITLSHIFT', 'BITRSHIFT',
                                   'DEC2BIN', 'DEC2HEX', 'DEC2OCT', 'BIN2DEC', 'BIN2HEX', 'BIN2OCT',
                                   'HEX2BIN', 'HEX2DEC', 'HEX2OCT', 'OCT2BIN', 'OCT2DEC', 'OCT2HEX',
                                   'COMPLEX', 'IMABS', 'IMAGINARY', 'IMARGUMENT', 'IMCONJUGATE', 'IMCOS',
                                   'IMCOT', 'IMCSC', 'IMCSCH', 'IMDIV', 'IMEXP', 'IMLN', 'IMLOG10',
                                   'IMLOG2', 'IMPOWER', 'IMPRODUCT', 'IMREAL', 'IMSEC', 'IMSECH',
                                   'IMSIN', 'IMSINH', 'IMSQRT', 'IMSUB', 'IMSUM', 'IMTAN',
                                   'DELTA', 'GESTEP']:
            group = 'Medium'
        else:
            group = 'Large'

        status = 'IMPLEMENTED_UNREVIEWED'
        if func['IsSmallGroup']:
            status = 'IMPLEMENTED_UNREVIEWED'  # Small Group already audited but semantics unverified
        elif func['Status'] == 'MAPPING':
            status = 'IMPLEMENTED_UNREVIEWED'
        elif func['Status'] == 'FULL':
            status = 'IMPLEMENTED_UNREVIEWED'
        elif func['Status'] == 'IMPLEMENTED':
            status = 'IMPLEMENTED_UNREVIEWED'

        # Extract implementation path and symbol
        impl_path = func['SourceFile_Implementation']
        impl_symbol = ''
        if ':' in impl_path:
            parts = impl_path.split(':')
            impl_path = parts[0]
            impl_symbol = parts[1] if len(parts) > 1 else ''
        elif '(' in impl_path:
            parts = impl_path.split('(')
            impl_path = parts[0]
            impl_symbol = parts[1].rstrip(')')

        writer.writerow([
            func['Function'],
            odf_section,
            impl_path,
            impl_symbol,
            func['SourceFile_CompilerMapping'],
            '',  # addin_registration - to be filled
            '',  # parameter_audit - to be filled
            '',  # conversion_audit - to be filled
            '',  # error_audit - to be filled
            '',  # existing_tests - to be filled
            '',  # help - to be filled
            status,
            f"Group: {group}; {func['Notes']}"
        ])

print("Initial inventory written to function-inventory.tsv")
