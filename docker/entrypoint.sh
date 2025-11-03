#!/usr/bin/env bash
# entrypoint.sh — Infinity ESC Core builder (clone | local | mount). All comments in English.
set -euo pipefail
umask 022
trap 'echo "[entrypoint] failed at line $LINENO"; exit 99' ERR

: "${SOURCE_MODE:=clone}"     # clone | local | mount
: "${REPO_URL:=https://gitlab.com/slotracing/infinity-racing/infinity-esc/infinity-esc-core.git}"
: "${OUTPUT_DIR:=/output}"
: "${BUILD_TYPE:=Release}"
: "${CMAKE_GENERATOR:=Ninja}"
: "${CMAKE_BUILD_PROFILE_VAR:=CORE_BUILD_PROFILE}"
: "${TARGETS:=all}"
: "${BOARDS:=auto}"
: "${BUILD_MODES:=standard,performance}"
: "${GIT_FETCH_MODE:=archive}"   # archive | git   (only for clone)
: "${GIT_REF_TYPE:=branch}"      # branch | tag | sha
: "${GIT_REF:=latest}"
: "${GIT_TAG_GLOB:=v*}"
: "${GIT_DEPTH:=1}"
: "${NICE_LEVEL:=0}"
: "${IONICE_CLASS:=2}"
: "${IONICE_PRIORITY:=0}"

log(){ printf '%s\n' "$*" >&2; }
detect_jobs(){ nproc 2>/dev/null || echo 1; }
sanitize_name(){ echo "$1" | tr -c 'A-Za-z0-9._+:-' '_'; }
copy_artifacts(){
  local from="$1" out="$2" board="$3" mode="$4"
  mkdir -p "$out"
  shopt -s nullglob globstar
  for f in "$from"/**/*.{elf,bin,hex,map}; do
    local ext="${f##*.}"
    cp -f "$f" "$out/$(sanitize_name "firmware_${board}_${mode}.${ext}")"
  done
  shopt -u nullglob globstar
}

# ----- Prepare dirs (never delete mounted sources) ------------------------------
rm -rf /work/build 2>/dev/null || true
mkdir -p /work/src /work/build "$OUTPUT_DIR"

# ----- Source acquisition -------------------------------------------------------
case "$SOURCE_MODE" in
  mount)
    # Expect bind-mount at /work/src (read-write volume or tmpfs). Do not touch it.
    [[ -d /work/src ]] || { log "[entrypoint] missing mounted /work/src"; exit 97; }
    log "[entrypoint] using mounted /work/src"
    ;;

  local)
    # Copy from read-only /mnt/local into writable /work/src via tar pipe. No apt, no curl, no git.
    [[ -d /mnt/local ]] || { log "[entrypoint] SOURCE_MODE=local but /mnt/local is missing"; exit 96; }
    rm -rf /work/src/* >/dev/null 2>&1 || true
    (cd /mnt/local && tar -cf - .) | (cd /work/src && tar -xf -)
    log "[entrypoint] copied /mnt/local → /work/src"
    ;;

  clone|*)
    # In clone mode we may need curl/git (installed only here).
    ensure_pkg(){
      local bin="$1" pkg="$2"
      command -v "$bin" >/dev/null 2>&1 || {
        apt-get update -y >/dev/null
        DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends "$pkg" ca-certificates >/dev/null
        rm -rf /var/lib/apt/lists/*
      }
    }
    ensure_git(){ ensure_pkg git git; }
    ensure_curl(){ ensure_pkg curl curl; }

    resolve_git_ref(){
      case "$GIT_REF_TYPE" in
        branch)
          if [[ "$GIT_REF" == "latest" ]]; then ensure_git; git ls-remote --symref "$REPO_URL" HEAD 2>/dev/null | awk '/^ref:/ {print $2}' | awk -F/ '{print $NF}'; else echo "$GIT_REF"; fi ;;
        tag)
          if [[ "$GIT_REF" == "latest" ]]; then ensure_git; git ls-remote --tags --refs "$REPO_URL" "$GIT_TAG_GLOB" 2>/dev/null | awk '{print $2}' | awk -F/ '{print $NF}' | sort -V | tail -n1; else echo "$GIT_REF"; fi ;;
        sha) echo "$GIT_REF" ;;
        *) echo "main" ;;
      esac
    }

    REF="$(resolve_git_ref)"; [[ -n "$REF" ]] || { log "[entrypoint] failed to resolve ref"; exit 98; }
    rm -rf /work/src && mkdir -p /work/src

    if [[ "$GIT_FETCH_MODE" == "archive" ]]; then
      ensure_curl
      local_base="${REPO_URL%.git}"; repo="$(basename "$local_base")"
      url="${local_base}/-/archive/${REF}/${repo}-${REF}.tar.gz"
      curl -fSL "$url" -o /tmp/src.tgz
      tar -xzf /tmp/src.tgz -C /work/src --strip-components=1
      rm -f /tmp/src.tgz
    else
      ensure_git
      case "$GIT_REF_TYPE" in
        branch|tag) git clone --depth "$GIT_DEPTH" --branch "$REF" "$REPO_URL" /work/src ;;
        sha) git clone --depth 1 "$REPO_URL" /work/src && git -C /work/src fetch --depth 1 origin "$REF" && git -C /work/src checkout -f "$REF" ;;
      esac
    fi
    ;;
esac

# ----- Build matrix -------------------------------------------------------------
BUILD_JOBS="$(detect_jobs)"
export CMAKE_BUILD_PARALLEL_LEVEL="$BUILD_JOBS" MAKEFLAGS="-j$BUILD_JOBS"
NICE_PREFIX=(nice "-n" "$NICE_LEVEL"); IONICE_PREFIX=()
if command -v ionice >/dev/null 2>&1; then IONICE_PREFIX=(ionice "-c" "$IONICE_CLASS" "-n" "$IONICE_PRIORITY"); fi
log "[entrypoint] jobs=$BUILD_JOBS"
log "[entrypoint] generator=$CMAKE_GENERATOR type=$BUILD_TYPE modes=$BUILD_MODES boards=$BOARDS"

IFS=',' read -r -a MODES_ARR <<< "$BUILD_MODES"
if [[ "$BOARDS" == "auto" ]]; then
  if [[ -d /work/src/boards ]]; then
    mapfile -t BOARDS_ARR < <(cd /work/src/boards && find remora -maxdepth 2 -type d -name "v*" -printf "boards/%p\n" | sort)
  else
    BOARDS_ARR=()
  fi
else
  IFS=',' read -r -a BOARDS_ARR <<< "$BOARDS"
fi

mkdir -p "$OUTPUT_DIR"
touch "$OUTPUT_DIR/.w" && rm -f "$OUTPUT_DIR/.w" || { log "[entrypoint] OUTPUT_DIR not writable"; exit 96; }
TARGETS="$(echo "$TARGETS" | tr ',' ' ')"

for BOARD in "${BOARDS_ARR[@]:-}"; do
  B_TOKEN="$(basename "$BOARD")"                  # v10
  B_FAMILY="$(basename "$(dirname "$BOARD")")"    # remora
  B_LAST="${B_FAMILY}_${B_TOKEN}"                 # remora_v10

  for MODE in "${MODES_ARR[@]}"; do
    log "[build] board=$B_LAST mode=$MODE"
    BUILD_DIR="/work/build/${B_LAST}/${MODE}"; mkdir -p "$BUILD_DIR"

    "${NICE_PREFIX[@]}" "${IONICE_PREFIX[@]}" \
    cmake -S /work/src -B "$BUILD_DIR" -G "$CMAKE_GENERATOR" \
      -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
      "-D${CMAKE_BUILD_PROFILE_VAR}=${MODE}" \
      "-DESC_BOARD=${B_TOKEN}" \
      -DINFINITY_BUILD_MCU=ON \
      -DINFINITY_ENABLE_TESTS=OFF \
      -DINFINITY_BUILD_EXAMPLES=OFF \
      -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY

    for tgt in $TARGETS; do
      "${NICE_PREFIX[@]}" "${IONICE_PREFIX[@]}" cmake --build "$BUILD_DIR" --target "$tgt" -j "$BUILD_JOBS"
    done

    OUT_DIR="${OUTPUT_DIR}/boards/${B_FAMILY}/${B_TOKEN}/${MODE}"
    copy_artifacts "$BUILD_DIR" "$OUT_DIR" "$B_LAST" "$MODE"
  done
done

log "[entrypoint] done → artifacts at ${OUTPUT_DIR}"
