#!/usr/bin/env bash
# [placeholder-version: build.sh v2]
# All comments are in English.

set -euo pipefail

IMAGE_NAME="${IMAGE_NAME:-infinity-esc-core-builder:debian}"
ARTIFACTS_DIR="${ARTIFACTS_DIR:-$(pwd)/artifacts}"

REPO_URL="${REPO_URL:-https://gitlab.com/slotracing/infinity-racing/infinity-esc/infinity-esc-core.git}"
GIT_REF_TYPE="${GIT_REF_TYPE:-branch}"
GIT_REF="${GIT_REF:-latest}"
BOARDS="${BOARDS:-auto}"
BUILD_TYPE="${BUILD_TYPE:-Release}"
EXTRA_CMAKE_ARGS="${EXTRA_CMAKE_ARGS:-}"
EXTRA_CMAKE_ARGS_FILE="${EXTRA_CMAKE_ARGS_FILE:-}"

docker build -t "${IMAGE_NAME}" -f docker/builder/Dockerfile docker/builder

mkdir -p "${ARTIFACTS_DIR}"

docker run --rm \
  -e SOURCE_MODE="clone" \
  -e REPO_URL="${REPO_URL}" \
  -e GIT_REF_TYPE="${GIT_REF_TYPE}" \
  -e GIT_REF="${GIT_REF}" \
  -e BOARDS="${BOARDS}" \
  -e BUILD_TYPE="${BUILD_TYPE}" \
  -e EXTRA_CMAKE_ARGS="${EXTRA_CMAKE_ARGS}" \
  -e EXTRA_CMAKE_ARGS_FILE="${EXTRA_CMAKE_ARGS_FILE}" \
  -v "${ARTIFACTS_DIR}:/output" \
  "${IMAGE_NAME}"
