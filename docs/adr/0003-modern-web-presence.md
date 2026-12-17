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

# ADR-0003: Incremental Web Presence Modernization Plan

- **Status**: Proposed
- **Date**: 2026-12-06
- **Mailing List Reference**: `dev@openoffice.apache.org`

## Context

Apache OpenOffice maintains two primary web properties in separate repositories:

- **`openoffice.org`** (`apache/openoffice-org`): User-facing download, product, and localized native-language site built with a two-phase JBake + Groovy template pipeline (`content/` and `part2/content/`).
- **`openoffice.apache.org`** (`apache/openoffice-project`): Project governance, contributor onboarding, and development blog built with Pelican.

Both sites serve millions of users across dozens of localized language trees, so a full rewrite would carry high breakage risk and heavy translation churn. At the same time, modern responsive styling, clearer AOO 5 development-build visibility, and streamlined contributor onboarding would significantly improve first impressions for both users and new contributors.

## Decision

Pursue a phased, non-breaking web modernization strategy coordinated on `dev@openoffice.apache.org` and executed via incremental pull requests to `apache/openoffice-org` and `apache/openoffice-project`:

1. **Phase 1 (Responsive CSS and accessibility pass)**: Modernize shared layout stylesheets and typography in `apache/openoffice-org` templates (`*.gsp` and CSS) without altering localized content pages or breaking existing URLs.
2. **Phase 2 (Download and AOO 5 visibility)**: Refresh the primary download hero and developer-build pages so platform detection (Windows 64-bit, macOS Apple Silicon `arm64`, Linux `.deb`/`.rpm`) and checksum verification instructions are clear on desktop and mobile.
3. **Phase 3 (Contributor onboarding alignment)**: Synchronize `openoffice.apache.org` developer onboarding links with `trunk` workflows (`CONTRIBUTING.md`, `.devcontainer/`, `test/aoo-test/`, and GitHub Actions CI).

## Consequences

- **Positive**: Delivers visible UX, mobile responsiveness, and onboarding improvements while preserving all existing localized pages, download mirrors, and ASF staging previews (`preview/*` branches).
- **Trade-offs / Risks**: Requires testing both JBake build phases locally (`./build_local.sh`) and verifying Server Side Includes (SSI) branding/navigation via ASF preview staging before publishing.
- **Follow-up Actions**: Discuss scope on `dev@openoffice.apache.org`, then open focused CSS/template PRs against `apache/openoffice-org` and `apache/openoffice-project`.
