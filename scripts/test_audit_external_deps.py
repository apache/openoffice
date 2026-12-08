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

"""Unit tests for scripts/audit_external_deps.py."""

import unittest

from audit_external_deps import format_markdown, parse_external_deps, validate_entries

SAMPLE = """
OOO_EXTRAS=https://example.org/mirror/

if ( true )
    SHA256 = 0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef
    name = modern-1.0.tar.gz
    URL1 = https://example.org/$(name)
    URL2 = $(OOO_EXTRAS)$(SHA256)-$(name)

if ( BUILD_LEGACY == YES )
    MD5 = c21b94ccef7ef69364f0ecc8d35eaa5f
    name = legacy-0.9.tar.gz
    URL1 = http://insecure.example.org/$(name)
    URL2 = $(OOO_EXTRAS)$(MD5)-$(name)

if ( SOME_FLAG == YES )
    HELPER_VAR = custom-value
"""


class TestAuditExternalDeps(unittest.TestCase):
    def test_parses_validates_and_skips_variable_only_blocks(self):
        entries = parse_external_deps(SAMPLE)
        errors, stats = validate_entries(entries)
        self.assertEqual(errors, [])
        self.assertEqual(stats["total"], 2)
        self.assertEqual(stats["skipped_var_blocks"], 1)
        self.assertEqual(stats["checksum_counts"]["SHA256"], 1)
        self.assertEqual(stats["checksum_counts"]["MD5"], 1)
        self.assertEqual(stats["https_count"], 3)
        self.assertEqual(len(stats["http_urls"]), 1)
        self.assertTrue(stats["http_urls"][0][3])
        md = format_markdown(stats, errors)
        self.assertIn("has HTTPS fallback", md)
        self.assertIn("verifies the pinned checksum", md)

    def test_flags_invalid_checksum_and_missing_url(self):
        bad = """
if ( true )
    MD5 = not-a-valid-md5
    name = broken-1.0.tar.gz
"""
        entries = parse_external_deps(bad)
        errors, _ = validate_entries(entries)
        self.assertEqual(len(errors), 2)


if __name__ == "__main__":
    unittest.main()
