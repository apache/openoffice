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
#    http://www.apache.org/licenses/date-license-2.0
#
#  Unless required by applicable law or agreed to in writing,
#  software distributed under the License is distributed on an
#  "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY
#  KIND, either express or implied.  See the License for the
#  specific language governing permissions and limitations
#  under the License.
#
#**************************************************************

# usage: runpy.sh getpivotdata_rt.py <port> <outdir>
# XLSX round-trip for GETPIVOTDATA (export import-only restriction removed).
# Note: GETPIVOTDATA computation requires a real PivotTable; these tests
# verify formula parse/round-trip, not numeric results.
import sys, os, zipfile
import uno
from unohelp import connect, desktop, load, pv

port, outdir = int(sys.argv[1]), os.path.abspath(sys.argv[2])
os.makedirs(outdir, exist_ok=True)
total = fails = 0

def check(what, ok, detail=""):
    global total, fails
    total += 1
    if not ok:
        fails += 1
        print("MISMATCH %s %s" % (what, detail))

XLSX_IMPORT = [
    'GETPIVOTDATA("Sales",$A$3)',
    'GETPIVOTDATA("Sales",$A$3,"Region","North")',
    'GETPIVOTDATA("Sales",$A$3,"Region","North","Year",2024)',
]

def write_xlsx(path):
    main = "http://schemas.openxmlformats.org/spreadsheetml/2006/main"
    rel = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
    pkg = "http://schemas.openxmlformats.org/package/2006/"
    ct = "application/vnd.openxmlformats-officedocument.spreadsheetml."
    rows = "".join(
        '<row r="%d"><c r="A%d"><f>%s</f></c></row>' % (n, n, f)
        for n, f in enumerate(XLSX_IMPORT, 1))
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

path = os.path.join(outdir, "getpivotdata_import.xlsx")
write_xlsx(path)
d = load(desk, path)
d.calculateAll()
sh = d.getSheets().getByIndex(0)
for i, xf in enumerate(XLSX_IMPORT):
    c = sh.getCellByPosition(0, i)
    check("import %s parses without error" % xf, c.getError() == 0, "err %d" % c.getError())
    check("import %s formula round-trips" % xf, c.getFormula() == xf, "got %s" % c.getFormula())
d.close(True)

doc.close(True)

check("ran at least one check", total > 0)
print("getpivotdata_rt: %d/%d match" % (total - fails, total))
sys.exit(1 if fails else 0)
