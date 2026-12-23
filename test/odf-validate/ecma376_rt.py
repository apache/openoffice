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

# usage: runpy.sh ecma376_rt.py <port> <outdir>
# NETWORKDAYS.INTL, WORKDAY.INTL, ECMA.CEILING, ISO.CEILING and USDOLLAR saved to ODS and to xls
# and reloaded, and imported from xlsx. The xlsx file uses the names with and without _xlfn.
import sys, os, zipfile
import uno
from unohelp import connect, desktop, load, pv

port, outdir = int(sys.argv[1]), os.path.abspath(sys.argv[2])
os.makedirs(outdir, exist_ok=True)
# D1:D3 hold two holidays and an empty cell, F2:F3 a holiday as text and an empty text, E1 the weekend code 7, E2 the same weekend as text
CASES = [
    ("=NETWORKDAYS.INTL(38718;38748)", 22),
    ("=NETWORKDAYS.INTL(38748;38718)", -22),
    ("=NETWORKDAYS.INTL(38718;38749;7;D1:D3)", 22),
    ("=NETWORKDAYS.INTL(38718;38749;E1;D1:D3)", 22),
    ("=NETWORKDAYS.INTL(38718;38749;E2;D1:D3)", 22),
    ("=NETWORKDAYS.INTL(38718;38749;;D1)", 22),
    ('=NETWORKDAYS.INTL(38718;38749;"0000011";D1:D3)', 21),
    ("=SUMPRODUCT(NETWORKDAYS.INTL(38718;38749;1;D1:D3))", 21),
    ("=NETWORKDAYS.INTL(38718;38749;1;F2:F3)", 22),
    ("=WORKDAY.INTL(38718;20;1;F2:F3)", 38747),
    ("=WORKDAY.INTL(38718;20;1;D1:D3)", 38748),
    ("=WORKDAY.INTL(38718;20;E2;D1:D3)", 38748),
    ("=ECMA.CEILING(-4.3;-2)", -6),
    ("=ISO.CEILING(-4.3)", -4),
    ("=ISO.CEILING(-4.3;2)", -4),
    ("=USDOLLAR(5)", "$5.00"),
    ("=USDOLLAR(-1234.567;4)", "($1,234.5670)"),
    ("=DOLLAR(5)", None),
]
# the names that the ODS must contain, ODF 1.3 Part 2 wants a prefix for functions it does not define
ODF_NAMES = ["COM.MICROSOFT." + n for n in
             ("NETWORKDAYS.INTL", "WORKDAY.INTL", "ECMA.CEILING", "ISO.CEILING", "USDOLLAR")]
# (formula in the xlsx file, formula after import, value)
XLSX = [
    ("NETWORKDAYS.INTL(38718,38749,7,{38719,38733})", "=NETWORKDAYS.INTL(38718;38749;7;{38719;38733})", 22),
    ("_xlfn.NETWORKDAYS.INTL(38718,38748)", "=NETWORKDAYS.INTL(38718;38748)", 22),
    ("NETWORKDAYS.INTL(38718,38749,,38719)", "=NETWORKDAYS.INTL(38718;38749;;38719)", 22),
    ("WORKDAY.INTL(38718,10)", "=WORKDAY.INTL(38718;10)", 38730),
    ("_xlfn.WORKDAY.INTL(38718,10)", "=WORKDAY.INTL(38718;10)", 38730),
    ("ECMA.CEILING(-4.3,2)", "=ECMA.CEILING(-4.3;2)", -4),
    ("_xlfn.ECMA.CEILING(-4.3,2)", "=ECMA.CEILING(-4.3;2)", -4),
    ("ISO.CEILING(-4.3,-2)", "=ISO.CEILING(-4.3;-2)", -4),
    ("_xlfn.ISO.CEILING(-4.3)", "=ISO.CEILING(-4.3)", -4),
    ("ISO.CEILING(4.3,)", "=ISO.CEILING(4.3)", 5),
    ("USDOLLAR(1234.5)", "=USDOLLAR(1234.5)", "$1,234.50"),
    ("DOLLAR(1234.5)", "=DOLLAR(1234.5)", None),
]

total = fails = 0


def check(what, ok, detail=""):
    global total, fails
    total += 1
    if not ok:
        fails += 1
        print("MISMATCH %s %s" % (what, detail))


def check_cell(what, c, want_f, want_v):
    check(what + " formula", c.getFormula() == want_f, "expected %s got %s" % (want_f, c.getFormula()))
    got = c.getString() if isinstance(want_v, str) else c.getValue()
    check(what + " value", c.getError() == 0 and want_v in (None, got),
          "expected %s got %s err %d" % (want_v, got, c.getError()))


def check_sheet(doc, tag):
    sh = doc.getSheets().getByIndex(0)
    for i, (f, val) in enumerate(CASES):
        check_cell("%s %s" % (tag, f), sh.getCellByPosition(1, i), f, val)


def write_xlsx(path):
    main = "http://schemas.openxmlformats.org/spreadsheetml/2006/main"
    rel = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
    pkg = "http://schemas.openxmlformats.org/package/2006/"
    ct = "application/vnd.openxmlformats-officedocument.spreadsheetml."
    rows = "".join('<row r="%d"><c r="A%d"><f>%s</f></c></row>' % (n, n, f)
                   for n, (f, _, _) in enumerate(XLSX, 1))
    parts = {
        "[Content_Types].xml": '<Types xmlns="%scontent-types">'
            '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
            '<Override PartName="/xl/workbook.xml" ContentType="%ssheet.main+xml"/>'
            '<Override PartName="/xl/worksheets/sheet1.xml" ContentType="%sworksheet+xml"/></Types>' % (pkg, ct, ct),
        "_rels/.rels": '<Relationships xmlns="%srelationships">'
            '<Relationship Id="rId1" Type="%s/officeDocument" Target="xl/workbook.xml"/></Relationships>' % (pkg, rel),
        "xl/workbook.xml": '<workbook xmlns="%s" xmlns:r="%s">'
            '<sheets><sheet name="S" sheetId="1" r:id="rId1"/></sheets></workbook>' % (main, rel),
        "xl/_rels/workbook.xml.rels": '<Relationships xmlns="%srelationships">'
            '<Relationship Id="rId1" Type="%s/worksheet" Target="worksheets/sheet1.xml"/></Relationships>' % (pkg, rel),
        "xl/worksheets/sheet1.xml": '<worksheet xmlns="%s"><sheetData>%s</sheetData></worksheet>' % (main, rows),
    }
    with zipfile.ZipFile(path, "w") as z:
        for name, text in parts.items():
            z.writestr(name, text)


desk = desktop(connect(port))
doc = desk.loadComponentFromURL("private:factory/scalc", "_blank", 0, (pv("Hidden", True),))
sh = doc.getSheets().getByIndex(0)
sh.getCellRangeByName("D1").setValue(38719)
sh.getCellRangeByName("D2").setValue(38733)
sh.getCellRangeByName("E1").setValue(7)
sh.getCellRangeByName("E2").setString("0000110")
sh.getCellRangeByName("F2").setString("2006-01-02")
sh.getCellRangeByName("F3").setFormula('=""')
sh.getCellRangeByName("F4").setString("Holidays")
for i, (f, _) in enumerate(CASES):
    sh.getCellByPosition(1, i).setFormula(f)
doc.calculateAll()
check_sheet(doc, "new")
c = sh.getCellRangeByName("F1")
c.setFormula("=WORKDAY.INTL(38718;20;1;D1:D3)")
check("WORKDAY.INTL is shown as a date", c.getError() == 0 and c.getString() not in ("38748", ""), c.getString())
c.setFormula("=NETWORKDAYS.INTL(38718;38749;1;F2:F4)")
check("holiday text that is no date", c.getError() != 0, c.getString())
c.setFormula("=ISO.CEILING(-0.5)")
check("no negative zero", c.getString() == "0", c.getString())
c.setFormula("=ECMA.CEILING(-0.5;1)")
check("no negative zero", c.getString() == "0", c.getString())
arr = sh.getCellRangeByName("G1:G1")
arr.setArrayFormula("=NETWORKDAYS.INTL(38718;38749;1;D1:D3)")
check_cell("array formula", sh.getCellRangeByName("G1"), "{=NETWORKDAYS.INTL(38718;38749;1;D1:D3)}", 21)
for ext, filt in (("ods", "calc8"), ("xls", "MS Excel 97")):
    path = os.path.join(outdir, "ecma376." + ext)
    doc.storeToURL(uno.systemPathToFileUrl(path), (pv("FilterName", filt),))
    d2 = load(desk, path)
    d2.calculateAll()
    check_sheet(d2, ext + " reload")
    d2.close(True)
doc.close(True)
content = zipfile.ZipFile(os.path.join(outdir, "ecma376.ods")).read("content.xml").decode("utf-8")
for name in ODF_NAMES:
    check("ods has " + name, "of:=%s(" % name in content)

path = os.path.join(outdir, "ecma376.xlsx")
write_xlsx(path)
d3 = load(desk, path)
d3.calculateAll()
for i, (xf, want_f, want_v) in enumerate(XLSX):
    check_cell("xlsx " + xf, d3.getSheets().getByIndex(0).getCellByPosition(0, i), want_f, want_v)
d3.close(True)

check("ran at least one check", total > 0)
print("ecma376_rt: %d/%d match" % (total - fails, total))
sys.exit(1 if fails else 0)
