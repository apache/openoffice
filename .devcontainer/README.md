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

This directory provides a reproducible, multi-architecture (`amd64` and `arm64`) Ubuntu 24.04 development container for Apache OpenOffice (`trunk`), compatible with VS Code Dev Containers and GitHub Codespaces.

## What Is Included

- Core C++, Java (`default-jdk`, `ant`, `junit4`), GTK 2 VCL (`libgtk2.0-dev`, `libgdk-pixbuf-xlib-2.0-dev`), Perl, Autoconf, `fakeroot`, and `ccache` build prerequisites for Ubuntu 24.04.
- A dedicated Python virtual environment (`/opt/aoo-venv`) on `PATH` with `pre-commit`, `codespell`, and `pytest>=8.0` pre-installed.
- A persistent named Docker volume (`aoo-ccache`) mounted at `/ccache` (`CCACHE_DIR`) so compiler caches survive container rebuilds.

## Running Local Checks

1. Open this repository in VS Code with the **Dev Containers** extension installed, or launch a GitHub Codespace.
2. Select **Reopen in Container** when prompted.
3. Run repository linters and the offline Python test suite immediately:

   ```bash
   pre-commit run --all-files
   cd test/aoo-test && python3 -m pytest tests/selftest tests/harness -q
   ```

## Configuring and Bootstrapping on Ubuntu 24.04

To run `./configure` and `./bootstrap` inside the container against `trunk`:

```bash
cd main
autoconf
./configure \
  --with-dmake-url=https://github.com/jimjag/dmake/archive/v4.13.2/dmake-4.13.2.tar.gz \
  --with-epm-url=https://github.com/jimjag/epm/archive/refs/tags/v5.1.1.tar.gz \
  --disable-odk --disable-gconf
./bootstrap
```

- `--disable-odk` skips the ODK build (which otherwise requires `unowinreg.dll` in `main/external/unowinreg/`).
- `--disable-gconf` is required because Ubuntu 24.04 no longer packages `libgconf2-dev`.

For full release build scripts and platform packaging helpers, see [apache/openoffice-devtools](https://github.com/apache/openoffice-devtools).
