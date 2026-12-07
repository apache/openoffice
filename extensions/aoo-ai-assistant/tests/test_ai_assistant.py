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

"""Unit tests for the opt-in AI assistant PyUNO extension prototype."""

import io
import json
import unittest

from aoo_ai.client import ProviderConfig, complete_text
from aoo_ai.uno_bridge import summarize_calc_rows, transform_writer_selection


class FakeResponse:
    def __init__(self, body: dict):
        self._raw = io.BytesIO(json.dumps(body).encode("utf-8"))

    def read(self) -> bytes:
        return self._raw.read()

    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc, tb):
        return False


class FakeCursor:
    def gotoEnd(self, expand: bool) -> None:
        self.at_end = True


class FakeText:
    def __init__(self, initial: str):
        self.value = initial

    def getString(self) -> str:
        return self.value

    def createTextCursor(self) -> FakeCursor:
        return FakeCursor()

    def insertString(self, cursor, text: str, absorb: bool) -> None:
        self.value += text


class FakeWriterDoc:
    def __init__(self, initial: str):
        self._text = FakeText(initial)

    def getText(self) -> FakeText:
        return self._text


class FakeCell:
    def __init__(self, text: str):
        self._text = text

    def getString(self) -> str:
        return self._text


class FakeSheet:
    def __init__(self, grid: list[list[str]]):
        self._grid = grid

    def getCellByPosition(self, col: int, row: int) -> FakeCell:
        return FakeCell(self._grid[row][col])


class TestAIAssistant(unittest.TestCase):
    def test_opt_in_guard_requires_env_vars(self):
        with self.assertRaises(ValueError):
            ProviderConfig.from_env({})

    def test_complete_text_sends_expected_payload(self):
        captured = {}

        def fake_opener(req, timeout=30.0):
            captured["url"] = req.full_url
            captured["auth"] = req.get_header("Authorization")
            captured["body"] = json.loads(req.data.decode("utf-8"))
            return FakeResponse({"choices": [{"message": {"content": "Summary OK"}}]})

        cfg = ProviderConfig(
            endpoint="http://localhost:11434/v1/chat/completions",
            model="llama3.2",
            api_key="test-token",
        )
        out = complete_text("Summarize", "Hello OpenOffice", cfg, opener=fake_opener)
        self.assertEqual(out, "Summary OK")
        self.assertEqual(captured["url"], cfg.endpoint)
        self.assertEqual(captured["auth"], "Bearer test-token")
        self.assertEqual(captured["body"]["model"], "llama3.2")

    def test_writer_and_calc_bridges(self):
        doc = FakeWriterDoc("Draft paragraph.")
        res = transform_writer_selection(doc, "Rewrite", lambda inst, txt: f"[{inst}] {txt}")
        self.assertEqual(res, "[Rewrite] Draft paragraph.")
        self.assertIn("[Rewrite] Draft paragraph.", doc.getText().getString())

        sheet = FakeSheet([["Item", "Qty"], ["Apples", "5"]])
        summary = summarize_calc_rows(sheet, 2, 2, lambda inst, tsv: f"Rows:\n{tsv}")
        self.assertIn("Apples\t5", summary)


if __name__ == "__main__":
    unittest.main()
