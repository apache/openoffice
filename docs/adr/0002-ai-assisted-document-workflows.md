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

# ADR-0002: Opt-In Python-UNO Extension Architecture for AI-Assisted Workflows

- **Status**: Proposed
- **Date**: 2026-12-06
- **Mailing List Reference**: `dev@openoffice.apache.org`

## Context

Users increasingly expect optional AI-assisted writing, summarization, and spreadsheet analysis capabilities in office suites. Embedding proprietary AI SDKs or cloud calls directly into Apache OpenOffice's C++ core would introduce third-party license conflicts, binary bloat, and privacy concerns.

## Decision

Implement AI-assisted document workflows strictly as an **optional, provider-agnostic Python 3.10 + PyUNO extension** (`extensions/aoo-ai-assistant/`):

1. Use only the Python standard library for HTTP transport so no non-Apache dependencies are introduced.
2. Require explicit user opt-in via environment or extension settings (`AOO_AI_ENDPOINT`, `AOO_AI_MODEL`, optional `AOO_AI_API_KEY`), supporting local-first endpoints (such as Ollama) as well as remote OpenAI-compatible services.
3. Keep all document transformations testable offline via mock UNO interfaces before packaging as an installable `.oxt` extension.

## Consequences

- **Positive**: Zero impact on core C++ build times, binary size, offline privacy, or ASF Category A license compliance.
- **Trade-offs / Risks**: Requires an AOO 5 build with Python 3.10+ PyUNO support and user-supplied model endpoints.
- **Follow-up Actions**: Gather community feedback on `dev@openoffice.apache.org` before adding `.oxt` manifest packaging and UI toolbar dialogs.
