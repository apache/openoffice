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
import urllib.error

from aoo_ai.client import AIAssistantError, ProviderConfig, complete_text
from aoo_ai.uno_bridge import summarize_calc_rows, transform_writer_document


class FakeResponse:
    def __init__(self, body: dict | str):
        raw = json.dumps(body) if isinstance(body, dict) else body
        self._raw = io.BytesIO(raw.encode("utf-8"))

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
        with self.assertRaises(AIAssistantError):
            ProviderConfig.from_env({})

    def test_bad_timeout_raises_readable_error(self):
        env = {
            "AOO_AI_ENDPOINT": "http://localhost:11434/v1/chat/completions",
            "AOO_AI_MODEL": "llama3.2",
            "AOO_AI_TIMEOUT": "not-a-number",
        }
        with self.assertRaisesRegex(AIAssistantError, "Invalid AOO_AI_TIMEOUT"):
            ProviderConfig.from_env(env)

    def test_input_length_cap_is_enforced(self):
        cfg = ProviderConfig(
            endpoint="http://localhost:11434/v1/chat/completions",
            model="llama3.2",
            max_input_chars=10,
        )
        with self.assertRaisesRegex(AIAssistantError, "exceeds limit"):
            complete_text("Summarize", "01234567890", cfg)

    def test_http_and_bad_json_errors_are_readable(self):
        cfg = ProviderConfig(
            endpoint="http://localhost:11434/v1/chat/completions",
            model="llama3.2",
        )

        def fail_http(req, timeout=30.0):
            raise urllib.error.HTTPError(req.full_url, 503, "Service Unavailable", {}, None)

        with self.assertRaisesRegex(AIAssistantError, "HTTP 503"):
            complete_text("Summarize", "Hi", cfg, opener=fail_http)

        def bad_shape(req, timeout=30.0):
            return FakeResponse({"unexpected": True})

        with self.assertRaisesRegex(AIAssistantError, "unexpected response format"):
            complete_text("Summarize", "Hi", cfg, opener=bad_shape)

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

    def test_writer_and_calc_bridges_do_not_truncate_input(self):
        long_text = "x" * 20_000
        doc = FakeWriterDoc(long_text)
        seen = {}

        def fake_transform(inst, txt):
            seen["writer_len"] = len(txt)
            return f"[{inst}] ok"

        res = transform_writer_document(doc, "Rewrite", fake_transform)
        self.assertEqual(seen["writer_len"], 20_000)
        self.assertEqual(res, "[Rewrite] ok")
        self.assertIn("[Rewrite] ok", doc.getText().getString())

        sheet = FakeSheet([["Item", "Qty"], ["Apples", "5"], ["Notes", "y" * 20_000]])
        summary = summarize_calc_rows(sheet, 3, 2, lambda inst, tsv: str(len(tsv)))
        self.assertGreater(int(summary), 20_000)


if __name__ == "__main__":
    unittest.main()
