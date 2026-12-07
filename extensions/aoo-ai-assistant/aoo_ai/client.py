# Licensed to the Apache Software Foundation (ASF) under one
# or more contributor license agreements.  See the NOTICE file
# distributed with this work for additional information
# regarding copyright ownership.  The ASF licenses this file
# to you under the Apache License, Version 2.0 (the
# "License"); you may not use this file except in compliance
# with the License.  You may obtain a copy of the License at
#
#   http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing,
# software distributed under the License is distributed on an
# "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY
# KIND, either express or implied.  See the License for the
# specific language governing permissions and limitations
# under the License.

"""Zero-dependency, opt-in OpenAI-compatible HTTP client for local or remote LLM endpoints."""

from __future__ import annotations

import json
import os
import urllib.request
from dataclasses import dataclass
from typing import Callable


@dataclass(frozen=True)
class ProviderConfig:
    endpoint: str
    model: str
    api_key: str = ""
    timeout_seconds: float = 30.0

    @classmethod
    def from_env(cls, env: dict[str, str] | None = None) -> "ProviderConfig":
        source = os.environ if env is None else env
        endpoint = source.get("AOO_AI_ENDPOINT", "").strip()
        model = source.get("AOO_AI_MODEL", "").strip()
        if not endpoint or not model:
            raise ValueError(
                "AI workflows are opt-in: set AOO_AI_ENDPOINT and AOO_AI_MODEL to enable."
            )
        return cls(
            endpoint=endpoint,
            model=model,
            api_key=source.get("AOO_AI_API_KEY", "").strip(),
            timeout_seconds=float(source.get("AOO_AI_TIMEOUT", "30")),
        )


def complete_text(
    prompt: str,
    content: str,
    config: ProviderConfig,
    opener: Callable[..., object] = urllib.request.urlopen,
) -> str:
    """Send a chat completion request to an OpenAI-compatible endpoint (e.g., local Ollama)."""
    payload = {
        "model": config.model,
        "messages": [
            {"role": "system", "content": prompt},
            {"role": "user", "content": content},
        ],
    }
    headers = {"Content-Type": "application/json"}
    if config.api_key:
        headers["Authorization"] = f"Bearer {config.api_key}"

    req = urllib.request.Request(
        config.endpoint,
        data=json.dumps(payload).encode("utf-8"),
        headers=headers,
        method="POST",
    )
    with opener(req, timeout=config.timeout_seconds) as resp:
        data = json.loads(resp.read().decode("utf-8"))
    return data["choices"][0]["message"]["content"]
