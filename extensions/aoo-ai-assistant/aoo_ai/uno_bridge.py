# Licensed to the Apache Software Foundation (ASF) under one
# or more contributor license agreements.  See the NOTICE file
# distributed with this work for additional information
# regarding copyright ownership.  The ASF licenses this file
# to you under the Apache License, Version 2.0 (the
# "License"); you may not use this file except in compliance
# with the License.  You may obtain a copy of the License at
#
#   http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing,
# software distributed under the License is distributed on an
# "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY
# KIND, either express or implied.  See the License for the
# specific language governing permissions and limitations
# under the License.

"""PyUNO document helpers for Writer and Calc (testable without a running office instance)."""

from __future__ import annotations

from typing import Callable

from aoo_ai.client import DEFAULT_MAX_INPUT_CHARS


def transform_writer_document(
    document,
    instruction: str,
    transform: Callable[[str, str], str],
    max_chars: int = DEFAULT_MAX_INPUT_CHARS,
) -> str:
    """Read bounded Writer document text, apply transform(instruction, text), and append result."""
    text_obj = document.getText()
    original = text_obj.getString()[:max_chars]
    result = transform(instruction, original)
    cursor = text_obj.createTextCursor()
    cursor.gotoEnd(False)
    text_obj.insertString(cursor, "\n" + result, False)
    return result


def summarize_calc_rows(
    sheet,
    max_rows: int,
    max_cols: int,
    transform: Callable[[str, str], str],
    max_chars: int = DEFAULT_MAX_INPUT_CHARS,
) -> str:
    """Extract a bounded Calc table slice as TSV and pass it to transform()."""
    rows: list[str] = []
    for r in range(max_rows):
        cells = [str(sheet.getCellByPosition(c, r).getString()) for c in range(max_cols)]
        if any(cells):
            rows.append("\t".join(cells))
    tsv = "\n".join(rows)[:max_chars]
    return transform("Summarize this spreadsheet table concisely.", tsv)
