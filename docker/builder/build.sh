#!/usr/bin/env bash
# All comments in English by project convention.
set -euo pipefail

IMAGE_NAME="${IMAGE_NAME:-infinity-esc-core-builder:debian}"

# Parameters (override at call time)
REPO_URL="${REPO_URL:-https://gitlab.com/slotracing/infinity-racing/infinity-esc/infinity-esc-core.git}"
BRANCH="${BRANCH:-v1.1.0-dev}"
BOARDS="${BOARDS:-boards/remora/v12}"
BUILD_TYPE="${BUILD_TYPE:-Release}"

# Host artifact directory (relative to repo root when run there)
ARTIFACTS_DIR="${ARTIFACTS_DIR:-$(pwd)/artifacts}"

# 1) Build image (assumes Dockerfile at repo root)
docker build -t "${IMAGE_NAME}" .

# 2) Run container with parameters and artifact mount
mkdir -p "${ARTIFACTS_DIR}"

docker run --rm \
  -e REPO_URL="${REPO_URL}" \
  -e BRANCH="${BRANCH}" \
  -e BOARDS="${BOARDS}" \
  -e BUILD_TYPE="${BUILD_TYPE}" \
  -v "${ARTIFACTS_DIR}:/output" \
  "${IMAGE_NAME}"
