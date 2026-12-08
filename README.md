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

# Apache OpenOffice<sup>®</sup>

The Apache OpenOffice project (AOO) provides a full-featured office productivity suite based on open standards. It is the continuation of the OpenOffice.org project.

For detailed information about Apache OpenOffice, visit the [Project Website](https://openoffice.apache.org/).

Apache OpenOffice is a large project with many components, primarily implemented in C++ alongside Java, Perl, Python, and other languages. Active development on `trunk` currently builds as 5.1.0, while `AOO50X` is the 5.0 branch and `AOO41X` is the 4.1.x maintenance branch.

Currently supported platforms include:

- Microsoft Windows
- macOS (OS X)
- Linux variants
- FreeBSD
- OS/2 (ArcaOS)

OpenOffice is used by millions of users worldwide and, with more than 400 million downloads, is one of the most widely used open-source productivity suites.

## Getting the Latest Sources via Git

Check out the latest source via Git:

```bash
git clone https://gitbox.apache.org/repos/asf/openoffice.git aoo
```

For further information, visit the [Apache OpenOffice Source Page](https://openoffice.apache.org/source.html).

## Building Apache OpenOffice

Apache OpenOffice depends on several external libraries, and prerequisites vary by platform. A comprehensive building guide is maintained on the [Project Wiki](https://wiki.openoffice.org/wiki/Documentation/Building_Guide_AOO).

With all prerequisites in place, run:

```bash
cd aoo/main
autoconf
./configure <configure_switches>
./bootstrap
source *.Set.sh
cd instsetoo_native
build --all
```

Building OpenOffice from scratch can take several hours. The default build produces both an installer package (setup executable on Windows, `.dmg` on macOS, `.rpm`/`.deb` on Linux) and an archived version under `instsetoo_native/<output_dir>/Apache_OpenOffice/`.

## Testing and Quality Checks

- **Repository linters (`pre-commit`)**: Run `make check` to execute Gitleaks, codespell, markdownlint, and license header checks.
- **Python test suite (`test/aoo-test`)**: Run `python3 -m pytest tests/selftest tests/harness` from `test/aoo-test/` (requires Python 3.10+ and `pytest>=8.0`; no office install needed). See [test/aoo-test/README.md](test/aoo-test/README.md) for installed-build smoke and ODF conformance testing.

## Documentation and Contributing

- [CONTRIBUTING.md](CONTRIBUTING.md) — Contribution workflow, ASF licensing/ICLA details, and pull request checklist.
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — High-level repository layout, core modules, build pipeline, and test suites.
- [Security Policy](https://www.apache.org/security/) — Responsible vulnerability reporting process.
