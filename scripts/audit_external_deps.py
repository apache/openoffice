#!/usr/bin/env python3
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

"""Audit main/external_deps.lst for checksum hygiene, URL transport security, and syntax.

Note: `if (...)` blocks that only assign helper variables (containing no `name`, `URL1..URL9`,
or checksum fields) are skipped rather than treated as malformed dependency blocks.
"""

from __future__ import annotations

import argparse
import re
import sys
from dataclasses import dataclass, field
from pathlib import Path

CHECKSUM_LENGTHS = {
    "SHA512": 128,
    "SHA256": 64,
    "SHA1": 40,
    "MD5": 32,
}
HEX_RE = re.compile(r"^[0-9a-fA-F]+$")
VAR_REF_RE = re.compile(r"\$\(([A-Za-z0-9_]+)\)")


@dataclass
class DepEntry:
    condition: str
    line: int
    name: str = ""
    checksums: dict[str, str] = field(default_factory=dict)
    urls: dict[str, str] = field(default_factory=dict)


def expand_vars(value: str, variables: dict[str, str]) -> str:
    """Resolve $(VAR) references using global and block-local variables."""
    prev = None
    out = value
    for _ in range(5):
        if out == prev:
            break
        prev = out
        out = VAR_REF_RE.sub(lambda m: variables.get(m.group(1), m.group(0)), out)
    return out


def parse_external_deps(text: str) -> list[DepEntry]:
    """Parse external_deps.lst into structured dependency entries."""
    global_vars: dict[str, str] = {}
    entries: list[DepEntry] = []
    current: DepEntry | None = None
    local_vars: dict[str, str] = {}

    for lineno, raw in enumerate(text.splitlines(), start=1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        if line.startswith("if ") or line.startswith("if("):
            current = DepEntry(condition=line, line=lineno)
            entries.append(current)
            local_vars = dict(global_vars)
            continue
        if "=" in line:
            key, val = (part.strip() for part in line.split("=", 1))
            if current is None:
                global_vars[key] = expand_vars(val, global_vars)
            else:
                resolved = expand_vars(val, local_vars)
                local_vars[key] = resolved
                if key == "name":
                    current.name = resolved
                elif key in CHECKSUM_LENGTHS:
                    current.checksums[key] = resolved
                elif re.fullmatch(r"URL[1-9]", key):
                    current.urls[key] = resolved
    return entries


def validate_entries(entries: list[DepEntry]) -> tuple[list[str], dict[str, object]]:
    """Validate structural integrity and gather security metrics."""
    errors: list[str] = []
    checksum_counts = {"SHA512": 0, "SHA256": 0, "SHA1": 0, "MD5": 0, "NONE": 0}
    http_urls: list[tuple[str, str, str, bool]] = []
    https_count = 0
    dep_count = 0
    skipped_var_blocks = 0

    for entry in entries:
        if not entry.name and not entry.urls and not entry.checksums:
            skipped_var_blocks += 1
            continue

        dep_count += 1
        label = entry.name or f"<unnamed at line {entry.line}>"
        if not entry.name:
            errors.append(f"Line {entry.line}: block missing 'name' field ({entry.condition})")
        if not entry.urls:
            errors.append(f"Line {entry.line}: '{label}' has no URL1..URL9 entries")

        if not entry.checksums:
            checksum_counts["NONE"] += 1
            errors.append(f"Line {entry.line}: '{label}' has no checksum (MD5/SHA1/SHA256/SHA512)")
        else:
            strongest = next(k for k in ("SHA512", "SHA256", "SHA1", "MD5") if k in entry.checksums)
            checksum_counts[strongest] += 1
            for alg, digest in entry.checksums.items():
                expected = CHECKSUM_LENGTHS[alg]
                if len(digest) != expected or not HEX_RE.match(digest):
                    errors.append(
                        f"Line {entry.line}: '{label}' has invalid {alg} checksum '{digest}'"
                    )

        has_https_fallback = any(u.lower().startswith("https://") for u in entry.urls.values())
        for url_key, url_val in sorted(entry.urls.items()):
            lower = url_val.lower()
            if lower.startswith("https://"):
                https_count += 1
            elif lower.startswith("http://"):
                http_urls.append((label, url_key, url_val, has_https_fallback))

    stats = {
        "total": dep_count,
        "skipped_var_blocks": skipped_var_blocks,
        "checksum_counts": checksum_counts,
        "https_count": https_count,
        "http_urls": http_urls,
    }
    return errors, stats


def format_markdown(stats: dict[str, object], errors: list[str]) -> str:
    """Render a concise Markdown audit summary suitable for GITHUB_STEP_SUMMARY."""
    counts = stats["checksum_counts"]
    http_urls = stats["http_urls"]
    with_fallback = sum(1 for _, _, _, fb in http_urls if fb)
    lines = [
        "## External Dependencies Audit (`main/external_deps.lst`)",
        "",
        f"- **Total dependency blocks**: {stats['total']} (variable-only blocks skipped: {stats['skipped_var_blocks']})",
        f"- **Strongest checksum per block**: SHA512={counts['SHA512']}, SHA256={counts['SHA256']}, SHA1={counts['SHA1']}, MD5={counts['MD5']}, Missing={counts['NONE']}",
        f"- **Download URLs**: {stats['https_count']} HTTPS, {len(http_urls)} plaintext HTTP ({with_fallback} with an HTTPS fallback)",
        f"- **Structural errors**: {len(errors)}",
    ]
    if http_urls:
        lines.extend(
            [
                "",
                "### Plaintext HTTP URLs (Upgrade Candidates)",
                "",
                "Note: the bootstrap download script verifies the pinned checksum on every download.",
                "",
            ]
        )
        for label, key, url, has_fb in http_urls[:25]:
            suffix = " (has HTTPS fallback)" if has_fb else " (no HTTPS fallback)"
            lines.append(f"- `{label}` ({key}): `{url}`{suffix}")
        if len(http_urls) > 25:
            lines.append(f"- ... and {len(http_urls) - 25} more")
    if errors:
        lines.extend(["", "### Structural Errors", ""])
        for err in errors:
            lines.append(f"- {err}")
    return "\n".join(lines) + "\n"


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Audit main/external_deps.lst")
    parser.add_argument("path", type=Path, help="Path to external_deps.lst")
    parser.add_argument("--markdown", action="store_true", help="Emit Markdown summary")
    args = parser.parse_args(argv)

    entries = parse_external_deps(args.path.read_text(encoding="utf-8"))
    errors, stats = validate_entries(entries)

    if args.markdown:
        sys.stdout.write(format_markdown(stats, errors))
    else:
        counts = stats["checksum_counts"]
        print(
            f"Parsed {stats['total']} dependencies "
            f"(SHA512={counts['SHA512']}, SHA256={counts['SHA256']}, "
            f"SHA1={counts['SHA1']}, MD5={counts['MD5']}); "
            f"HTTPS URLs={stats['https_count']}, HTTP URLs={len(stats['http_urls'])}; "
            f"errors={len(errors)}"
        )
        for err in errors:
            print(f"ERROR: {err}", file=sys.stderr)

    return 1 if errors else 0


if __name__ == "__main__":
    raise SystemExit(main())
