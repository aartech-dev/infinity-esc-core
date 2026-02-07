#!/usr/bin/env bash
# [placeholder-version: postbuild-clean.sh v4]
# All comments are in English.

set -euo pipefail

OUT_ROOT="${1:-/output}"
: "${EMIT_DEBUG_ARTIFACTS:=OFF}"
: "${OUTPUT_FILES_MODE:=firmware_only}"
: "${FW_OUTPUT_NAME:=firmware.bin}"
: "${BUILD_STATUS_FILE:=build_status.json}"

find "${OUT_ROOT}" -type f -name '*_standard.*_' -delete 2>/dev/null || true

if [[ "${EMIT_DEBUG_ARTIFACTS}" == "ON" ]]; then
  while IFS= read -r -d '' d; do
    mkdir -p "${d}/debug"
    find "${d}" -maxdepth 1 -type f \( -name '*.elf' -o -name '*.map' -o -name '*.lst' -o -name 'example_*' \) \
      -exec mv -f {} "${d}/debug/" \; 2>/dev/null || true
  done < <(find "${OUT_ROOT}/boards" -type d -print0 2>/dev/null || true)
else
  find "${OUT_ROOT}/boards" -type f \( -name '*.elf' -o -name '*.map' -o -name '*.lst' -o -name 'example_*' \) \
    -delete 2>/dev/null || true
fi

if [[ "$OUTPUT_FILES_MODE" != "full" ]]; then
  while IFS= read -r -d '' d; do
    find "${d}" -maxdepth 1 -type f ! -name "${FW_OUTPUT_NAME}" ! -name 'manifest.json' ! -name 'build_info.json' \
      ! -name "${BUILD_STATUS_FILE}" ! -name 'build.log' \
      ! -name '*.zip' ! -name '*.tar.gz' ! -name '*.tgz' \
      -delete 2>/dev/null || true
  done < <(find "${OUT_ROOT}/boards" -type d -print0 2>/dev/null || true)
fi

find "${OUT_ROOT}" -type d -empty -delete 2>/dev/null || true
