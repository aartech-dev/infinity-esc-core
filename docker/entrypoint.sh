#!/usr/bin/env bash
# All comments in English by project convention.
set -euo pipefail

# --- Config from environment (overridable at runtime) ---
: "${REPO_URL:=https://gitlab.com/slotracing/infinity-racing/infinity-esc/infinity-esc-core.git}"
: "${BRANCH:=v1.1.0-dev}"
: "${BOARDS:=boards/remora/v12}"      # Comma-separated
: "${BUILD_TYPE:=Release}"
: "${CMAKE_GENERATOR:=Ninja}"
: "${OUTPUT_DIR:=/output}"

echo "[entrypoint] repo=${REPO_URL}"
echo "[entrypoint] branch=${BRANCH}"
echo "[entrypoint] boards=${BOARDS}"
echo "[entrypoint] build_type=${BUILD_TYPE}"
echo "[entrypoint] output=${OUTPUT_DIR}"

mkdir -p /work/src /work/build "${OUTPUT_DIR}"

# --- Clone or refresh repo (shallow) ---
if [ ! -d /work/src/.git ]; then
  echo "[entrypoint] cloning..."
  git clone --depth=1 --branch "${BRANCH}" "${REPO_URL}" /work/src
else
  echo "[entrypoint] updating branch..."
  pushd /work/src >/dev/null
  git fetch --depth=1 origin "${BRANCH}"
  git checkout -f "${BRANCH}"
  git reset --hard "origin/${BRANCH}" || true
  popd >/dev/null
fi

# --- Helper: copy artifacts with bash globbing (no extra packages) ---
copy_artifacts() {
  local from_dir="$1"
  local to_dir="$2"
  mkdir -p "${to_dir}"
  shopt -s nullglob globstar
  local files=(
    "${from_dir}"/**/*.elf
    "${from_dir}"/**/*.bin
    "${from_dir}"/**/*.hex
    "${from_dir}"/**/*.map
  )
  if (( ${#files[@]} )); then
    cp -f "${files[@]}" "${to_dir}/"
  else
    echo "[entrypoint] no artifacts found under ${from_dir}"
  fi
  shopt -u nullglob globstar
}

# --- Build each board path separately ---
IFS=',' read -ra BOARD_LIST <<< "${BOARDS}"
EXIT_CODE=0

for BOARD_PATH in "${BOARD_LIST[@]}"; do
  BOARD_TRIMMED="$(echo "${BOARD_PATH}" | xargs)"
  [ -z "${BOARD_TRIMMED}" ] && continue
  echo "[entrypoint] build -> ${BOARD_TRIMMED}"

  BUILD_DIR="/work/build/$(echo "${BOARD_TRIMMED}" | tr '/' '_')"
  rm -rf "${BUILD_DIR}"
  mkdir -p "${BUILD_DIR}"
  pushd "${BUILD_DIR}" >/dev/null

  cmake -G "${CMAKE_GENERATOR}" \
        -DCMAKE_BUILD_TYPE="${BUILD_TYPE}" \
        -DINFINITY_ESC_BOARD_PATH="${BOARD_TRIMMED}" \
        /work/src

  if ! cmake --build . --config "${BUILD_TYPE}" -j"$(nproc)"; then
    echo "[entrypoint] FAILED: ${BOARD_TRIMMED}"
    EXIT_CODE=1
  else
    ART_DST="${OUTPUT_DIR}/${BOARD_TRIMMED}"
    copy_artifacts "${BUILD_DIR}" "${ART_DST}"
    echo "[entrypoint] OK -> ${ART_DST}"
  fi

  popd >/dev/null
done

echo "[entrypoint] done. artifacts at ${OUTPUT_DIR}"
exit "${EXIT_CODE}"
