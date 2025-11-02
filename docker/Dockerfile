# syntax=docker/dockerfile:1.7

# Pin to Debian 13 (trixie) point releases (e.g. 13.1)
FROM debian:trixie-slim

ENV DEBIAN_FRONTEND=noninteractive \
    TZ=Etc/UTC \
    LANG=C.UTF-8 \
    LC_ALL=C.UTF-8 \
    CMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY

# Use bash with strict flags for all RUN steps
SHELL ["/bin/bash", "-euxo", "pipefail", "-c"]

# Install only what is strictly required to build bare-metal firmware.
# NOTE: Do NOT delete cache mount directories; only clean their contents safely.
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
        gcc-arm-none-eabi \
    	util-linux \
        binutils-arm-none-eabi && \
    # Clean apt artifacts but keep mount points
    apt-get clean && \
    rm -rf /var/lib/apt/lists/* && \
    # Drop docs/manpages/infos (files only) to shrink layer
    find /usr/share/doc -type f -delete || true && \
    find /usr/share/man -type f -delete || true && \
    find /usr/share/info -type f -delete || true && \
    # Keep only English locales
    find /usr/share/locale -mindepth 1 -maxdepth 1 ! -name 'en*' -exec rm -rf {} + || true && \
    # Truncate logs instead of removing directories (avoids busy mounts)
    find /var/log -type f -exec truncate -s 0 {} \; || true

# Optional: enable ccache via --build-arg WITH_CCACHE=1 (kept small by default)
ARG WITH_CCACHE=0
RUN if [[ "$WITH_CCACHE" == "1" ]]; then \
      --mount=type=cache,target=/var/cache/apt,sharing=locked \
      --mount=type=cache,target=/var/lib/apt/lists,sharing=locked \
      apt-get update -y && \
      apt-get install -y --no-install-recommends ccache && \
      apt-get clean && rm -rf /var/lib/apt/lists/* ; \
    fi

# Working directory inside the container for sources & builds
WORKDIR /work

# Pre-create an external output mount; artifacts will be written here
VOLUME ["/output"]

# Defaults used by entrypoint (can be overridden at runtime)
ENV REPO_URL="https://gitlab.com/slotracing/infinity-racing/infinity-esc/infinity-esc-core.git" \
    SOURCE_MODE="clone" \
    GIT_FETCH_MODE="archive" \
    GIT_REF_TYPE="branch" \
    GIT_REF="latest" \
    GIT_TAG_GLOB="v*" \
    GIT_DEPTH="1" \
    BOARDS="auto" \
    BUILD_MODES="standard,performance" \
    BUILD_TYPE="Release" \
    CMAKE_GENERATOR="Ninja" \
    CMAKE_BUILD_PROFILE_VAR="CORE_BUILD_PROFILE" \
    OUTPUT_DIR="/output" \
    # Nice/ionice defaults; entrypoint will honor these
    NICE_LEVEL="0" \
    IONICE_CLASS="2" \
    IONICE_PRIORITY="0"

# Add scripts from repo
COPY docker/preflight.sh  /usr/local/bin/preflight.sh
COPY docker/entrypoint.sh /usr/local/bin/entrypoint.sh
RUN chmod +x /usr/local/bin/preflight.sh /usr/local/bin/entrypoint.sh

# Ensure line-endings are LF (helpful if built on Windows)
# (No-op if already LF)
RUN sed -i 's/\r$//' /usr/local/bin/preflight.sh /usr/local/bin/entrypoint.sh

ENTRYPOINT ["entrypoint.sh"]
