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

# Apache OpenOffice Architecture Overview

This document provides a high-level orientation to the repository layout, core runtime architecture, build pipeline, and test suites on `trunk` (currently building as 5.1.0; `AOO50X` is the 5.0 release branch).

## Repository Layout

| Path | Purpose |
| --- | --- |
| `main/` | Core C++, Java, Perl, and Python source modules, `configure.ac`, and `external_deps.lst`. |
| `ext_libraries/` | Integration wrappers for bundled third-party libraries. |
| `ext_sources/` | Staging directory for external dependency tarballs downloaded during `./bootstrap`. |
| `extras/` | Localization and supplementary data assets. |
| `test/` | Automated test suites and test tooling, including `aoo-test/` (pytest), `odf-validate/`, `testuno/`, `testgui/`, `testcommon/` (shared Java library), `testassistant/` (Eclipse plug-in), and `smoketestdoc/`. |
| `audit/` | Feature and conformance audit inventories (OpenFormula function gaps, OOXML export). |
| `odf_docs/` | ODF specification and OpenFormula milestone design notes. |
| `win10-msvc/` | Windows MSVC build support assets. |
| `docs/` | High-level architecture documentation. |

## Core Application and Runtime Layers

- **Applications (`main/`)**:
  - `sw/` — Writer (word processor)
  - `sc/` — Calc (spreadsheet and OpenFormula interpreter)
  - `sd/` — Impress and Draw (presentations and vector graphics)
  - `dbaccess/` — Base (database frontend)
  - `starmath/` — Math (formula editor)
- **UNO (Universal Network Objects)**: Component model and IPC/ABI bridges (`main/bridges/`, `main/pyuno/`, `main/unoil/`) connecting C++, Java, and Python 3.10+.
- **Shared Frameworks**: UI toolkit (`main/vcl/`), document filters (`main/filter/`, `main/xmloff/`), formula core (`main/formula/`), and installer packaging (`main/instsetoo_native/`).

## Build Pipeline

Apache OpenOffice currently uses a hybrid build system combining `dmake` and `gbuild` driven by Autoconf:

1. `cd main && autoconf` generates the `configure` script from `main/configure.ac`.
2. `./configure <switches>` detects toolchains, SDKs, and platform flags, writing `*.Set.sh`.
3. `./bootstrap` fetches pinned external tarballs listed in `main/external_deps.lst` and prepares build tools.
4. `source *.Set.sh` loads the build environment variables.
5. `cd instsetoo_native && build --all` compiles modules in dependency order and produces platform packages (`.deb`, `.rpm`, `.dmg`, Windows installer).

For platform-specific prerequisites and scripts, see the [Building Guide Wiki](https://wiki.openoffice.org/wiki/Documentation/Building_Guide_AOO) and the [apache/openoffice-devtools](https://github.com/apache/openoffice-devtools) repository.

## Testing Architecture

- **Offline unit and harness tests (`test/aoo-test/tests/selftest`, `tests/harness`)**: Pure Python (`pytest>=8.0`) checks that validate checkers, install discovery, and worker protocol without requiring a compiled office build.
- **Installed-build conformance tests (`test/aoo-test/tests/smoke`, `tests/odf`)**: Drive an installed AOO 5+ instance over PyUNO to validate ODF 1.2/1.3/1.4 schemas, round-trip stability, decryption, and OpenFormula evaluation.
- **Legacy Java suites (`test/testuno`, `test/testgui`, `test/smoketestdoc`)**: Ant-driven UNO and GUI functional verification tests (sharing common Java code in `test/testcommon`, with an Eclipse plug-in in `test/testassistant`).
