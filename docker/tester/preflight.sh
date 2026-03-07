#!/usr/bin/env bash
# [placeholder-version: preflight.sh v2]
# All comments are in English.

set -euo pipefail
echo "[preflight] start"
touch /output/.w || { echo "[preflight] /output not writable"; exit 70; }
rm -f /output/.w
FREE_KB=$(df -Pk /output | awk 'NR==2{print $4}')
[[ "${FREE_KB:-0}" -ge 256000 ]] || { echo "[preflight] low disk"; exit 71; }
command -v cmake >/dev/null || { echo "[preflight] cmake missing"; exit 72; }
command -v ninja >/dev/null || { echo "[preflight] ninja missing"; exit 73; }
command -v python3 >/dev/null || { echo "[preflight] python3 missing"; exit 74; }
echo "[preflight] ok"
