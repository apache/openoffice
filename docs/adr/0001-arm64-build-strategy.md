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

# ADR-0001: Incremental ARM64 Build and CI Strategy for Apache OpenOffice

- **Status**: Proposed
- **Date**: 2026-12-08
- **Mailing List Reference**: `dev@openoffice.apache.org`

## Context

Apache OpenOffice `trunk` (currently building as 5.1.0; `AOO50X` is 5.0) supports native macOS Apple Silicon (`arm64`) and native Windows 64-bit (`x86_64`, including a native Win64 UNO C++ bridge). ARM64 CI coverage across Linux and Windows remains incomplete:

- **macOS `arm64`**: Builds and runs natively on `trunk`.
- **Linux `aarch64`**: Supported on Ubuntu 24.04 `aarch64`, but lacks automated GitHub Actions verification.
- **Windows `arm64`**: Currently relies on x64 emulation on ARM64 Windows hardware and requires a native ARM64 UNO C++ bridge.

## Decision

Adopt a staged ARM64 CI strategy starting with native Linux `aarch64` configuration checks:

1. **Stage 1 (Native Linux `aarch64` configure CI)**: Add `.github/workflows/arm64-linux-check.yml` running on GitHub-hosted `ubuntu-24.04-arm` runners to execute `autoconf` and a full `./configure` (`--disable-odk --disable-gconf`), directly exercising `main/configure.ac` and the Linux `aarch64` branch of `main/set_soenv.in` on real ARM64 hardware.
2. **Stage 2 (Linux `aarch64` full build)**: Leverage the multi-arch Ubuntu 24.04 devcontainer and `apache/openoffice-devtools` build scripts to produce cached `aarch64` `.deb`/`.rpm` developer snapshots.
3. **Stage 3 (Windows `arm64`)**: Scope a native Windows ARM64 UNO C++ bridge after Win64 stabilization and `dev@openoffice.apache.org` alignment.

## Consequences

- **Positive**: Catches `aarch64`-specific regressions in `main/configure.ac` and `main/set_soenv.in` in minutes on free GitHub-hosted ARM64 runners without blocking PRs on multi-hour C++ builds.
- **Trade-offs / Risks**: Stage 1 verifies configure and environment generation (`LinuxAArch64Env.Set.sh`) rather than full C++ compilation; full compilation remains tracked under Stage 2.
- **Follow-up Actions**: Coordinate Stage 2 cached build artifacts and Stage 3 Windows ARM64 UNO bridge scoping on `dev@openoffice.apache.org`.
