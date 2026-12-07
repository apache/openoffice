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

# Apache OpenOffice Dev Container (Ubuntu 24.04)

This directory provides a reproducible, multi-architecture (`amd64` and `arm64`) Ubuntu 24.04 development container for Apache OpenOffice 5 (`trunk`), compatible with VS Code Dev Containers and GitHub Codespaces.

## What Is Included

- Core C++, Java, Perl, Autoconf, and `ccache` build prerequisites for Ubuntu 24.04.
- A dedicated Python virtual environment (`/opt/aoo-venv`) on `PATH` with `pre-commit`, `codespell`, and `pytest>=8.0` pre-installed.

## Usage

1. Open this repository in VS Code with the **Dev Containers** extension installed, or launch a GitHub Codespace.
2. Select **Reopen in Container** when prompted.
3. Run local checks immediately inside the container:

   ```bash
   pre-commit run --all-files
   cd test/aoo-test && python3 -m pytest tests/selftest tests/harness -q
   ```

For full release build scripts and platform packaging helpers, see [apache/openoffice-devtools](https://github.com/apache/openoffice-devtools).
