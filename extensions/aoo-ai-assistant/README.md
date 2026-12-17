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

# Apache OpenOffice AI Assistant Extension Prototype (PyUNO)

An opt-in, zero-dependency Python 3.10+ extension scaffold for AI-assisted Writer and Calc document workflows over PyUNO.

## Design Principles

- **Strictly opt-in**: Disabled by default unless the user explicitly configures `AOO_AI_ENDPOINT` and `AOO_AI_MODEL`.
- **Provider-agnostic and local-first**: Works with any OpenAI-compatible HTTP endpoint, including local offline runners such as Ollama (`http://localhost:11434/v1/chat/completions`), without vendor lock-in.
- **Zero core C++ coupling**: Built purely in Python stdlib + PyUNO so core OpenOffice binaries stay lean and Apache-2.0 compliant.

## Running Unit Tests

```bash
PYTHONPATH=extensions/aoo-ai-assistant python3 -m unittest discover -s extensions/aoo-ai-assistant/tests -v
```
