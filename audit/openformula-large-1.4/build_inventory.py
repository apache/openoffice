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
Build Large Group function inventory by reconciling:
1. Small Group functions (110) - from odf_docs/openformula-small-group-1.4.tsv
2. Medium Group additional (162) - from Medium audit report
3. Full function inventory (326) - from odf_docs/openformula-functions.tsv
4. ODF 1.4 §2.3.4 normative Large Group list (from task description)

Output: large-function-inventory.tsv with classification for each function.
"""

import csv
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[2]

# 1. Small Group functions (110)
small_group = set([
    'ABS', 'ACOS', 'AND', 'ASIN', 'ATAN', 'ATAN2', 'AVERAGE', 'AVERAGEIF',
    'CHOOSE', 'COLUMNS', 'COS', 'COUNT', 'COUNTA', 'COUNTBLANK', 'COUNTIF',
    'DATE', 'DAVERAGE', 'DAY', 'DCOUNT', 'DCOUNTA', 'DDB', 'DEGREES',
    'DGET', 'DMAX', 'DMIN', 'DPRODUCT', 'DSTDEV', 'DSTDEVP', 'DSUM',
    'DVAR', 'DVARP', 'EVEN', 'EXACT', 'EXP', 'FACT', 'FALSE', 'FIND',
    'FV', 'HLOOKUP', 'HOUR', 'IF', 'INDEX', 'INT', 'IRR', 'ISBLANK',
    'ISERR', 'ISERROR', 'ISLOGICAL', 'ISNA', 'ISNONTEXT', 'ISNUMBER',
    'ISTEXT', 'LEFT', 'LEN', 'LN', 'LOG', 'LOG10', 'LOWER', 'MATCH',
    'MAX', 'MID', 'MIN', 'MINUTE', 'MOD', 'MONTH', 'N', 'NA', 'NOT',
    'NOW', 'NPER', 'NPV', 'ODD', 'OR', 'PI', 'PMT', 'POWER', 'PRODUCT',
    'PROPER', 'PV', 'RADIANS', 'RATE', 'REPLACE', 'REPT', 'RIGHT', 'ROUND',
    'ROWS', 'SECOND', 'SIN', 'SLN', 'SQRT', 'STDEV', 'STDEVP', 'SUBSTITUTE',
    'SUM', 'SUMIF', 'SYD', 'T', 'TAN', 'TIME', 'TODAY', 'TRIM', 'TRUE',
    'TRUNC', 'UPPER', 'VALUE', 'VAR', 'VARP', 'VLOOKUP', 'WEEKDAY', 'YEAR'
])

# 2. Medium Group additional (162) - from Medium audit report
# These are the functions in the Medium Group but NOT in Small Group
medium_additional = set([
    # Math/Trig
    'ACOSH', 'ACOT', 'ACOTH', 'ASINH', 'ATANH', 'COTH', 'CSC', 'CSCH', 'SEC', 'SECH',
    'SINH', 'COSH', 'TANH', 'COT', 'GCD', 'LCM', 'ROUNDDOWN', 'ROUNDUP',
    'CEILING', 'FLOOR', 'MROUND', 'SIGN', 'QUOTIENT',
    'SUMPRODUCT', 'SUMSQ', 'SUMX2MY2', 'SUMX2PY2', 'SUMXMY2', 'SERIESSUM',
    'SQRTPI', 'MULTINOMIAL', 'RAND', 'RANDBETWEEN', 'ROMAN', 'ARABIC',
    'BASE', 'DECIMAL', 'COMBIN', 'COMBINA', 'PERMUT', 'PERMUTATIONA',
    'FACTDOUBLE', 'GAMMA', 'GAMMALN', 'PHI', 'GAUSS', 'ERF', 'ERFC',
    'BESSELI', 'BESSELJ', 'BESSELK', 'BESSELY',
    # Statistical
    'AVEDEV', 'STDEVA', 'STDEVPA', 'VARA', 'VARPA', 'AVERAGEA', 'AVERAGEIFS',
    'COUNTIFS', 'MAXA', 'MINA', 'GEOMEAN', 'HARMEAN', 'TRIMMEAN', 'SKEW',
    'SKEWP', 'KURT', 'MODE', 'LARGE', 'SMALL', 'PERCENTILE', 'PERCENTRANK',
    'QUARTILE', 'RANK', 'FREQUENCY', 'CONFIDENCE', 'FTEST',
    'CORREL', 'COVAR', 'PEARSON', 'RSQ', 'STEYX', 'SLOPE', 'INTERCEPT',
    'FORECAST', 'GROWTH', 'LINEST', 'LOGEST', 'TREND', 'ZTEST', 'TTEST',
    'CHISQDIST', 'CHISQINV', 'BETADIST', 'BETAINV', 'NORMDIST', 'NORMINV',
    'LOGNORMDIST', 'LOGINV', 'EXPONDIST', 'POISSON', 'WEIBULL',
    'NEGBINOMDIST', 'CRITBINOM', 'BINOMDIST', 'TDIST', 'TINV', 'FDIST',
    'FINV', 'FISHER', 'FISHERINV', 'GAMMADIST', 'GAMMAINV', 'HYPGEOMDIST',
    'PROB', 'B', 'ZTEST',
    # Financial
    'MIRR', 'ISPMT', 'IPMT', 'PPMT', 'CUMIPMT', 'CUMPRINC', 'EFFECT',
    'NOMINAL', 'PDURATION', 'RRI', 'XIRR', 'XNPV', 'YIELD', 'YIELDDISC',
    'YIELDMAT', 'PRICE', 'PRICEDISC', 'PRICEMAT', 'ODDFPRICE', 'ODDFYIELD',
    'ODDLPRICE', 'ODDLYIELD', 'ACCRINT', 'ACCRINTM', 'AMORLINC',
    'COUPDAYBS', 'COUPDAYS', 'COUPDAYSNC', 'COUPNCD', 'COUPNUM', 'COUPPCD',
    'DISC', 'DURATION', 'MDURATION', 'INTRATE', 'RECEIVED',
    'TBILLEQ', 'TBILLPRICE', 'TBILLYIELD', 'FVSCHEDULE', 'EUROCONVERT',
    'DOLLARDE', 'DOLLARFR',
    # Date/Time
    'DATEVALUE', 'TIMEVALUE', 'DAYS', 'DAYS360', 'EDATE', 'EOMONTH',
    'WORKDAY', 'NETWORKDAYS', 'YEARFRAC', 'ISOWEEKNUM', 'WEEKNUM',
    'EASTERSUNDAY',
    # Lookup/Reference
    'LOOKUP', 'OFFSET', 'INDIRECT', 'ADDRESS', 'AREAS',
    'SHEET', 'SHEETS', 'TRANSPOSE', 'MMULT', 'MDETERM', 'MINVERSE', 'MUNIT',
    'RTD', 'HYPERLINK', 'FORMULA', 'CELL',
    # Text
    'SEARCH', 'SEARCHB', 'FINDB', 'REPLACEB', 'LEFTB', 'RIGHTB', 'MIDB',
    'LENB', 'TEXT', 'FIXED', 'DOLLAR', 'NUMBERVALUE', 'UNICHAR', 'UNICODE',
    'JIS', 'ASC', 'BAHTTEXT', 'PHONETIC',
    # Logical
    'IFNA', 'IFERROR', 'SWITCH', 'XOR', 'ISEVEN', 'ISODD', 'ISFORMULA',
    # Information
    'ERROR.TYPE', 'ISREF', 'SHEET', 'SHEETS', 'TYPE',
    # Engineering
    'BITAND', 'BITOR', 'BITXOR', 'BITLSHIFT', 'BITRSHIFT',
    'DEC2BIN', 'DEC2HEX', 'DEC2OCT', 'BIN2DEC', 'BIN2HEX', 'BIN2OCT',
    'HEX2BIN', 'HEX2DEC', 'HEX2OCT', 'OCT2BIN', 'OCT2DEC', 'OCT2HEX',
    'CONVERT', 'DELTA', 'GESTEP', 'ERF', 'ERFC',
    'COMPLEX', 'IMABS', 'IMAGINARY', 'IMARGUMENT', 'IMCONJUGATE', 'IMCOS',
    'IMCOT', 'IMCSC', 'IMCSCH', 'IMDIV', 'IMEXP', 'IMLN', 'IMLOG10',
    'IMLOG2', 'IMPOWER', 'IMPRODUCT', 'IMREAL', 'IMSEC', 'IMSECH',
    'IMSIN', 'IMSINH', 'IMSQRT', 'IMSUB', 'IMSUM', 'IMTAN',
])

# Verify no overlap
assert small_group.isdisjoint(medium_additional), "Overlap between Small and Medium!"

# All Medium functions = Small + Medium additional
medium_group = small_group.union(medium_additional)

# 3. Full function inventory
all_functions = []
with open(ROOT / "odf_docs" / "openformula-functions.tsv", 'r') as f:
    reader = csv.reader(f, delimiter='\t')
    header = next(reader)
    for row in reader:
        if row:
            all_functions.append(row[0])

# 4. Large Group only = All - Medium
large_only = set(all_functions) - medium_group

# Remove operators, constants, and special tokens
operators_and_special = {
    '!', '#NAME!', '%', '&', '(', ')', '*', '+', '-', '/', ':', ';',
    '<', '<=', '<>', '=', '>', '>=', '^', '{', '|', '}', '~',
    'AND', 'OR', 'NOT', 'XOR', 'NA', 'TRUE', 'FALSE', 'PI', 'NEG',
    'CURRENT', 'Function', 'ZellError'
}

# Also remove legacy aliases that aren't separate functions
legacy_aliases = {
    'LEGACY.CHIDIST', 'LEGACY.CHIINV', 'LEGACY.CHITEST',
    'LEGACY.FDIST', 'LEGACY.FINV', 'LEGACY.NORMSDIST', 'LEGACY.NORMSINV',
    'COM.MICROSOFT.BAHTTEXT', 'ORG.OPENOFFICE.ERRORTYPE', 'ORG.OPENOFFICE.STYLE',
    'MVALUE'
}

large_only = large_only - operators_and_special - legacy_aliases

# Now classify each function
func_info = {}
with open(ROOT / "odf_docs" / "openformula-functions.tsv", 'r') as f:
    reader = csv.reader(f, delimiter='\t')
    header = next(reader)
    for row in reader:
        if row and row[0] not in operators_and_special and row[0] not in legacy_aliases:
            func_info[row[0]] = {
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

    for func_name in sorted(func_info.keys()):
        info = func_info[func_name]

        if func_name in small_group:
            group = 'Small'
        elif func_name in medium_additional:
            group = 'Medium'
        elif func_name in large_only:
            group = 'Large-only'
        else:
            group = 'Unknown'

        # Extract ODF section from notes
        odf_section = ''
        notes = info['Notes']
        if '§' in notes:
            import re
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

        writer.writerow([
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

print(f"Total functions: {len(func_info)}")
print(f"Small Group: {len(small_group)}")
print(f"Medium Additional: {len(medium_additional)}")
print(f"Medium Total: {len(medium_group)}")
print(f"Large-only: {len(large_only)}")
print(f"Large-only functions: {sorted(large_only)}")
