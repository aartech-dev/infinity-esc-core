# syntax=docker/dockerfile:1
# Minimal Debian-based builder for Infinity ESC Core (small image)
FROM debian:stable-slim

ENV DEBIAN_FRONTEND=noninteractive \
    TZ=Etc/UTC \
    LANG=C.UTF-8 \
    LC_ALL=C.UTF-8

# Install only what is strictly required to build bare-metal firmware.
# No python, rsync, zip/unzip, ssh-client, etc.
RUN apt-get update -y && apt-get install -y --no-install-recommends \
    ca-certificates \
    bash \
    git \
    cmake \
    ninja-build \
    make \
    build-essential \
    pkg-config \
    gcc-arm-none-eabi \
    binutils-arm-none-eabi \
 && rm -rf /var/lib/apt/lists/* \
 && rm -rf /usr/share/doc/* /usr/share/man/* /usr/share/info/* /var/cache/* /var/log/* \
 && find /usr/share/locale -mindepth 1 -maxdepth 1 ! -name "en*" -exec rm -rf {} +

# Optional: enable ccache by passing --build-arg WITH_CCACHE=1 to shrink default image.
ARG WITH_CCACHE=0
RUN if [ "$WITH_CCACHE" = "1" ]; then \
      apt-get update -y && apt-get install -y --no-install-recommends ccache && rm -rf /var/lib/apt/lists/* ; \
    fi

WORKDIR /work

# Pre-create mounts; artifacts stay outside image layers.
VOLUME ["/output"]

# Defaults used by later entrypoint/script (can be overridden at run-time)
ENV REPO_URL="https://gitlab.com/slotracing/infinity-racing/infinity-esc/infinity-esc-core.git" \
    BRANCH="v1.1.0-dev" \
    BOARDS="boards/remora/v12" \
    BUILD_TYPE="Release" \
    CMAKE_GENERATOR="Ninja" \
    OUTPUT_DIR="/output"

# Copy dedicated entrypoint from docker/ (keeps project scripts/ clean)
COPY docker/entrypoint.sh /usr/local/bin/entrypoint.sh
ENTRYPOINT ["entrypoint.sh"]