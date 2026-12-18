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

# Multi-arch (amd64 + arm64) Ubuntu 24.04 development container for Apache OpenOffice (trunk).
FROM mcr.microsoft.com/devcontainers/base:ubuntu-24.04

ARG DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y --no-install-recommends \
    ant \
    autoconf \
    automake \
    bison \
    build-essential \
    ccache \
    curl \
    default-jdk \
    fakeroot \
    flex \
    gawk \
    gperf \
    junit4 \
    libarchive-zip-perl \
    libcups2-dev \
    libfontconfig1-dev \
    libfreetype-dev \
    libgdk-pixbuf-xlib-2.0-dev \
    libgtk2.0-dev \
    libpam0g-dev \
    libx11-dev \
    libxaw7-dev \
    libxext-dev \
    libxml-parser-perl \
    libxrandr-dev \
    libxt-dev \
    patch \
    perl \
    pkg-config \
    python3 \
    python3-pip \
    python3-venv \
    rpm \
    unzip \
    zip \
    zlib1g-dev \
    && rm -rf /var/lib/apt/lists/*

# Dedicated Python environment for pre-commit, codespell, and test/aoo-test (PEP 668 compliant)
RUN python3 -m venv /opt/aoo-venv \
    && /opt/aoo-venv/bin/pip install --no-cache-dir --upgrade pip \
    && /opt/aoo-venv/bin/pip install --no-cache-dir codespell pre-commit "pytest>=8.0"

# Persistent ccache directory (mounted from a named volume in devcontainer.json)
RUN mkdir -p /ccache && chown vscode:vscode /ccache

ENV PATH="/opt/aoo-venv/bin:${PATH}"
ENV CCACHE_DIR="/ccache"
