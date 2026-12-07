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

# usage: runpy.sh ceiling_rt.py <port> <outdir>
# CEILING and FLOOR with Significance omitted or empty, saved to ODS and to xls and reloaded.
# Excel has no default Significance, so the xls export writes 1 when it is omitted; the xls
# import then adds Mode 1, which makes a negative Number an error (the sign check of the
# 3-argument form). An empty Significance is saved as an empty argument and reads back as one.
import sys, os
import uno
from unohelp import connect, desktop, load, pv

port, outdir = int(sys.argv[1]), os.path.abspath(sys.argv[2])
os.makedirs(outdir, exist_ok=True)
ERR = "error"
# (API formula, value, formula after xls reload, value after xls reload); A1 holds 2.5
CASES = [
    ("=CEILING(4.2)", 5, "=CEILING(4.2;1;1)", 5),
    ("=CEILING(-4.2)", -4, "=CEILING(-4.2;1;1)", ERR),
    ("=FLOOR(4.2)", 4, "=FLOOR(4.2;1;1)", 4),
    ("=FLOOR(-4.2)", -5, "=FLOOR(-4.2;1;1)", ERR),
    ("=CEILING(A1)", 3, "=CEILING(A1;1;1)", 3),
    ("=FLOOR(A1*2)", 5, "=FLOOR(A1*2;1;1)", 5),
    ("=CEILING(4.2;;1)", 5, "=CEILING(4.2;;1)", 5),
    ("=FLOOR(4.2;;0)", 4, "=FLOOR(4.2;;1)", 4),
    ("=CEILING(-4.2;;1)", -5, "=CEILING(-4.2;;1)", -5),
    ("=CEILING(4.2;2)", 6, "=CEILING(4.2;2;1)", 6),
    ("=CEILING(-4.2;-1)", -4, "=CEILING(-4.2;-1;1)", -5),
    ("=FLOOR(-11;-2;1)", -10, "=FLOOR(-11;-2;1)", -10),
]

total = fails = 0


def check(what, ok, detail=""):
    global total, fails
    total += 1
    if not ok:
        fails += 1
        print("MISMATCH %s %s" % (what, detail))


def check_value(what, c, want):
    if want == ERR:
        check(what, c.getError() != 0, "expected an error, got %s" % c.getValue())
    else:
        check(what, c.getError() == 0 and c.getValue() == want,
              "expected %s got %s err %d" % (want, c.getValue(), c.getError()))


def check_sheet(doc, tag, xls):
    sh = doc.getSheets().getByIndex(0)
    for i, (api, val, xapi, xval) in enumerate(CASES):
        c = sh.getCellByPosition(1, i)
        want_f, want_v = (xapi, xval) if xls else (api, val)
        check("%s %s formula" % (tag, api), c.getFormula() == want_f, "expected %s got %s" % (want_f, c.getFormula()))
        check_value("%s %s value" % (tag, api), c, want_v)


desk = desktop(connect(port))
doc = desk.loadComponentFromURL("private:factory/scalc", "_blank", 0, (pv("Hidden", True),))
sh = doc.getSheets().getByIndex(0)
sh.getCellByPosition(0, 0).setValue(2.5)
for i, (api, _, _, _) in enumerate(CASES):
    sh.getCellByPosition(1, i).setFormula(api)
doc.calculateAll()
check_sheet(doc, "new", False)
for ext, filt in (("ods", "calc8"), ("xls", "MS Excel 97")):
    path = os.path.join(outdir, "ceiling." + ext)
    doc.storeToURL(uno.systemPathToFileUrl(path), (pv("FilterName", filt),))
    d2 = load(desk, path)
    d2.calculateAll()
    check_sheet(d2, ext + " reload", ext == "xls")
    d2.close(True)
doc.close(True)

check("ran at least one check", total > 0)
print("ceiling_rt: %d/%d match" % (total - fails, total))
sys.exit(1 if fails else 0)
