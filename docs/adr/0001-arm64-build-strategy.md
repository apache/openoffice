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

# ADR-0001: Incremental ARM64 Build and CI Strategy for Apache OpenOffice 5

- **Status**: Proposed
- **Date**: 2026-12-06
- **Mailing List Reference**: `dev@openoffice.apache.org` (target discussion for platform buildbots)

## Context

Apache OpenOffice 5 (`trunk`) has introduced native macOS Apple Silicon (`arm64`) and native Windows 64-bit (`x86_64`, including a native Win64 UNO C++ bridge) support. However, ARM64 coverage across desktop and server platforms remains uneven:

- **macOS `arm64`**: Builds and runs natively on `trunk`.
- **Linux `aarch64`**: Tested manually on Ubuntu 24.04 `aarch64`, but lacks automated GitHub Actions verification.
- **Windows `arm64`**: Currently relies on x64 emulation on Snapdragon/ARM64 hardware and requires an ARM64 UNO C++ bridge built on top of the Win64 port.

## Decision

Adopt an incremental, platform-ordered ARM64 enablement strategy starting with native Linux `aarch64` CI:

1. **Stage 1 (CI readiness)**: Add `.github/workflows/arm64-linux-check.yml` running on GitHub-hosted `ubuntu-24.04-arm` runners to verify native `aarch64` `autoconf` generation (`main/configure.ac`) and the `test/aoo-test` offline `selftest` and `harness` suites on every relevant pull request.
2. **Stage 2 (Linux `aarch64` full build)**: Leverage the multi-arch Ubuntu 24.04 devcontainer and `apache/openoffice-devtools` build scripts to establish cached `aarch64` `.deb`/`.rpm` developer snapshots.
3. **Stage 3 (Windows `arm64`)**: Scope a native Windows ARM64 UNO C++ bridge once Win64 stabilization on `trunk` is complete and reviewed on `dev@openoffice.apache.org`.

## Consequences

- **Positive**: Catches `aarch64`-specific regressions in `configure.ac` and Python test tooling in minutes using free GitHub-hosted ARM64 runners, without blocking PRs on multi-hour C++ builds.
- **Trade-offs / Risks**: Stage 1 validates configure script generation and Python harness tests rather than full C++ compilation; full C++ compilation remains tracked under Stage 2.
- **Follow-up Actions**: Coordinate Stage 2 cached build artifacts and Stage 3 Windows ARM64 UNO bridge scoping on `dev@openoffice.apache.org`.
