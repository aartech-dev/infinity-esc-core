#!/usr/bin/env bash
set -euo pipefail

OUT_ROOT="${1:-/output}"
: "${EMIT_DEBUG_ARTIFACTS:=OFF}"

# 1) Drop legacy suffixed files anywhere
find "${OUT_ROOT}" -type f -name '*_standard.*_' -delete 2>/dev/null || true

# 2) Handle debug artifacts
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

# 3) Keep only firmware.bin and manifest.json in leaf dirs
while IFS= read -r -d '' d; do
  find "${d}" -maxdepth 1 -type f ! -name 'firmware.bin' ! -name 'manifest.json' \
    -delete 2>/dev/null || true
done < <(find "${OUT_ROOT}/boards" -type d -print0 2>/dev/null || true)

# 4) Remove empty directories
find "${OUT_ROOT}" -type d -empty -delete 2>/dev/null || true
