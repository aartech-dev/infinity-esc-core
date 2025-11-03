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
        util-linux \
        gcc-arm-none-eabi \
        binutils-arm-none-eabi \
        libnewlib-arm-none-eabi \
        libstdc++-arm-none-eabi-newlib \
        python3 \
        rsync && \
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
RUN --mount=type=cache,target=/var/cache/apt,sharing=locked \
    --mount=type=cache,target=/var/lib/apt/lists,sharing=locked \
    if [[ "$WITH_CCACHE" == "1" ]]; then \
      apt-get update -y && \
      apt-get install -y --no-install-recommends ccache && \
      apt-get clean && rm -rf /var/lib/apt/lists/* ; \
    fi

# Working directory inside the container for sources & builds
WORKDIR /work

# Pre-create an external output mount; artifacts will be written here
VOLUME ["/output"]

# Write a minimal CMake toolchain file for ARM bare-metal
# This forces CMake to use the cross-compiler and treat the target as "Generic".
RUN install -d /usr/local/share/cmake/toolchains && cat > /usr/local/share/cmake/toolchains/arm-none-eabi-gcc.cmake <<'EOF'
# CMake toolchain for ARM bare-metal using GCC
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

# Compiler paths
set(CMAKE_C_COMPILER   arm-none-eabi-gcc)
set(CMAKE_CXX_COMPILER arm-none-eabi-g++)
set(CMAKE_ASM_COMPILER arm-none-eabi-gcc)
set(CMAKE_AR           arm-none-eabi-ar)
set(CMAKE_RANLIB       arm-none-eabi-ranlib)
set(CMAKE_OBJCOPY      arm-none-eabi-objcopy)
set(CMAKE_OBJDUMP      arm-none-eabi-objdump)
set(CMAKE_SIZE         arm-none-eabi-size)

# We don't have a real OS or default sysroot; use newlib and project-supplied headers.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# Avoid searching host paths
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
EOF

# Defaults used by preflight/entrypoint (can be overridden at runtime)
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
    NICE_LEVEL="0" \
    IONICE_CLASS="2" \
    IONICE_PRIORITY="0" \
    CMAKE_TOOLCHAIN_FILE="/usr/local/share/cmake/toolchains/arm-none-eabi-gcc.cmake"

# Add scripts from repo
COPY docker/preflight.sh  /usr/local/bin/preflight.sh
COPY docker/entrypoint.sh /usr/local/bin/entrypoint.sh
COPY docker/postbuild-clean.sh /usr/local/bin/postbuild-clean.sh
RUN chmod +x /usr/local/bin/preflight.sh /usr/local/bin/entrypoint.sh /usr/local/bin/postbuild-clean.sh

# Ensure line-endings are LF (helpful if built on Windows)
RUN sed -i 's/\r$//' /usr/local/bin/preflight.sh /usr/local/bin/entrypoint.sh /usr/local/bin/postbuild-clean.sh

ENTRYPOINT ["entrypoint.sh"]
