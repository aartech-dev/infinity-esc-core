# syntax=docker/dockerfile:1
# [placeholder-version: Dockerfile v3]

FROM debian:trixie-slim

ENV DEBIAN_FRONTEND=noninteractive \
    TZ=Etc/UTC \
    LANG=C.UTF-8 \
    LC_ALL=C.UTF-8

SHELL ["/bin/bash", "-euxo", "pipefail", "-c"]

RUN --mount=type=cache,target=/var/cache/apt,sharing=locked \
    --mount=type=cache,target=/var/lib/apt/lists,sharing=locked \
    apt-get update -y && \
    apt-get install -y --no-install-recommends \
        ca-certificates \
        bash \
        git \
        cmake \
        ninja-build \
        pkg-config \
        python3 \
        build-essential \
        rsync \
        curl && \
    apt-get clean && \
    rm -rf /var/lib/apt/lists/* && \
    find /usr/share/doc -type f -delete || true && \
    find /usr/share/man -type f -delete || true && \
    find /usr/share/info -type f -delete || true && \
    find /usr/share/locale -mindepth 1 -maxdepth 1 ! -name 'en*' -exec rm -rf {} + || true && \
    find /var/log -type f -exec truncate -s 0 {} \; || true

ARG WITH_CCACHE=0
RUN --mount=type=cache,target=/var/cache/apt,sharing=locked \
    --mount=type=cache,target=/var/lib/apt/lists,sharing=locked \
    if [[ "$WITH_CCACHE" == "1" ]]; then \
      apt-get update -y && \
      apt-get install -y --no-install-recommends ccache && \
      apt-get clean && rm -rf /var/lib/apt/lists/* ; \
    fi

WORKDIR /work
VOLUME ["/output"]

ENV REPO_URL="https://gitlab.com/slotracing/infinity-racing/infinity-esc/infinity-esc-core.git" \
    SOURCE_MODE="clone" \
    SOURCE_SUBDIR="" \
    GIT_FETCH_MODE="archive" \
    GIT_REF_TYPE="branch" \
    GIT_REF="latest" \
    GIT_TAG_GLOB="v*" \
    GIT_DEPTH="1" \
    REPOS="" \
    REPO_SPEC_FILE="" \
    BUILD_TYPE="Release" \
    CMAKE_GENERATOR="Ninja" \
    CMAKE_TOOLCHAIN_FILE="" \
    OUTPUT_DIR="/output" \
    REQUEST_DIR="/mnt/request" \
    REQUEST_FILE="" \
    REQUEST_GLOB="requests/*.json" \
    TESTER_CONTRACT_FILE="" \
    EXTRA_CMAKE_ARGS="" \
    EXTRA_CMAKE_ARGS_FILE="" \
    CTEST_ARGS="--output-on-failure" \
    TEST_BUILD_TARGETS="all" \
    TEST_NAMES="" \
    INFINITY_BUILD_MCU="OFF" \
    INFINITY_BUILD_HOST_TESTS="ON"

COPY preflight.sh      /usr/local/bin/preflight.sh
COPY entrypoint.sh     /usr/local/bin/entrypoint.sh
COPY tester_driver.py  /usr/local/bin/tester_driver.py
COPY request_sources.py /usr/local/bin/request_sources.py
RUN chmod +x /usr/local/bin/preflight.sh /usr/local/bin/entrypoint.sh /usr/local/bin/tester_driver.py /usr/local/bin/request_sources.py

RUN sed -i 's/\r$//' /usr/local/bin/preflight.sh /usr/local/bin/entrypoint.sh /usr/local/bin/tester_driver.py /usr/local/bin/request_sources.py

ENTRYPOINT ["entrypoint.sh"]
