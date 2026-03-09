# syntax=docker/dockerfile:1
# [placeholder-version: Dockerfile v6]

FROM debian:trixie-slim

ENV DEBIAN_FRONTEND=noninteractive \
    TZ=Etc/UTC \
    LANG=C.UTF-8 \
    LC_ALL=C.UTF-8 \
    CMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY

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
        util-linux \
        gcc-arm-none-eabi \
        binutils-arm-none-eabi \
        libnewlib-arm-none-eabi \
        libstdc++-arm-none-eabi-newlib \
        python3 \
        rsync \
        curl \
        zip && \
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

RUN install -d /usr/local/share/cmake/toolchains && cat > /usr/local/share/cmake/toolchains/arm-none-eabi-gcc.cmake <<'EOF'
# CMake toolchain for ARM bare-metal using GCC
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

set(CMAKE_C_COMPILER   arm-none-eabi-gcc)
set(CMAKE_CXX_COMPILER arm-none-eabi-g++)
set(CMAKE_ASM_COMPILER arm-none-eabi-gcc)
set(CMAKE_AR           arm-none-eabi-ar)
set(CMAKE_RANLIB       arm-none-eabi-ranlib)
set(CMAKE_OBJCOPY      arm-none-eabi-objcopy)
set(CMAKE_OBJDUMP      arm-none-eabi-objdump)
set(CMAKE_SIZE         arm-none-eabi-size)

set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
EOF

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
    OUTPUT_DIR="/output" \
    REQUEST_DIR="/mnt/request" \
    REQUEST_FILE="" \
    REQUEST_GLOB="requests/*.json" \
    BUILDER_CONTRACT_FILE="" \
    NICE_LEVEL="0" \
    IONICE_CLASS="2" \
    IONICE_PRIORITY="0" \
    CMAKE_TOOLCHAIN_FILE="/usr/local/share/cmake/toolchains/arm-none-eabi-gcc.cmake" \
    EXTRA_CMAKE_ARGS="" \
    EXTRA_CMAKE_ARGS_FILE="" \
    OUTPUT_TARGET="local" \
    OUTPUT_ARCHIVE_MODE="auto" \
    OUTPUT_ARCHIVE_FORMAT="tgz" \
    OUTPUT_UPLOAD_COMMAND="" \
    OUTPUT_FILES_MODE="firmware_only" \
    FW_OUTPUT_NAME="firmware.bin" \
    EMIT_BUILD_INFO="auto" \
    INFINITY_BUILD_EXAMPLES="ON" \
    MANIFEST_PROJECT="inf_esc_core" \
    MANIFEST_VERSION="" \
    MANIFEST_COMPILER="" \
    MANIFEST_PACKAGES="" \
    MANIFEST_COMMIT=""

COPY preflight.sh  /usr/local/bin/preflight.sh
COPY entrypoint.sh /usr/local/bin/entrypoint.sh
COPY builder_driver.py /usr/local/bin/builder_driver.py
COPY request_sources.py /usr/local/bin/request_sources.py
COPY postbuild-clean.sh /usr/local/bin/postbuild-clean.sh
RUN chmod +x /usr/local/bin/preflight.sh /usr/local/bin/entrypoint.sh /usr/local/bin/postbuild-clean.sh /usr/local/bin/builder_driver.py /usr/local/bin/request_sources.py

RUN sed -i 's/\r$//' /usr/local/bin/preflight.sh /usr/local/bin/entrypoint.sh /usr/local/bin/postbuild-clean.sh /usr/local/bin/builder_driver.py /usr/local/bin/request_sources.py

ENTRYPOINT ["entrypoint.sh"]
