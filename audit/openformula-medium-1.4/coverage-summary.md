<!--
 Licensed to the Apache Software Foundation (ASF) under one
 or more contributor license agreements.  See the NOTICE file
 distributed with this work for additional information
 regarding copyright ownership.  The ASF licenses this file
 to you under the Apache License, Version 2.0 (the
 "License"); you may not use this file except in compliance
 with the License.  You may obtain a copy of the License at

   http://www.apache.org/licenses/LICENSE-2.0

 Unless required by applicable law or agreed to in writing,
 software distributed under the License is distributed on an
 "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY
 KIND, either express or implied.  See the License for the
 specific language governing permissions and limitations
 under the License.
-->

# Medium Group Semantic Audit — Coverage Summary

## Function Family Coverage

Based on `openformula-functions.tsv` (326 functions) and Small Group audit (110 functions), the Medium Group adds **162 functions** for a total of **272 functions**.

### By Category (from openformula-functions.tsv)

| Category | Small Group | Medium Group (Additional) | Total in Medium | Notes |
|---|---|---|---|---|
| **Mathematical** | 25 (ABS, ACOS, ASIN, ATAN, ATAN2, COS, DEGREES, EVEN, EXP, FACT, INT, LN, LOG, LOG10, MOD, ODD, PI, POWER, RADIANS, ROUND, SIGN, SIN, SQRT, TAN, TRUNC) | ~45 | ~70 | CEILING, FLOOR, MROUND, GCD, LCM, ROUNDUP, ROUNDDOWN, SUMPRODUCT, SUMSQ, SUMX2MY2, SUMX2PY2, SUMXMY2, SERIESSUM, SQRTPI, QUOTIENT, MULTINOMIAL, RAND, RANDBETWEEN, ROMAN, ARABIC, BASE, DECIMAL, COMBIN, COMBINA, PERMUT, PERMUTATIONA, FACTDOUBLE, GAMMA, GAMMALN, PHI, GAUSS, ERF, ERFC, BESSELI, BESSELJ, BESSELK, BESSELY, IMABS, IMAGINARY, IMARGUMENT, IMCONJUGATE, IMCOS, IMCOT, IMCSC, IMCSCH, IMDIV, IMEXP, IMLN, IMLOG10, IMLOG2, IMPOWER, IMPRODUCT, IMREAL, IMSEC, IMSECH, IMSIN, IMSINH, IMSQRT, IMSUB, IMSUM, IMTAN, COMPLEX, DELTA, GESTEP |
| **Statistical** | 13 (AVERAGE, AVERAGEIF, COUNT, COUNTA, COUNTBLANK, COUNTIF, MAX, MIN, STDEV, STDEVP, VAR, VARP, MEDIAN) | ~35 | ~48 | AVEDEV, STDEVA, STDEVPA, VARA, VARPA, AVERAGEA, AVERAGEIFS, COUNTIFS, MAXA, MINA, GEOMEAN, HARMEAN, TRIMMEAN, SKEW, SKEWP, KURT, MODE, LARGE, SMALL, PERCENTILE, PERCENTRANK, QUARTILE, RANK, FREQUENCY, CONFIDENCE, FTEST, CORREL, COVAR, PEARSON, RSQ, STEYX, SLOPE, INTERCEPT, FORECAST, GROWTH, LINEST, LOGEST, TREND, ZTEST, TTEST, CHISQDIST, CHISQINV, BETADIST, BETAINV, NORMDIST, NORMINV, LOGNORMDIST, LOGINV, EXPONDIST, POISSON, WEIBULL, NEGBINOMDIST, CRITBINOM, BINOMDIST, TDIST, TINV, FDIST, FINV, FISHER, FISHERINV, GAMMADIST, GAMMAINV, HYPGEOMDIST, PROB, B, ZTEST |
| **Financial** | 12 (FV, NPER, NPV, IRR, PMT, PV, RATE, SLN, SYD, DDB, DB, VDB) | ~45 | ~57 | MIRR, ISPMT, IPMT, PPMT, CUMIPMT, CUMPRINC, EFFECT, NOMINAL, PDURATION, RRI, XIRR, XNPV, YIELD, YIELDDISC, YIELDMAT, PRICE, PRICEDISC, PRICEMAT, ODDFPRICE, ODDFYIELD, ODDLPRICE, ODDLYIELD, ACCRINT, ACCRINTM, AMORLINC, COUPDAYBS, COUPDAYS, COUPDAYSNC, COUPNCD, COUPNUM, COUPPCD, DISC, DURATION, MDURATION, INTRATE, RECEIVED, TBILLEQ, TBILLPRICE, TBILLYIELD, FVSCHEDULE, EUROCONVERT, DOLLARDE, DOLLARFR |
| **Date/Time** | 7 (DATE, DAY, HOUR, MINUTE, MONTH, SECOND, TIME, TODAY, NOW, YEAR, WEEKDAY) | ~15 | ~22 | DATEVALUE, TIMEVALUE, DAYS, DAYS360, EDATE, EOMONTH, WORKDAY, NETWORKDAYS, YEARFRAC, ISOWEEKNUM, WEEKNUM, EASTERSUNDAY, SECOND (rounding), HOUR, MINUTE |
| **Lookup/Reference** | 7 (CHOOSE, HLOOKUP, INDEX, MATCH, ROW, COLUMN, VLOOKUP) | ~15 | ~22 | LOOKUP, OFFSET, INDIRECT, ADDRESS, AREAS, ROWS, COLUMNS, SHEET, SHEETS, TRANSPOSE, MMULT, MDETERM, MINVERSE, MUNIT, RTD, HYPERLINK, FORMULA, CELL |
| **Text** | 13 (EXACT, FIND, LEFT, LEN, LOWER, MID, PROPER, REPLACE, REPT, RIGHT, SUBSTITUTE, TRIM, UPPER, VALUE, CLEAN, CODE, CHAR, CONCATENATE) | ~15 | ~28 | SEARCH, SEARCHB, FINDB, REPLACEB, LEFTB, RIGHTB, MIDB, LENB, TEXT, FIXED, DOLLAR, NUMBERVALUE, UNICHAR, UNICODE, JIS, ASC, BAHTTEXT, PHONETIC, T |
| **Logical** | 7 (AND, FALSE, IF, NOT, OR, TRUE, XOR) | ~3 | ~10 | IFNA, IFERROR, SWITCH, XOR (already in small), ISEVEN, ISODD, ISFORMULA |
| **Information** | 11 (ISBLANK, ISERR, ISERROR, ISLOGICAL, ISNA, ISNONTEXT, ISNUMBER, ISREF, ISTEXT, N, NA, TYPE, ERROR.TYPE, CELL, INFO) | ~5 | ~16 | ISFORMULA, ISEVEN, ISODD, ISOWEEKNUM (date), SHEET, SHEETS |
| **Database** | 13 (DAVERAGE, DCOUNT, DCOUNTA, DGET, DMAX, DMIN, DPRODUCT, DSTDEV, DSTDEVP, DSUM, DVAR, DVARP) | ~0 | ~13 | All in Small Group |
| **Engineering/Bitwise** | 0 | ~10 | ~10 | BITAND, BITOR, BITXOR, BITLSHIFT, BITRSHIFT, BIN2DEC, BIN2HEX, BIN2OCT, DEC2BIN, DEC2HEX, DEC2OCT, HEX2BIN, HEX2DEC, HEX2OCT, OCT2BIN, OCT2DEC, OCT2HEX, CONVERT, DELTA, GESTEP, ERF, ERFC, BESSEL*, COMPLEX, IM* |
| **Operators** | 14 (all) | 0 | 14 | + - * / ^ & = <> < > <= >= % ! : ~ |
| **Syntax/Basic Limits** | 11 (§5, §3.7) | Inline arrays `{ }` | +1 | Inline arrays required for Medium |

**Total Medium Group Functions: ~272** (110 Small + 162 Additional)

---

## Test Coverage

### Existing Test Corpus: `test/odf-validate/calcval-cases14.tsv`

| Function | Test Cases | Status |
|---|---|---|
| CEILING | 9 (`CEILING.*` rows) | Covered; run on 2026-12-07 on a Linux arm64 build |
| FLOOR | 6 (`FLOOR.*` rows) | Covered; run on 2026-12-07 on a Linux arm64 build |
| MROUND | 0 | **MISSING** |
| CONVERT | 30+ | Partial |
| SKEWP | 0 | **MISSING** |
| BITAND/BITOR/BITXOR/BITLSHIFT/BITRSHIFT | 3+ | Partial |
| IFNA/IFERROR | 10+ | Good |
| ISOWEEKNUM | 5+ | Good |
| NUMBERVALUE | 10+ | Good |
| FINDB/SEARCHB/REPLACEB | 14+ | Good |
| DATEDIF | 10+ | Good |
| FDIST/FINV | 5+ | Good |
| HYPGEOMDIST | 5+ | Good |
| ODDFPRICE/ODDFYIELD | 10+ | Good |
| RRI | 5+ | Good |
| ERROR.TYPE | 5+ | Good |
| Reference union (`~`) | 0 | **MISSING** |
| Inline arrays | 0 | **MISSING** |
| Criteria syntax (wildcards) | 0 | **MISSING** |

### Missing Boundary Cases (Per Function)

For each of the 162 additional Medium functions, at minimum need:

- Normal case (typical inputs)
- Edge case (zero, negative, boundary values)
- Error case (invalid args, wrong types, domain errors)
- Optional parameter omitted/empty
- Array/inline array input (where applicable)
- Cross-sheet/reference list input (where applicable)

---

## Missing Evidence

| Area | Missing Evidence |
|---|---|
| **CEILING/FLOOR** | Covered by the `CEILING.*` and `FLOOR.*` rows of `calcval-cases14.tsv` and `test/odf-validate/ceiling_rt.py`, run on 2026-12-07 on a Linux arm64 build |
| **MROUND** | Tie-breaking at halfway points (positive/negative), zero multiple, sign combinations |
| **Statistical distributions** | Tail behavior, inverse accuracy, large parameter handling, domain boundaries |
| **Financial** | Day-count conventions, odd periods, yield convergence, date boundaries |
| **Date/Time** | 1900/1904 date systems, leap years, date system boundaries, WORKDAY holidays |
| **Text** | Locale-sensitive behavior, RegExp vs wildcard in SEARCH, empty string handling |
| **Lookup** | Unsorted data behavior, approximate match, cross-sheet references |
| **Reference union** | All semantic cases (overlap, cross-sheet, nested, order, INDEX AreaNumber) |
| **Inline arrays** | Parsing, evaluation, row/col separators, nesting |
| **Criteria syntax** | Wildcards, RegExp, empty criteria, text vs numeric comparison |
| **Engineering** | Complex number domain, Bessel function accuracy, bitwise overflow |

---

## Inherited Small Group Deviations (Affecting Medium)

| Deviation | Small Group Finding | Medium Impact |
|---|---|---|
| **INDEX row-vector** | `INDEX(H1:L1;3)` returns 30 instead of Error (bRowArray shortcut) | Medium requires ODF 1.4 INDEX semantics |
| **COUNTA/COUNTBLANK empty-cell** | Formula cell returning `""` treated as blank by COUNTBLANK (impl-defined) | Affects statistical functions using these |
| **DATE pre-1583** | Returns #VALUE! before 1582-10-15 (impl-defined) | Affects financial date calculations |
| **CONVERT atm** | Fixed to 101325.1 Pa (was 1.0132510E+5) | Engineering unit conversions |
| **Basic Limits** | Formula length 1024+ chars, 30 params, 32767 strings, 7 nesting — runtime unverified | All Medium functions depend on these |
| **Criteria syntax** | Database function criteria — runtime unverified | Affects D* functions in Medium |

---

## Summary

| Metric | Count |
|---|---|
| Medium Group functions (total) | 272 |
| Additional Medium functions | 162 |
| Functions with existing semantic tests | ~25 |
| Functions missing semantic tests | ~137 |
| Confirmed ODF deviations (Phase 2) | 3 (CEILING, FLOOR, MROUND) |
| Inherited Small Group deviations | 6 |
| Implementation-defined behaviors | 15+ |
| Source support found, semantics unverified | 160+ |
