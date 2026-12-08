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

# Contributing to Apache OpenOffice

Thank you for your interest in contributing to Apache OpenOffice. As an Apache Software Foundation (ASF) project, all contributions follow ASF licensing, code pedigree, and community governance guidelines.

## Branches and Targets

- **`trunk`**: Active development branch (currently building as Apache OpenOffice 5.1.0, including native Windows 64-bit, macOS Apple Silicon `arm64`, and Python 3.10+). Submit new development work here.
- **`AOO50X`**: Release branch for the Apache OpenOffice 5.0 series.
- **`AOO41X`**: Maintenance branch for the 4.1.x release series (targeted security and stability backports).

## Before You Start

1. **License and pedigree**: All contributed code must be licensed under the [Apache License, Version 2.0](LICENSE) and submitted by or with permission from the original author.
2. **Large changes and third-party dependencies**: Discuss architectural changes or new external dependencies on the development mailing list (`dev@openoffice.apache.org`) before opening a large pull request. See [Contributing Code to Apache OpenOffice](https://openoffice.apache.org/contributing-code.html) for ASF policy and Individual Contributor License Agreement (ICLA) details.
3. **Issue tracking**: Check [Apache OpenOffice Bugzilla](https://bz.apache.org/ooo/) for existing issues or file a new one when appropriate.

## Development Workflow

1. Fork the repository and keep your fork's `trunk` aligned with `upstream/trunk`:

   ```bash
   git remote add upstream https://github.com/apache/openoffice.git
   git fetch upstream --prune
   git checkout -b fix/your-change upstream/trunk
   ```

2. Keep commits small, focused, and descriptive. On `trunk`, commit messages typically prefix the module or area being changed (for example, `sc:`, `beanshell:`, `tools:`, or `configure:`).
3. Include the ASF Apache-2.0 license header in every new source, workflow, or documentation file (see `.github/workflows/license-templates/LICENSE.txt`).

## Running Local Checks and Tests

### Pre-commit Linters

Install and run the repository pre-commit checks (Gitleaks, codespell, markdownlint, license headers, whitespace, and line endings):

```bash
make check
```

### Offline Python Test Suite (`test/aoo-test`)

Requires Python 3.10+ and `pytest>=8.0` (no compiled OpenOffice installation needed for `selftest` and `harness`):

```bash
cd test/aoo-test
python3 -m pytest tests/selftest tests/harness -q
```

See [test/aoo-test/README.md](test/aoo-test/README.md) for running full smoke and ODF conformance tests against an installed build.

## Pull Request Checklist

- Explain what changed and why, linking any relevant Bugzilla issue or mailing list thread.
- Keep each pull request scoped to a single logical change.
- Include tests for bug fixes and new behavior where applicable.
- Confirm `pre-commit` and relevant tests pass before requesting review.

## Reporting Security Vulnerabilities

Do **not** open public GitHub issues or pull requests for undisclosed security vulnerabilities. Follow the [ASF Security vulnerability reporting process](https://www.apache.org/security/) instead.
