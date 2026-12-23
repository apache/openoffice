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
import urllib.error
import urllib.request
from dataclasses import dataclass
from typing import Callable

DEFAULT_MAX_INPUT_CHARS = 16000


class AIAssistantError(RuntimeError):
    """Readable error raised for configuration, input-limit, transport, or response failures."""


@dataclass(frozen=True)
class ProviderConfig:
    endpoint: str
    model: str
    api_key: str = ""
    timeout_seconds: float = 30.0
    max_input_chars: int = DEFAULT_MAX_INPUT_CHARS

    @classmethod
    def from_env(cls, env: dict[str, str] | None = None) -> "ProviderConfig":
        source = os.environ if env is None else env
        endpoint = source.get("AOO_AI_ENDPOINT", "").strip()
        model = source.get("AOO_AI_MODEL", "").strip()
        if not endpoint or not model:
            raise AIAssistantError(
                "AI workflows are opt-in: set AOO_AI_ENDPOINT and AOO_AI_MODEL to enable."
            )

        raw_timeout = source.get("AOO_AI_TIMEOUT", "30").strip()
        try:
            timeout = float(raw_timeout)
        except ValueError as exc:
            raise AIAssistantError(
                f"Invalid AOO_AI_TIMEOUT '{raw_timeout}': expected a positive number of seconds."
            ) from exc
        if timeout <= 0:
            raise AIAssistantError(
                f"Invalid AOO_AI_TIMEOUT '{raw_timeout}': must be greater than 0."
            )

        raw_max = source.get("AOO_AI_MAX_CHARS", str(DEFAULT_MAX_INPUT_CHARS)).strip()
        try:
            max_chars = int(raw_max)
        except ValueError as exc:
            raise AIAssistantError(
                f"Invalid AOO_AI_MAX_CHARS '{raw_max}': expected a positive integer."
            ) from exc
        if max_chars <= 0:
            raise AIAssistantError(
                f"Invalid AOO_AI_MAX_CHARS '{raw_max}': must be greater than 0."
            )

        return cls(
            endpoint=endpoint,
            model=model,
            api_key=source.get("AOO_AI_API_KEY", "").strip(),
            timeout_seconds=timeout,
            max_input_chars=max_chars,
        )


def complete_text(
    prompt: str,
    content: str,
    config: ProviderConfig,
    opener: Callable[..., object] = urllib.request.urlopen,
) -> str:
    """Send a bounded chat completion request to an OpenAI-compatible endpoint."""
    if len(content) > config.max_input_chars:
        raise AIAssistantError(
            f"Input text ({len(content)} chars) exceeds limit of {config.max_input_chars} chars. "
            "Reduce the input or raise AOO_AI_MAX_CHARS."
        )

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
    try:
        with opener(req, timeout=config.timeout_seconds) as resp:
            raw_body = resp.read().decode("utf-8")
    except urllib.error.HTTPError as exc:
        raise AIAssistantError(
            f"AI endpoint returned HTTP {exc.code}: {exc.reason}"
        ) from exc
    except urllib.error.URLError as exc:
        raise AIAssistantError(
            f"Could not reach AI endpoint '{config.endpoint}': {exc.reason}"
        ) from exc
    except TimeoutError as exc:
        raise AIAssistantError(
            f"AI endpoint timed out after {config.timeout_seconds:g}s."
        ) from exc

    try:
        data = json.loads(raw_body)
        text = data["choices"][0]["message"]["content"]
    except (json.JSONDecodeError, KeyError, IndexError, TypeError) as exc:
        raise AIAssistantError(
            "AI endpoint returned an unexpected response format (expected choices[0].message.content)."
        ) from exc

    if not isinstance(text, str):
        raise AIAssistantError("AI endpoint returned non-text message content.")
    return text
