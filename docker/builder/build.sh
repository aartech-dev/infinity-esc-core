#!/usr/bin/env bash
# [placeholder-version: build.sh v3]
# All comments are in English.

set -euo pipefail

IMAGE_NAME="${IMAGE_NAME:-infinity-esc-core-builder:debian}"
ARTIFACTS_DIR="${ARTIFACTS_DIR:-$(pwd)/output/docker_builder}"
REQUEST_DIR_HOST="${REQUEST_DIR_HOST:-$(pwd)/config/build/builder}"
LOCAL_SOURCE_PATH="${LOCAL_SOURCE_PATH:-$(pwd)}"

SOURCE_MODE="${SOURCE_MODE:-clone}"
SOURCE_SUBDIR="${SOURCE_SUBDIR:-}"
REPO_URL="${REPO_URL:-https://gitlab.com/slotracing/infinity-racing/infinity-esc/infinity-esc-core.git}"
GIT_REF_TYPE="${GIT_REF_TYPE:-branch}"
GIT_REF="${GIT_REF:-latest}"
REQUEST_FILE="${REQUEST_FILE:-}"
REQUEST_GLOB="${REQUEST_GLOB:-requests/*.json}"
BUILD_TYPE="${BUILD_TYPE:-Release}"
EXTRA_CMAKE_ARGS="${EXTRA_CMAKE_ARGS:-}"
EXTRA_CMAKE_ARGS_FILE="${EXTRA_CMAKE_ARGS_FILE:-}"

docker build -t "${IMAGE_NAME}" -f docker/builder/Dockerfile docker/builder

mkdir -p "${ARTIFACTS_DIR}" "${REQUEST_DIR_HOST}"

docker run --rm \
  -e SOURCE_MODE="${SOURCE_MODE}" \
  -e SOURCE_SUBDIR="${SOURCE_SUBDIR}" \
  -e REPO_URL="${REPO_URL}" \
  -e GIT_REF_TYPE="${GIT_REF_TYPE}" \
  -e GIT_REF="${GIT_REF}" \
  -e REQUEST_DIR="/mnt/request" \
  -e REQUEST_FILE="${REQUEST_FILE}" \
  -e REQUEST_GLOB="${REQUEST_GLOB}" \
  -e BUILD_TYPE="${BUILD_TYPE}" \
  -e EXTRA_CMAKE_ARGS="${EXTRA_CMAKE_ARGS}" \
  -e EXTRA_CMAKE_ARGS_FILE="${EXTRA_CMAKE_ARGS_FILE}" \
  -v "${ARTIFACTS_DIR}:/output" \
  -v "${REQUEST_DIR_HOST}:/mnt/request:ro" \
  -v "${LOCAL_SOURCE_PATH}:/mnt/local:ro" \
  "${IMAGE_NAME}"
