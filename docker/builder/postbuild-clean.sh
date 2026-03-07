#!/usr/bin/env bash
# [placeholder-version: postbuild-clean.sh v5]
# All comments are in English.

set -euo pipefail

OUT_ROOT="${1:-/output}"

find "${OUT_ROOT}" -type f -name '*_standard.*_' -delete 2>/dev/null || true
find "${OUT_ROOT}" -type d -empty -delete 2>/dev/null || true
